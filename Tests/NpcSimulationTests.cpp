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
    assert(AllowedNpcRole(NpcRace::Elf, NpcRole::Merchant) == NpcRole::Merchant);
    assert(NpcHeight(1) == 2.10f && NpcHeight(2) < NpcHeight(0));

    // Private trades admit non-human citizens; public offices remain human-only.
    assert(NpcOccupationAllowed(NpcRace::Dwarf, NpcOccupation::Blacksmith));
    assert(NpcOccupationAllowed(NpcRace::Beastman, NpcOccupation::Cook));
    assert(NpcOccupationAllowed(NpcRace::Elf, NpcOccupation::Innkeeper));
    assert(!NpcOccupationAllowed(NpcRace::Human, NpcOccupation::Count));
    assert(NpcOccupationDetails(NpcOccupation::TempleAttendant).workplace == NpcWorkplace::Temple);
    assert(NpcOccupationAllowed(NpcRace::Human, NpcOccupation::TempleAttendant));
    assert(!NpcOccupationAllowed(NpcRace::Elf, NpcOccupation::TempleAttendant));
    assert(NpcOccupationDetails(NpcOccupation::MageTowerClerk).workplace == NpcWorkplace::MageTower);
    assert(NpcOccupationAllowed(NpcRace::Human, NpcOccupation::MageTowerClerk));
    assert(!NpcOccupationAllowed(NpcRace::Dwarf, NpcOccupation::MageTowerClerk));
    for (size_t job = 0; job < static_cast<size_t>(NpcOccupation::Count); ++job)
    {
        const auto occupation = static_cast<NpcOccupation>(job);
        const auto &info = NpcOccupationDetails(occupation);
        assert(NpcOccupationAllowed(NpcRace::Human, occupation));
        assert(NpcOccupationAllowed(NpcRace::Barbarian, occupation) == (occupation == NpcOccupation::Explorer));
        assert(!info.humanOnly || !NpcOccupationAllowed(NpcRace::Beastman, occupation));
        assert(static_cast<int>(info.role) >= 0 && static_cast<int>(info.role) <= 2); // Existing mesh catalog.
        assert(static_cast<size_t>(info.workplace) < static_cast<size_t>(NpcWorkplace::Count));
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
