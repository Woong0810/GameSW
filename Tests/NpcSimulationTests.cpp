// Standalone regression source; not linked into the game's entry point.
// Link with NpcSimulation.cpp and NpcCollision.cpp. Not executed by this change.
#include "../SimpleGame/NpcSimulation.h"
#include "../SimpleGame/NpcCollision.h"
#include <algorithm>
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
    const auto crowd = PlanNpcPopulation(NpcCrowd::BlockCapacity, true, false);
    assert(crowd.facilities == 4 && crowd.passersby == 33 && crowd.explorers == 11);
    const auto plaza = PlanNpcPopulation(NpcCrowd::PlazaCapacity, true, false);
    assert(plaza.facilities == 4 && plaza.passersby == 21 && plaza.explorers == 7);
    assert(NpcCollision::Radius * 2 < .56f && NpcCollision::PostRadius == .78f);
    assert(NpcCollision::Radius + .4f <= NpcCollision::NavigationRadius);
    assert(NpcCrowd::PathBudget == 4 && NpcCrowd::SocialBudget == 4 && NpcCrowd::DecisionBudget == 8);
    const auto staffed = PlanNpcPopulation(48, true, false, 10);
    assert(staffed.facilities == 10 && staffed.passersby == 28 && staffed.explorers == 10);
    assert(PlanNpcPopulation(48, false, false, 10).facilities == 0);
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

    std::vector<NpcCollisionBody> spread;
    for (ActorId i = 1; i <= 500; ++i)
        spread.push_back({i, {static_cast<float>(i) * 10 - 100, 0, -3}, NpcCollision::Radius, 1.8f});
    NpcCollisionGrid grid;
    grid.Build(spread);
    assert(grid.Blocker(999, {-93, 0, -3}, {-87, 0, -3}, .24f, 1.8f) == 1);
    assert(grid.Candidates() < 10); // Distant residents are not collision candidates.
    assert(grid.Blocker(999, {-93, 0, 0}, {-87, 0, 0}, .24f, 1.8f) == 0);
    grid.Update(1, {-20, 0, 5});
    assert(grid.Blocker(999, {-93, 0, -3}, {-87, 0, -3}, .24f, 1.8f) == 0);
    assert(grid.Blocker(999, {-22, 0, 5}, {-18, 0, 5}, .24f, 1.8f) == 1);
    assert(grid.Neighbors(999, {-20, 0, 5}, 2.2f, 8).size() == 1);
    assert(grid.Neighbors(1, {-20, 0, 5}, 2.2f, 8).empty());
    // Spatial sweep agrees with brute force even across negative cells and long steps.
    for (int x = -110; x < 110; x += 3)
        assert((grid.Blocker(999, {static_cast<float>(x), 0, -3}, {static_cast<float>(x + 12), 0, -3}, .4f, 2) != 0) ==
               (NpcCollision::Blocker(999, {static_cast<float>(x), 0, -3}, {static_cast<float>(x + 12), 0, -3},
                                       .4f, 2, std::vector<NpcCollisionBody>(spread.begin() + 1, spread.end())) != 0));
    grid.Build({{5, {3.1f, 0, 0}, 1.5f, 2}});
    assert(grid.Blocker(2, {1.5f, 0, 0}, {1.5f, 0, 0}, .24f, 2) == 5); // Include large neighboring bodies.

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

    NpcState walker, repeat;
    walker.occupation = repeat.occupation = NpcOccupation::None;
    NpcSimulation::ConfigureStreetLife(walker, 71);
    NpcSimulation::ConfigureStreetLife(repeat, 71);
    assert(walker.autonomous && walker.personality == repeat.personality && walker.interest == repeat.interest);
    assert(walker.random == repeat.random && walker.laneOffset >= .28f && walker.laneOffset <= .4f);
    walker.interest = NpcInterest::Equipment;
    assert(NpcSimulation::VisitWeight(walker, NpcWorkplace::Workshop) >
           NpcSimulation::VisitWeight(walker, NpcWorkplace::Shop));
    walker.occupation = NpcOccupation::Explorer;
    assert(NpcSimulation::VisitWeight(walker, NpcWorkplace::Guild) >
           NpcSimulation::VisitWeight(walker, NpcWorkplace::Inn));
    walker.visiting = NpcWorkplace::Shop;
    walker.personality = NpcPersonality::Practical;
    const float practicalPause = NpcSimulation::VisitDuration(walker);
    walker.personality = NpcPersonality::Curious;
    assert(NpcSimulation::VisitDuration(walker) > practicalPause);

    walker.node = 0;
    walker.position = graph[0].position;
    walker.route = {0, 1};
    repeat.route = {1, 0};
    repeat.laneOffset = walker.laneOffset = .32f;
    const auto right = NpcSimulation::RoutePoint(walker, graph, 1);
    const auto left = NpcSimulation::RoutePoint(repeat, graph, 0);
    assert(right.z < 0 && left.z > 0 && left.z - right.z > 2 * NpcCollision::Radius);
    assert(!NpcCollision::Blocker(1, {-2, 0, right.z}, {2, 0, right.z}, NpcCollision::Radius, 2,
                                  {{2, {0, 0, left.z}, NpcCollision::Radius, 2}}));
    walker.goalNode = 1;
    walker.visiting = NpcWorkplace::Workshop;
    walker.activity = NpcActivity::Travelling;
    NpcSimulation::Advance(walker, graph, 100);
    assert(walker.activity == NpcActivity::Browsing && walker.node == 1);

    std::vector<NpcNavNode> streets;
    std::vector<size_t> points;
    for (size_t i = 0; i < 12; ++i)
    {
        const float angle = static_cast<float>(i) * 6.2831853f / 12;
        streets.push_back({{12 * std::cos(angle), 0, 12 * std::sin(angle)}, {(i + 11) % 12, (i + 1) % 12}});
        points.push_back(i);
    }
    streets.push_back({{0, 0, 0}, {}}); // A fixed service post must never be selected for roaming.
    points.push_back(12);
    walker.node = 0;
    walker.previousGoal = 1;
    walker.position = streets[0].position;
    const std::vector<NpcVisitPoint> visits = {{2, NpcWorkplace::Workshop}, {3, NpcWorkplace::Shop}};
    for (int i = 0; i < 64; ++i)
    {
        const size_t chosen = NpcSimulation::ChooseStreetGoal(walker, streets, points, visits);
        assert(chosen == streets.size() || (chosen < 12 && chosen != 0 && chosen != 1));
    }
    walker.actor = 10;
    repeat.actor = 11;
    walker.position = {0, 0, 0};
    repeat.position = {1.2f, 0, 0};
    walker.moving = repeat.moving = false;
    walker.waiting = repeat.waiting = false;
    walker.activity = repeat.activity = NpcActivity::Rest;
    walker.socialAfter = repeat.socialAfter = 0;
    assert(NpcSimulation::BeginChat(walker, repeat));
    assert(walker.socialPartner == repeat.actor && repeat.socialPartner == walker.actor);
    assert(walker.activity == NpcActivity::Chatting && walker.holdFor >= 2 && walker.holdFor < 3.5f);
    assert((walker.socialTopic ^ 1u) == repeat.socialTopic && !NpcSimulation::BeginChat(walker, repeat));
    NpcSimulation::EndChat(walker);
    NpcSimulation::EndChat(repeat);
    assert(!walker.socialPartner && !repeat.socialPartner && !NpcSimulation::CanChat(walker)); // Cooldown survives.
    service.autonomous = true;
    service.socialAfter = 0;
    service.activity = NpcActivity::Rest;
    assert(!NpcSimulation::CanChat(service)); // Fixed staff cannot leave their service posts.

    walker.occupation = NpcOccupation::Mage;
    walker.places[1] = 0;
    walker.node = 0;
    walker.position = streets[0].position;
    for (int i = 0; i < 64; ++i)
    {
        const size_t chosen = NpcSimulation::ChooseStreetGoal(walker, streets, points, visits);
        assert(chosen == streets.size() ||
               std::hypot(streets[chosen].position.x - streets[0].position.x,
                          streets[chosen].position.z - streets[0].position.z) <= 20);
    }
    std::vector<NpcNavNode> chain;
    for (size_t i = 0; i < NpcCrowd::PathExpansionLimit + 3; ++i)
        chain.push_back({{static_cast<float>(i), 0, 0}, {i + 1}});
    chain.back().neighbors.clear();
    NpcState bounded;
    assert(!NpcSimulation::PlanNode(bounded, chain, chain.size() - 1)); // Expansion budget prevents long bursts.

    const NpcWalkArea rotatedCourt = {{20, 0, 30}, {0, 0, 10}, {-4, 0, 0}};
    assert(rotatedCourt.Contains({18, 0, 35}, .65f));
    assert(!rotatedCourt.Contains({21, 0, 35}, 0));
    const auto courtPoints = rotatedCourt.Samples(2.2f, .75f);
    assert(courtPoints.size() >= 4);
    for (const auto point : courtPoints)
        assert(rotatedCourt.Contains(point, .7499f));
    const NpcWalkArea thin = {{0, 0, 0}, {.4f, 0, 0}, {0, 0, 10}};
    assert(thin.Samples(2.2f, .65f).empty());
    assert(!NpcWalkArea{}.Contains({0, 0, 0}, 0));

    // Retain multiple regions, but never send a resident through an unreachable region.
    auto regions = graph;
    for (auto &node : regions)
        node.component = 1;
    regions.push_back({{12, 0, 0}, {5}, 2});
    regions.push_back({{15, 0, 0}, {4}, 2});
    NpcState regionWalker;
    regionWalker.position = regions[0].position;
    assert(!NpcSimulation::PlanNode(regionWalker, regions, 4));
    for (int i = 0; i < 32; ++i)
    {
        const size_t selected = NpcSimulation::ChooseStreetGoal(regionWalker, regions, {0, 1, 2, 3, 4, 5},
                                                                {{4, NpcWorkplace::Shop}});
        assert(selected == regions.size() || regions[selected].component == 1);
    }
    assert(NpcSimulation::PersonalRadius(1) > NpcSimulation::PersonalRadius(0));
    const ActorVector north = {0, 0, 1};
    const NpcAvoidanceNeighbor parallel = {2, {0, 0, .4f}, {0, 0, 1.4f}, .48f};
    const NpcAvoidanceNeighbor behind = {1, {0, 0, -.4f}, {0, 0, 1.4f}, .48f};
    assert(NpcSimulation::CrowdOffset(1, north, 1.4f, .48f, 0, 0, &parallel, 1) < 0);
    assert(NpcSimulation::CrowdOffset(2, north, 1.4f, .48f, 0, 0, &behind, 1) > 0);
    assert(NpcSimulation::CrowdOffset(1, north, 1.4f, .48f, 0, .7f, &parallel, 1) < 0);
    const NpcAvoidanceNeighbor oncoming = {2, {0, 0, 2}, {0, 0, -1.4f}, .48f};
    assert(NpcSimulation::CrowdOffset(1, north, 1.4f, .48f, 0, 0, &oncoming, 1) > 0);
    const NpcAvoidanceNeighbor coincident = {2, {}, {0, 0, 1.4f}, .48f};
    assert(std::isfinite(NpcSimulation::CrowdOffset(1, north, 1.4f, .48f, 0, 0, &coincident, 1)));
    assert(NpcSimulation::CrowdOffset(1, north, 1.4f, .48f, .7f, .7f, nullptr, 0) == 0);
    grid.Build({{9, {1.8f, 0, 0}, .24f, 2}, {8, {.8f, 0, 0}, .24f, 2},
                {7, {.01f, 0, 0}, .24f, 2}});
    const auto nearestOnly = grid.Neighbors(1, {}, 3.4f, 1);
    assert(nearestOnly.size() == 1 && nearestOnly[0] == 7); // Closest must beat insertion/cell order.
    assert(grid.Neighbors(1, {}, 3.4f, 0).empty());

    // Parallel walkers starting overlapped must separate while preserving forward motion and goals.
    const std::vector<NpcNavNode> corridor = {{{0, 0, 0}, {1}}, {{0, 0, 20}, {0}}};
    NpcState pair[2];
    for (int i = 0; i < 2; ++i)
    {
        pair[i].actor = i + 1;
        pair[i].autonomous = true;
        pair[i].activity = NpcActivity::Travelling;
        pair[i].route = {0, 1};
        pair[i].routeCursor = 1;
        pair[i].goalNode = 1;
        pair[i].laneOffset = .32f;
        pair[i].position = {.32f, 0, i * .05f};
    }
    for (int frame = 0; frame < 120; ++frame)
    {
        const auto a = pair[0].position, b = pair[1].position;
        for (int i = 0; i < 2; ++i)
        {
            auto &p = pair[i];
            const auto other = i == 0 ? b : a;
            const NpcAvoidanceNeighbor neighbor = {pair[1 - i].actor,
                {other.x - p.position.x, 0, other.z - p.position.z}, {0, 0, pair[1 - i].speed}, .48f};
            p.avoidanceTarget = NpcSimulation::CrowdOffset(p.actor, north, p.speed, .48f,
                p.avoidance, p.avoidanceTarget, &neighbor, 1);
            NpcSimulation::AdvanceStreet(p, corridor, 1.f / 60, [](ActorVector, ActorVector) { return true; });
            assert(p.activity == NpcActivity::Travelling && p.goalNode == 1 && p.route.size() == 2);
        }
    }
    assert(std::hypot(pair[0].position.x - pair[1].position.x,
                      pair[0].position.z - pair[1].position.z) >= .96f);
    assert(pair[0].position.z > 2.5f && pair[1].position.z > 2.5f); // No waiting or forward speed penalty.

    // A held crowd target/zero lateral delta must not pin the NPC against the front of a prop.
    // Clearance boxes below already include the body radius, just like NpcStreetClear's sweep.
    const auto propClear = [](ActorVector a, ActorVector b) {
        a.x -= 1.2f; a.z -= 2;
        b.x -= 1.2f; b.z -= 2;
        return NpcCollision::BoxClear(a, b, .6f, 1.f, true);
    };
    for (float tick : {1.f / 60, .25f}) // Near frame updates and distant 4 Hz simulation.
    {
        NpcState pinned = pair[0];
        pinned.position = {1.02f, 0, .99f};
        pinned.node = 0;
        pinned.routeCursor = 1;
        pinned.avoidance = pinned.avoidanceTarget = .7f;
        pinned.avoidanceRecovery = 0;
        const auto route = pinned.route;
        float inwardTravel = 0;
        for (int frame = 0; frame < static_cast<int>(5 / tick); ++frame)
        {
            const auto previous = pinned.position;
            pinned.avoidanceTarget = .7f; // A nearby parallel walker persists, not just a one-frame event.
            NpcSimulation::AdvanceStreet(pinned, corridor, tick, propClear);
            inwardTravel += (std::max)(0.f, previous.x - pinned.position.x);
            assert(propClear(pinned.position, pinned.position)); // Accepted legs, not their corner-cutting chord.
            assert(pinned.route == route && pinned.goalNode == 1 && pinned.activity == NpcActivity::Travelling);
            assert(!pinned.waiting && std::abs(pinned.position.x - previous.x) <=
                   (NpcCrowd::SidestepSpeed + pinned.speed) * tick + .0001f);
        }
        assert(inwardTravel > .4f && pinned.position.z > 4); // Escapes without replan, destination change or teleport.
    }
    // Old clearance-margin overlap can escape, but cannot move deeper, tangentially, or through a box.
    assert(NpcCollision::BoxClear({.99f, 0, 0}, {1.05f, 0, 0}, 1, 1, true));
    assert(!NpcCollision::BoxClear({.99f, 0, 0}, {.95f, 0, 0}, 1, 1, true));
    assert(!NpcCollision::BoxClear({.99f, 0, 0}, {.99f, 0, .1f}, 1, 1, true));
    assert(!NpcCollision::BoxClear({.99f, 0, 0}, {1.05f, 0, 0}, 1, 1)); // Social sight stays strict.
    assert(!NpcCollision::BoxClear({-2, 0, 0}, {2, 0, 0}, .01f, 1, true)); // A thin post cannot be skipped.
    assert(NpcCollision::BoxClear({-2, 0, 1}, {2, 0, 1}, 1, 1)); // Tangency is not penetration.
    assert(NpcCollision::BoxClear({2, 0, 2}, {2, 0, 2}, 1, 1));
    NpcState embedded = pair[0];
    embedded.position = {.61f, 0, 2}; // 1 cm inside the prop's left clearance margin.
    embedded.avoidance = embedded.avoidanceTarget = .29f;
    embedded.routeCursor = 1;
    for (int i = 0; i < 240; ++i)
        NpcSimulation::AdvanceStreet(embedded, corridor, 1.f / 60, propClear);
    assert(embedded.position.z > 3.5f);
    const NpcWalkArea rotatedPaving = {{0, 0, 0}, {2, 0, 2}, {-2, 0, 2}};
    assert(rotatedPaving.OutsideDistance({0, 0, 1}) < .0001f);
    assert(std::abs(rotatedPaving.OutsideDistance({2, 0, 0}) - std::sqrt(2.f)) < .0001f);

    // Per-leg sweeps allow a valid corner whose chord hits a prop, and veto a genuinely blocked leg.
    const std::vector<NpcNavNode> corner = {{{0, 0, 0}, {1}}, {{0, 0, 2}, {0, 2}}, {{2, 0, 2}, {1}}};
    NpcState turning;
    turning.autonomous = true;
    turning.activity = NpcActivity::Travelling;
    turning.route = {0, 1, 2};
    turning.routeCursor = 1;
    turning.position = {0, 0, 1.8f};
    const auto cornerClear = [](ActorVector a, ActorVector b) {
        a.x -= .1f; a.z -= 1.9f;
        b.x -= .1f; b.z -= 1.9f;
        return NpcCollision::BoxClear(a, b, .04f, .04f);
    };
    assert(!cornerClear(turning.position, {.22f, 0, 2})); // Old single-chord check falsely rejected this turn.
    NpcSimulation::AdvanceStreet(turning, corner, .3f, cornerClear);
    assert(turning.node == 1 && turning.routeCursor == 2 && turning.position.x > .2f);
    turning.position = {0, 0, 1.8f};
    turning.node = 0;
    turning.routeCursor = 1;
    NpcSimulation::AdvanceStreet(turning, corner, .3f, [](ActorVector a, ActorVector b) {
        a.z -= 1.9f; b.z -= 1.9f;
        return NpcCollision::BoxClear(a, b, .04f, .04f);
    });
    assert(turning.node == 0 && turning.routeCursor == 1 && turning.position.z == 1.8f);
    // Player collision is supplied separately from other NPCs and is checked on every accepted leg.
    NpcState playerBlocked = pair[0];
    playerBlocked.position = {.32f, 0, .3f};
    playerBlocked.avoidance = playerBlocked.avoidanceTarget = 0;
    playerBlocked.routeCursor = 1;
    const std::vector<NpcCollisionBody> playerProxy = {{999, {.32f, 0, 1}, .4f, 2}};
    for (int i = 0; i < 120; ++i)
        NpcSimulation::AdvanceStreet(playerBlocked, corridor, 1.f / 60, [&](ActorVector a, ActorVector b) {
            return !NpcCollision::Blocker(playerBlocked.actor, a, b, NpcCollision::Radius, 2, playerProxy);
        });
    assert(std::hypot(playerBlocked.position.x - .32f, playerBlocked.position.z - 1) >= .64f - .0001f);

    // Player on the centerline with a wall on the preferred side: keep the same goal and pass left.
    NpcState narrowPass;
    narrowPass.actor = 200;
    narrowPass.autonomous = true;
    narrowPass.activity = NpcActivity::Travelling;
    narrowPass.route = {0,1};
    narrowPass.routeCursor = 1;
    narrowPass.goalNode = 1;
    narrowPass.position = {.32f,0,0};
    narrowPass.laneOffset = .32f;
    const std::vector<NpcCollisionBody> narrowPlayer = {{999,{0,0,1.5f},.4f,2.1f}};
    const auto narrowClear = [&](ActorVector a, ActorVector b) {
        return (std::min)(a.x,b.x) >= -.9f && (std::max)(a.x,b.x) <= .48f &&
            !NpcCollision::Blocker(narrowPass.actor,a,b,NpcCollision::Radius,2.1f,narrowPlayer);
    };
    for(int frame=0; frame<600; ++frame)
    {
        narrowPass.avoidanceTarget = .8f;
        NpcSimulation::AdvanceStreet(narrowPass,corridor,1.f/60,narrowClear);
    }
    assert(narrowPass.position.z>5 && narrowPass.goalNode==1 && narrowPass.route.size()==2);

    NpcState passingA, passingB;
    passingA.actor = 40;
    passingB.actor = 41;
    passingA.autonomous = passingB.autonomous = true;
    passingA.activity = passingB.activity = NpcActivity::Travelling;
    passingA.position = {0, 0, 0};
    passingB.position = {1.2f, 0, 0};
    passingA.route = {0, 1};
    passingB.route = {1, 0};
    passingA.goalNode = 1;
    passingB.goalNode = 0;
    passingA.moving = passingB.moving = true;
    assert(NpcSimulation::BeginChat(passingA, passingB));
    assert(passingA.passingChat && passingB.passingChat);
    assert(passingA.activity == NpcActivity::Travelling && passingA.route.size() == 2 && passingA.goalNode == 1);
    passingA.avoidance = .2f;
    passingA.laneOffset = .32f;
    NpcSimulation::Advance(passingA, graph, .1f);
    assert(passingA.goalNode == 1 && passingA.route.size() == 2); // Soft offset cannot replan/cancel a trip.
    NpcSimulation::EndChat(passingA);
    NpcSimulation::EndChat(passingB);
    assert(!passingA.socialPartner && passingA.activity == NpcActivity::Travelling && passingA.goalNode == 1);
}
