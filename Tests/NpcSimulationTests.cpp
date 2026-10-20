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
    assert(!NpcOccupationAllowed(NpcRace::Human, NpcOccupation::None)); // A passerby is not an occupation.
    assert(!NpcOccupationIsStationary(NpcOccupation::None));
    assert(NpcOccupationDetails(NpcOccupation::None).workplace == NpcWorkplace::PublicSpace);
    assert(!NpcOccupationAllowed(static_cast<NpcRace>(-1), NpcOccupation::Explorer));
    assert(!NpcOccupationAllowed(static_cast<NpcRace>(5), NpcOccupation::Explorer));
    assert(NpcOccupationDetails(NpcOccupation::Priest).workplace == NpcWorkplace::Temple);
    assert(NpcOccupationDetails(NpcOccupation::Paladin).workplace == NpcWorkplace::Temple);
    assert(NpcOccupationDetails(NpcOccupation::Mage).workplace == NpcWorkplace::MageTower);
    const auto mageSchedule = NpcOccupationDetails(NpcOccupation::Mage).schedule;
    assert(mageSchedule.leaveHome == 480 && mageSchedule.leaveWork == 1080 && mageSchedule.returnHome == 1260);
    const auto standardPopulation = PlanNpcPopulation(16, true, false);
    assert(standardPopulation.facilities == 4 && standardPopulation.mages == 0);
    assert(standardPopulation.passersby == 9 && standardPopulation.explorers == 3);
    const auto towerPopulation = PlanNpcPopulation(16, true, true);
    assert(towerPopulation.facilities == 4 && towerPopulation.mages == 2);
    assert(towerPopulation.passersby == 7 && towerPopulation.explorers == 3);
    for (size_t capacity = 0; capacity <= 64; ++capacity)
        for (bool facilities : {false, true})
            for (bool tower : {false, true})
            {
                const auto budget = PlanNpcPopulation(capacity, facilities, tower);
                assert(budget.facilities + budget.mages + budget.Ambient() == capacity);
                assert(budget.facilities <= 4 && budget.mages <= 2);
                assert(budget.mages == (tower ? (capacity < 2 ? capacity : 2) : 0));
                size_t passersby = 0, explorers = 0;
                for (size_t ordinal = 0; ordinal < budget.Ambient(); ++ordinal)
                {
                    const auto occupation = AmbientNpcOccupation(ordinal, budget);
                    assert(occupation == NpcOccupation::None || occupation == NpcOccupation::Explorer);
                    passersby += occupation == NpcOccupation::None;
                    explorers += occupation == NpcOccupation::Explorer;
                }
                assert(passersby == budget.passersby && explorers == budget.explorers);
                assert(budget.Ambient() % 4 != 0 || passersby == 3 * explorers);
            }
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
    NpcState passerby;
    passerby.occupation = NpcOccupation::None;
    passerby.schedule = NpcOccupationDetails(passerby.occupation).schedule;
    passerby.places = {0, 3, 2};
    assert(NpcSimulation::Destination(passerby, 8 * 60) == 0);
    assert(NpcSimulation::Destination(passerby, 10 * 60) == 1);
    assert(NpcSimulation::Destination(passerby, 19 * 60) == 2);
    assert(NpcSimulation::Destination(passerby, 22 * 60) == 0);
    NpcSimulation::Settle(passerby, graph, 0);
    assert(NpcSimulation::Plan(passerby, graph, 1));
    NpcSimulation::Advance(passerby, graph, 100);
    assert(passerby.activity == NpcActivity::Work && passerby.node == 3);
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
    // A fixed courtyard/door post is isolated from pedestrian routing and retains its building/facing.
    auto postGraph = graph;
    const size_t post = postGraph.size();
    postGraph.push_back({{8.5f, .04f, -3}, {}});
    NpcState service;
    service.occupation = NpcOccupation::Priest;
    service.workplaceActor = 999;
    service.places.fill(post);
    service.yaw = 1.2f;
    for (int destination : {0, 1, 2})
    {
        NpcSimulation::Settle(service, postGraph, destination);
        assert(service.node == post && service.position.x == 8.5f && service.position.z == -3);
        assert(service.activity == NpcActivity::Work && service.workplaceActor == 999 && service.yaw == 1.2f);
        assert(!NpcSimulation::PlanNode(service, postGraph, 0));
    }
    NpcState visitor;
    visitor.node = 0;
    visitor.position = graph[0].position;
    assert(!NpcSimulation::PlanNode(visitor, postGraph, post)); // No artificial route through the fixed post.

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
