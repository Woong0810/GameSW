// Standalone regression source; not linked into the game's entry point.
// Link with NpcSimulation.cpp and NpcCollision.cpp. Not executed by this change.
#include "../SimpleGame/NpcSimulation.h"
#include "../SimpleGame/NpcCollision.h"
#include <cassert>
#include <cmath>

int main()
{
    for (NpcRace race : {NpcRace::Human, NpcRace::Barbarian, NpcRace::Dwarf, NpcRace::Elf, NpcRace::Beastman})
    {
        assert((AllowedNpcRole(race, NpcRole::Guard) == NpcRole::Guard) == (race == NpcRace::Human));
        assert((AllowedNpcRole(race, NpcRole::FacilityStaff) == NpcRole::FacilityStaff) == (race == NpcRace::Human));
    }
    assert(AllowedNpcRole(NpcRace::Barbarian, NpcRole::Merchant) == NpcRole::Explorer);
    // Legacy render-role eligibility is not occupation eligibility; only the matrix below assigns jobs.
    assert(AllowedNpcRole(NpcRace::Elf, NpcRole::Merchant) == NpcRole::Merchant);
    assert(NpcHeight(1) == 2.10f && NpcHeight(2) < NpcHeight(0));

    // Independent expected matrix: Human, Barbarian, Dwarf, Elf, Beastman bits.
    constexpr std::array<unsigned, static_cast<size_t>(NpcOccupation::Count)> expectedRaces = {
        0x1f, 0x01, 0x04, 0x01, 0x01, 0x11, 0x11, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01};
    static_assert(static_cast<size_t>(NpcOccupation::Count) == 14, "Review all occupation eligibility changes");
    assert(!NpcOccupationAllowed(NpcRace::Human, NpcOccupation::Count));
    assert(!NpcOccupationAllowed(static_cast<NpcRace>(-1), NpcOccupation::Explorer));
    assert(!NpcOccupationAllowed(static_cast<NpcRace>(5), NpcOccupation::Explorer));
    assert(NpcOccupationDetails(NpcOccupation::Priest).workplace == NpcWorkplace::Temple);
    assert(NpcOccupationDetails(NpcOccupation::Paladin).workplace == NpcWorkplace::Temple);
    assert(NpcOccupationDetails(NpcOccupation::Mage).workplace == NpcWorkplace::MageTower);
    const auto mageSchedule = NpcOccupationDetails(NpcOccupation::Mage).schedule;
    assert(mageSchedule.leaveHome == 480 && mageSchedule.leaveWork == 1080 && mageSchedule.returnHome == 1260);
    for (size_t job = 0; job < static_cast<size_t>(NpcOccupation::Count); ++job)
    {
        const auto occupation = static_cast<NpcOccupation>(job);
        const auto &info = NpcOccupationDetails(occupation);
        for (NpcRace race : {NpcRace::Human, NpcRace::Barbarian, NpcRace::Dwarf, NpcRace::Elf, NpcRace::Beastman})
            assert(NpcOccupationAllowed(race, occupation) ==
                   ((expectedRaces[job] & (1u << static_cast<unsigned>(race))) != 0));
        assert(static_cast<int>(info.role) >= 0 && static_cast<int>(info.role) <= 2); // Existing mesh catalog.
        assert(static_cast<size_t>(info.workplace) < static_cast<size_t>(NpcWorkplace::Count));
        const bool fixed = occupation != NpcOccupation::Explorer && occupation != NpcOccupation::Mage;
        assert(NpcOccupationIsStationary(occupation) == fixed);
        if (fixed)
        {
            assert(info.schedule.leaveHome == 0 && info.schedule.leaveWork == 0 && info.schedule.returnHome == 0);
            continue; // Zero fields mean unused, not midnight opening/closing hours.
        }
        NpcSchedule shifted = info.schedule;
        shifted.leaveHome += 35;
        shifted.leaveWork += 35;
        shifted.returnHome += 35;
        assert(0 <= shifted.leaveHome && shifted.leaveHome < shifted.leaveWork);
        assert(shifted.leaveWork < shifted.returnHome && shifted.returnHome < 1440);
        assert(shifted.Destination(shifted.leaveHome - 1) == 0);
        assert(shifted.Destination(shifted.leaveHome) == 1);
        assert(shifted.Destination(shifted.leaveWork) == 2);
        assert(shifted.Destination(shifted.returnHome) == 0);
    }

    const std::vector<NpcCollisionBody> bodies = {{2, {0, 0, 0}, .78f, 1.9f}};

    // Swept collision must catch a large step whose endpoints are both clear.
    assert(NpcCollision::Blocker(1, {-3, 0, 0}, {3, 0, 0}, .4f, 2, bodies) == 2);
    assert(NpcCollision::Blocker(1, {-3, 0, 2}, {3, 0, 2}, .4f, 2, bodies) == 0);
    assert(NpcCollision::Blocker(2, {-3, 0, 0}, {3, 0, 0}, .4f, 2, bodies) == 0);
    assert(NpcCollision::Blocker(1, {-3, 3, 0}, {3, 3, 0}, .4f, 2, bodies) == 0);

    // Recovery is allowed only when moving out of existing overlap.
    assert(NpcCollision::Blocker(1, {.5f, 0, 0}, {.7f, 0, 0}, .4f, 2, bodies) == 0);
    assert(NpcCollision::Blocker(1, {.5f, 0, 0}, {.3f, 0, 0}, .4f, 2, bodies) == 2);
    assert(NpcCollision::Blocker(1, {.5f, 0, 0}, {.5f, 0, 0}, .4f, 2, bodies) == 2);

    const std::vector<NpcNavNode> graph = {
        {{0, 0, 0}, {1, 2}}, {{2, 0, 0}, {0, 3}}, {{0, 0, 2}, {0, 3}}, {{2, 0, 2}, {1, 2}}};
    for (size_t job = 0; job < static_cast<size_t>(NpcOccupation::Count); ++job)
    {
        NpcState sample;
        sample.occupation = static_cast<NpcOccupation>(job);
        sample.schedule = NpcOccupationDetails(sample.occupation).schedule;
        sample.places = {0, 3, 2};
        const bool fixed = NpcOccupationIsStationary(sample.occupation);
        for (double time : {0., 410., 480., 1080., 1260., 1439., 1440., 3000.})
            assert(NpcSimulation::Destination(sample, time) == (fixed ? 1 : sample.schedule.Destination(time)));
        NpcSimulation::Settle(sample, graph, 0);
        if (!fixed)
        {
            assert(sample.activity == NpcActivity::Home && sample.node == 0);
            continue;
        }
        assert(sample.activity == NpcActivity::Work && sample.node == 3 && sample.destination == 1);
        assert(!NpcSimulation::Plan(sample, graph, 0));
        assert(!NpcSimulation::PlanNode(sample, graph, 2)); // No crowd-yield detour for a permanent post.
        NpcSimulation::Advance(sample, graph, 3600);
        NpcSimulation::Settle(sample, graph, 2); // Offscreen/skip-time calls must not send a service NPC home.
        assert(sample.position.x == 2 && sample.position.z == 2 && sample.node == 3);
        assert(sample.activity == NpcActivity::Work && !sample.moving && sample.route.empty());
    }
    NpcState npc;
    npc.node = 0;
    npc.position = graph[0].position;
    npc.places = {0, 3, 2};
    const auto closedEdge = [](ActorVector a, ActorVector b) { return !(a.z == 0 && b.z == 0 && a.x != b.x); };
    assert(NpcSimulation::Plan(npc, graph, 1, closedEdge));
    assert(npc.route.size() == 3 && npc.route[0] == 0 && npc.route[1] == 2 && npc.route[2] == 3);
    NpcSimulation::Advance(npc, graph, 100);
    assert(npc.node == 3 && npc.activity == NpcActivity::Work);
    assert(std::abs(npc.position.x - 2) < .0001f && std::abs(npc.position.z - 2) < .0001f);
    assert(!NpcSimulation::Plan(npc, graph, 0, [](ActorVector, ActorVector) { return false; }));
    assert(npc.activity == NpcActivity::Unreachable);

    // A passing-place route must keep the daily destination for resuming afterwards.
    npc.node = 0;
    npc.position = graph[0].position;
    npc.destination = 1;
    assert(NpcSimulation::PlanNode(npc, graph, 2));
    assert(npc.destination == 1 && npc.route.back() == 2);
    NpcSchedule schedule;
    assert(schedule.Destination(6 * 60) == 0);
    assert(schedule.Destination(7 * 60) == 1);
    assert(schedule.Destination(18 * 60) == 2);
    assert(schedule.Destination(21 * 60) == 0);
    assert(schedule.Destination(1440 + 8 * 60) == 1);
}
