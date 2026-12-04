#include "stdafx.h"
#include "NpcSimulation.h"
#include "NpcNameData.h"
#include <algorithm>
#include <cmath>
#include <limits>
#include <queue>
#include <functional>
#include <utility>

namespace
{
// Not in Occupations[]: citizenship and a passerby life role are not professions.
constexpr NpcOccupationInfo Passerby = {
    L"일반 행인", NpcRole::Worker, NpcWorkplace::PublicSpace, {540, 1080, 1260}, L"거리 구경",
    L"거리를 걷다가 마음에 드는 가게가 있으면 둘러보고 있습니다.",
    NpcRaceAccess::All, NpcMobility::DailyRoutine};
constexpr NpcOccupationInfo Occupations[] = {
    {L"탐험가", NpcRole::Explorer, NpcWorkplace::SupplyPoint, {360, 1020, 1200}, L"원정 준비",
     L"도시에서는 장비와 보급품을 점검하며 다음 미궁 탐사를 준비합니다.", NpcRaceAccess::All, NpcMobility::DailyRoutine},
    {L"상인", NpcRole::Merchant, NpcWorkplace::Shop, {0, 0, 0}, L"상품 정리",
     L"탐사 전에 필요한 보급품을 미리 챙기세요. 미궁 안에서는 작은 준비도 큰 차이가 납니다.", NpcRaceAccess::HumanOnly},
    {L"대장장이", NpcRole::Worker, NpcWorkplace::Workshop, {0, 0, 0}, L"장비 손질",
     L"무기와 방어구는 돌아올 때마다 상태를 살펴야 합니다. 작은 손상도 그냥 넘기지 마세요.", NpcRaceAccess::DwarfOnly},
    {L"연금술사", NpcRole::Worker, NpcWorkplace::Workshop, {0, 0, 0}, L"재료 점검",
     L"물약과 연금 재료를 연구하는 공방입니다. 조제·제작·재료 거래는 아직 준비 중입니다. 회복 포션과 치료품은 잡화점에서 구매하세요.", NpcRaceAccess::HumanOnly},
    {L"감정사", NpcRole::Worker, NpcWorkplace::Shop, {0, 0, 0}, L"물품 감정 준비",
     L"겉모습만 보고 물건의 가치를 판단하면 곤란합니다. 특히 미궁에서 가져온 물건은요.", NpcRaceAccess::HumanOnly},
    {L"여관 운영자", NpcRole::Merchant, NpcWorkplace::Inn, {0, 0, 0}, L"숙박 준비",
     L"미궁에서 돌아왔다면 먼저 푹 쉬세요. 피로한 채로 다음 원정을 준비하면 몸이 버티지 못합니다.", NpcRaceAccess::HumanOrBeastman},
    {L"요리사", NpcRole::Worker, NpcWorkplace::Inn, {0, 0, 0}, L"식사 준비",
     L"사람이 몰리기 전에 식사 준비를 해 두어야 합니다. 탐험가 손님들은 특히 많이 드시거든요.", NpcRaceAccess::HumanOrBeastman},
    {L"행정 사무관", NpcRole::Worker, NpcWorkplace::Administration, {0, 0, 0}, L"서류 정리",
     L"행정청에서 서류를 다루고 있습니다. 업무마다 필요한 기록이 달라 정리가 중요하지요.", NpcRaceAccess::HumanOnly},
    {L"길드 사무원", NpcRole::Worker, NpcWorkplace::Guild, {0, 0, 0}, L"탐사 기록 정리",
     L"길드에서 탐험가 관련 서류를 다룹니다. 마석 환전은 환전소를 이용해 주세요.", NpcRaceAccess::HumanOnly},
    {L"길드 조사관", NpcRole::Worker, NpcWorkplace::Guild, {0, 0, 0}, L"사건 기록 검토",
     L"길드에 접수된 사건의 기록을 살핍니다. 탐사 중 무슨 일을 겪었는지 정확히 기억해 두세요.", NpcRaceAccess::HumanOnly},
    {L"법관", NpcRole::Worker, NpcWorkplace::Administration, {0, 0, 0}, L"법률 자료 검토",
     L"사건을 판단할 때는 소문보다 기록과 근거를 살펴야 합니다.", NpcRaceAccess::HumanOnly},
    {L"신관", NpcRole::Worker, NpcWorkplace::Temple, {0, 0, 0}, L"기도와 예배 준비",
     L"흡수한 정수를 내려놓고 싶으시면 도와드릴 수 있어요.", NpcRaceAccess::HumanOnly},
    {L"마법사", NpcRole::Worker, NpcWorkplace::MageTower, {480, 1080, 1260}, L"마법 연구 준비",
     L"마탑에서 술식과 연구 자료를 살피고 있습니다. 주문 교육과 판매는 아직 준비되지 않았습니다.", NpcRaceAccess::HumanOnly, NpcMobility::DailyRoutine},
    {L"성기사", NpcRole::Worker, NpcWorkplace::Temple, {0, 0, 0}, L"신전 경계",
     L"이 자리에서 신전을 지키고 있습니다. 통로를 비워 주시면 감사하겠습니다.", NpcRaceAccess::HumanOnly},
    {L"이능술사", NpcRole::Explorer, NpcWorkplace::SupplyPoint, {360, 1020, 1200}, L"원정 준비",
     L"몸에 깃든 정수의 권능을 다룹니다.", NpcRaceAccess::All, NpcMobility::DailyRoutine},
    {L"소환술사", NpcRole::Explorer, NpcWorkplace::SupplyPoint, {360, 1020, 1200}, L"원정 준비",
     L"소환한 존재와 함께 싸웁니다.", NpcRaceAccess::All, NpcMobility::DailyRoutine},
};
static_assert(sizeof(Occupations) / sizeof(Occupations[0]) == static_cast<size_t>(NpcOccupation::Count),
              "Every occupation needs a profile");

// Game-design traits inspired by the setting, not canonical percentages or race-wide absolutes.
struct Disposition { unsigned social, visit; float cooldown, browse; };
constexpr Disposition Dispositions[] = {
    {75,35,12,1.5f}, {15,35,25,1.5f}, {40,55,25,3.f}, {40,65,25,1.5f},
    {65,35,14,1.4f}, {25,50,28,2.4f}, {12,30,35,1.3f}, {55,40,18,2.f},
    {45,60,20,1.8f}, {25,55,28,2.8f}, {30,70,25,3.5f}, {22,45,30,2.f}};
static_assert(sizeof(Dispositions) / sizeof(Dispositions[0]) == static_cast<size_t>(NpcPersonality::Count),
              "Every personality must affect behavior");

// User-authored race pools, in NpcRace order. Columns follow NpcInterest exactly.
//                    shop food gear faith rest spell supply income team train tradition material trade maze spirit beast
constexpr unsigned RaceInterests[][static_cast<size_t>(NpcInterest::Count)] = {
    {1,1,1,1,1,1,1,1,1,1,0,1,1,1,0,0}, // Human; spell research also requires Mage.
    {0,1,1,0,0,0,0,0,1,1,1,0,0,0,0,0}, // Barbarian
    {0,0,1,0,0,0,1,1,1,1,1,1,1,1,0,0}, // Dwarf
    {1,1,1,0,1,0,1,1,1,1,0,1,1,1,1,0}, // Elf
    {1,1,1,0,1,0,1,1,1,1,0,1,1,1,0,1}}; // Beastman (all four approved tribes)
static_assert(sizeof(RaceInterests) / sizeof(RaceInterests[0]) == static_cast<size_t>(NpcRace::Beastman) + 1,
              "Review every race interest pool");

// Provisional game design, NOT a canonical personality taxonomy.
// 0 = excluded, 1 = low, 2 = ordinary, 3 = strong, 4 = preferred. Same columns as above.
constexpr unsigned PersonalityInterests[][static_cast<size_t>(NpcInterest::Count)] = {
    {2,3,1,2,3,1,1,1,4,1,3,1,3,2,2,2}, // Sociable
    {1,1,3,2,3,3,3,2,1,2,2,3,1,3,3,3}, // Reserved
    {3,2,2,1,3,4,2,1,2,2,2,4,2,4,4,4}, // Curious
    {2,2,4,1,1,2,4,4,2,3,1,4,4,3,1,1}, // Practical
    {0,4,3,1,0,1,2,0,4,4,3,1,0,2,1,1}, // Bold
    {2,2,4,2,2,2,4,3,2,3,2,3,2,4,2,2}, // Cautious
    {1,1,3,1,2,2,4,4,0,3,1,2,3,4,1,1}, // Suspicious
    {1,2,3,3,1,1,3,1,4,3,4,1,1,3,3,3}, // Loyal
    {0,1,4,1,0,4,3,4,3,4,2,3,4,4,3,3}, // Ambitious
    {4,2,4,1,1,1,4,4,1,2,2,4,4,2,1,1}, // Frugal
    {3,2,4,2,1,4,4,3,2,3,3,4,4,4,3,3}, // Meticulous
    {0,1,4,2,0,4,2,1,3,4,4,3,2,3,4,4}}; // Proud
static_assert(sizeof(PersonalityInterests) / sizeof(PersonalityInterests[0]) == static_cast<size_t>(NpcPersonality::Count),
              "Review every personality interest row");
const Disposition &Traits(const NpcState &npc)
{
    const size_t i = static_cast<size_t>(npc.personality);
    return Dispositions[i < static_cast<size_t>(NpcPersonality::Count) ? i : 1];
}
unsigned ConversationTopic(const NpcState &npc)
{
    if (!NpcSimulation::InterestWeight(npc, npc.interest)) return npc.occupation == NpcOccupation::Explorer ? 2u : 0u;
    switch (npc.interest)
    {
    case NpcInterest::Food: return 4;
    case NpcInterest::Earnings: return 6;
    case NpcInterest::Equipment: return 8;
    case NpcInterest::Supplies: return 10;
    case NpcInterest::Fellowship: return 12;
    case NpcInterest::Training: return 14;
    case NpcInterest::Tradition: return 16;
    case NpcInterest::Faith: return 18;
    case NpcInterest::Arcane: return 20;
    case NpcInterest::Materials: return 22;
    case NpcInterest::Spirits: return 24;
    case NpcInterest::SoulBeasts: return 26;
    case NpcInterest::Shopping: case NpcInterest::Trade: return 28;
    case NpcInterest::Exploration: return 30;
    default: return npc.occupation == NpcOccupation::Explorer ? 2u : 0u;
    }
}
}

const NpcOccupationInfo &NpcOccupationDetails(NpcOccupation occupation)
{
    if (occupation == NpcOccupation::None)
        return Passerby;
    const size_t index = static_cast<size_t>(occupation);
    return Occupations[index < static_cast<size_t>(NpcOccupation::Count) ? index : 0];
}

bool NpcOccupationAllowed(NpcRace race, NpcOccupation occupation)
{
    if (static_cast<size_t>(occupation) >= static_cast<size_t>(NpcOccupation::Count) ||
        static_cast<unsigned>(race) > static_cast<unsigned>(NpcRace::Beastman))
        return false;
    switch (NpcOccupationDetails(occupation).races)
    {
    case NpcRaceAccess::All:
        return true;
    case NpcRaceAccess::HumanOnly:
        return race == NpcRace::Human;
    case NpcRaceAccess::DwarfOnly:
        return race == NpcRace::Dwarf;
    case NpcRaceAccess::HumanOrBeastman:
        return race == NpcRace::Human || race == NpcRace::Beastman;
    }
    return false;
}

bool NpcOccupationIsStationary(NpcOccupation occupation)
{
    return NpcOccupationDetails(occupation).mobility == NpcMobility::Stationary;
}

NpcPopulationBudget PlanNpcPopulation(size_t capacity, bool hasFacilities, bool hasMageTower, size_t facilityCount)
{
    NpcPopulationBudget budget;
    budget.mages = hasMageTower ? (std::min)(size_t{2}, capacity) : 0;
    budget.facilities = hasFacilities ? (std::min)(facilityCount, capacity - budget.mages) : 0;
    const size_t ambient = capacity - budget.facilities - budget.mages;
    budget.explorers = (ambient + 2) / 4; // Nearest whole person; never a percentage of service NPCs.
    budget.passersby = ambient - budget.explorers;
    return budget;
}

NpcOccupation AmbientNpcOccupation(size_t ordinal, const NpcPopulationBudget &budget)
{
    const size_t ambient = budget.Ambient();
    if (!ambient || ordinal >= ambient)
        return NpcOccupation::None;
    // Spread explorer slots across the crowd instead of grouping all of them together.
    return (ordinal + 1) * budget.explorers / ambient > ordinal * budget.explorers / ambient
               ? NpcOccupation::Explorer : NpcOccupation::None;
}

int NpcSimulation::Destination(const NpcState &npc, double minutes)
{
    return NpcOccupationIsStationary(npc.occupation) ? 1 : npc.schedule.Destination(minutes);
}

const wchar_t *NpcSocialClassName(NpcSocialClass socialClass)
{
    return socialClass == NpcSocialClass::Noble ? L"귀족" : L"평민";
}

const wchar_t *NpcCombatRoleName(NpcCombatRole role)
{
    constexpr const wchar_t *names[] = {L"없음", L"방패 전사", L"대검 전사", L"궁수", L"석궁수", L"단검 전투", L"후열 마법", L"후열 지원"};
    const size_t index = static_cast<size_t>(role);
    return names[index < sizeof(names) / sizeof(names[0]) ? index : 0];
}

const wchar_t *NpcFieldDutyName(NpcFieldDuty duty)
{
    if (duty == NpcFieldDuty::Scout) return L"탐색꾼";
    if (duty == NpcFieldDuty::Guide) return L"길잡이";
    return L"";
}

const wchar_t *NpcCombatTalentName(NpcCombatTalent talent)
{
    constexpr const wchar_t *names[] = {L"", L"정령 화살", L"얼음창·부식·칼날 폭풍",
        L"치유·정화", L"신성 강화·수호", L"고블린 정수", L"구울 소환"};
    const size_t index = static_cast<size_t>(talent);
    return names[index < sizeof(names) / sizeof(names[0]) ? index : 0];
}

void AssignExplorerCombat(NpcState &npc, std::uint32_t seed)
{
    using Role = NpcCombatRole;
    if (npc.combatRole != Role::None) return;
    if (npc.race == NpcRace::Barbarian)
    {
        npc.combatRole = seed % 2 ? Role::Guardian : Role::Melee;
        return;
    }
    constexpr Role roles[] = {Role::Guardian, Role::Melee, Role::Ranged, Role::Scout, Role::Skirmisher};
    npc.combatRole = roles[seed % 5];
    if (npc.combatRole == Role::Scout || (npc.combatRole == Role::Ranged && seed % 3 == 0))
        npc.fieldDuty = NpcFieldDuty::Scout;
    else if (seed % 5 == 2 || seed % 11 == 0)
        npc.fieldDuty = NpcFieldDuty::Guide;
    if (npc.combatRole == Role::Ranged && npc.race == NpcRace::Elf && seed % 3 != 0)
        npc.combatTalent = NpcCombatTalent::SpiritArrow;
}

int NpcSchedule::Destination(double minutes) const
{
    const int time = static_cast<int>(std::fmod((std::max)(0.0, minutes), 1440.0));

    if (time < leaveHome || time >= returnHome)
        return 0;

    return time < leaveWork ? 1 : 2;
}

bool NpcSimulation::Plan(NpcState &npc, const std::vector<NpcNavNode> &graph, int destination, const EdgeClear &clear)
{
    if (NpcOccupationIsStationary(npc.occupation))
        return false; // Fixed service posts do not join commute or crowd-yield routes.
    npc.destination = destination;

    if (destination < 0 || destination > 2)
    {
        npc.activity = NpcActivity::Unreachable;
        return false;
    }

    return PlanNode(npc, graph, npc.places[destination], clear);
}

bool NpcSimulation::PlanNode(NpcState &npc, const std::vector<NpcNavNode> &graph, size_t target, const EdgeClear &clear)
{
    if (NpcOccupationIsStationary(npc.occupation))
        return false;
    if (npc.node >= graph.size() || target >= graph.size() ||
        graph[npc.node].component != graph[target].component ||
        (clear && !clear(npc.position, graph[npc.node].position)))
    {
        npc.activity = NpcActivity::Unreachable;
        return false;
    }

    const size_t missing = graph.size();
    std::vector<float> distance(graph.size(), (std::numeric_limits<float>::max)());
    std::vector<size_t> parent(graph.size(), missing);
    using Entry = std::pair<float, size_t>;
    std::priority_queue<Entry, std::vector<Entry>, std::greater<Entry>> open;
    const auto heuristic = [&](size_t node) {
        return std::hypot(graph[node].position.x - graph[target].position.x,
                          graph[node].position.z - graph[target].position.z);
    };
    distance[npc.node] = 0;
    open.push({heuristic(npc.node), npc.node});
    size_t expanded = 0;

    while (!open.empty() && expanded < NpcCrowd::PathExpansionLimit)
    {
        const auto current = open.top();
        open.pop();

        if (current.first > distance[current.second] + heuristic(current.second))
            continue;
        ++expanded;

        if (current.second == target)
            break;

        const auto a = graph[current.second].position;

        for (size_t next : graph[current.second].neighbors)
        {
            if (next >= graph.size())
                continue;

            const auto b = graph[next].position;

            if (clear && !clear(a, b))
                continue;

            const float cost = distance[current.second] + std::hypot(a.x - b.x, a.z - b.z);

            if (cost >= distance[next])
                continue;

            distance[next] = cost;
            parent[next] = current.second;
            open.push({cost + heuristic(next), next});
        }
    }

    if (target != npc.node && parent[target] == missing)
    {
        npc.activity = NpcActivity::Unreachable;
        return false;
    }

    npc.route.clear();
    npc.routeCursor = 0;
    npc.avoidanceSlide = 0;
    npc.avoidanceProbeAfter = 0;

    for (size_t node = target; node != npc.node; node = parent[node])
        npc.route.push_back(node);

    // Return to the current edge's start before taking a newly planned route.
    npc.route.push_back(npc.node);
    std::reverse(npc.route.begin(), npc.route.end());
    npc.activity = NpcActivity::Travelling;
    return true;
}

void NpcSimulation::Advance(NpcState &npc, const std::vector<NpcNavNode> &graph, float seconds,
                            const EdgeClear &clear)
{
    if (NpcOccupationIsStationary(npc.occupation) || npc.activity != NpcActivity::Travelling)
        return;

    float budget = (std::max)(0.f, seconds) * npc.speed;

    while (npc.routeCursor < npc.route.size())
    {
        const size_t next = npc.route[npc.routeCursor];

        if (next >= graph.size())
        {
            npc.activity = NpcActivity::Unreachable;
            return;
        }

        const auto target = RoutePoint(npc, graph, npc.routeCursor);
        const float dx = target.x - npc.position.x, dz = target.z - npc.position.z, length = std::hypot(dx, dz);
        const float fraction = length > .0001f ? (std::min)(1.f, budget / length) : 1.f;
        const ActorVector end = length <= budget + .0001f ? target :
            ActorVector{npc.position.x + dx * fraction, npc.position.y, npc.position.z + dz * fraction};
        // Check each leg, not the chord across a turn (which can miss or cut a corner).
        if (clear && !clear(npc.position, end))
            return;

        if (length > .0001f)
            npc.yaw = -std::atan2(dx, dz);

        if (length <= budget + .0001f)
        {
            npc.position = target;
            npc.node = next;
            ++npc.routeCursor;
            budget = (std::max)(0.f, budget - length);
        }
        else
        {
            npc.position.x += dx * budget / length;
            npc.position.z += dz * budget / length;
            break;
        }
    }

    if (npc.routeCursor == npc.route.size())
        npc.activity = npc.autonomous ? (npc.visiting == NpcWorkplace::PublicSpace ? NpcActivity::Rest : NpcActivity::Browsing)
                       : npc.destination == 0   ? NpcActivity::Home
                       : npc.destination == 1 ? NpcActivity::Work
                                              : NpcActivity::Rest;
}

void NpcSimulation::AdvanceStreet(NpcState &npc, const std::vector<NpcNavNode> &graph, float seconds,
                                  const EdgeClear &clear)
{
    if (NpcOccupationIsStationary(npc.occupation) || npc.activity != NpcActivity::Travelling || seconds <= 0 ||
        npc.routeCursor >= npc.route.size())
        return;
    if (npc.route[npc.routeCursor] >= graph.size())
    {
        npc.activity = NpcActivity::Unreachable;
        return;
    }
    // Save only motion fields: no copies of names, rumors, route vectors, or extra path searches.
    const auto before = npc.position;
    const auto node = npc.node, cursor = npc.routeCursor;
    const auto activity = npc.activity;
    const float yaw = npc.yaw, oldOffset = npc.avoidance;
    const auto forward = RouteDirection(npc, graph);
    const ActorVector right = {forward.z, 0, -forward.x};
    const float limit = NpcCrowd::SidestepSpeed * seconds;
    npc.avoidanceRecovery = (std::max)(0.f, npc.avoidanceRecovery - seconds);
    npc.avoidanceProbeAfter = (std::max)(0.f, npc.avoidanceProbeAfter - seconds);
    if (npc.avoidanceRecovery <= 0) npc.avoidanceSlide = 0;
    const auto restore = [&]() {
        npc.position = before;
        npc.node = node;
        npc.routeCursor = cursor;
        npc.yaw = yaw;
        npc.avoidance = oldOffset;
        npc.activity = activity;
    };
    const auto attempt = [&](float step, float offset, bool advance) {
        restore();
        const ActorVector side = {before.x + right.x * step, before.y, before.z + right.z * step};
        if (std::abs(step) > .000001f && clear && !clear(before, side))
            return false;
        npc.position = side;
        npc.avoidance = offset;
        bool blocked = false;
        if (advance)
            Advance(npc, graph, seconds, [&](ActorVector a, ActorVector b) {
                if (clear && !clear(a, b)) blocked = true;
                return !blocked;
            });
        return !blocked;
    };
    const float target = npc.avoidanceRecovery > 0 ?
        (npc.avoidanceSlide != 0 ? npc.avoidancePassOffset : -npc.laneOffset) : npc.avoidanceTarget;
    const float step = (std::clamp)(target - oldOffset, -limit, limit);
    if (attempt(step, oldOffset + step, true))
        return;
    if (npc.avoidanceSlide != 0 && std::abs(step) > .00001f && attempt(step, oldOffset + step, false))
        return; // Keep progressing toward the already-checked passing side before turning forward.

    // A zero/reversed delta can still aim at the SAME obstructed offset forever.
    // Recover toward the *actual* centerline, including the personal lane offset.
    // The short hold prevents a persistent neighbor from pushing us back into the wall each tick.
    npc.avoidanceRecovery = .8f;
    npc.avoidanceTarget = -npc.laneOffset;
    const size_t edge = cursor ? cursor : (npc.route.size() > 1 ? 1 : 0);
    if (npc.route[edge ? edge - 1 : 0] >= graph.size())
    {
        restore();
        return;
    }
    const auto origin = graph[npc.route[edge ? edge - 1 : 0]].position;
    const float sideDistance = (before.x - origin.x) * right.x + (before.z - origin.z) * right.z;
    const float inward = (std::clamp)(-sideDistance, -limit, limit);
    const float offset = (std::clamp)(sideDistance + inward - npc.laneOffset,
                                     -NpcCrowd::AvoidanceLimit, NpcCrowd::AvoidanceLimit);
    if (attempt(inward, offset, true))
        return;
    // A tiny sidestep can lead into a cul-de-sac between a player and a wall.
    // Check a complete lateral/forward passing corridor before committing to that side.
    const float preferred = target < oldOffset ? -1.f : 1.f;
    const float maxSide = npc.laneOffset + NpcCrowd::AvoidanceLimit;
    npc.avoidanceSlide = 0;
    if (npc.avoidanceProbeAfter <= 0)
    {
        npc.avoidanceProbeAfter = .25f; // At most four bounded local probe batches per second per stuck walker.
        for (float direction : {preferred, -preferred})
        {
            for (float reach : {.4f, .8f, 1.2f})
                {
                    if (std::abs(sideDistance + direction * reach) > maxSide + .0001f) continue;
                    const ActorVector side{before.x + right.x * direction * reach, before.y,
                                           before.z + right.z * direction * reach};
                    const ActorVector ahead{side.x + forward.x * .9f, side.y, side.z + forward.z * .9f};
                    if (clear && (!clear(before, side) || !clear(side, ahead))) continue;
                    const float sideways = direction * limit;
                    const float slideOffset = sideDistance + sideways - npc.laneOffset;
                    if (attempt(sideways, slideOffset, true) || attempt(sideways, slideOffset, false))
                    {
                        npc.avoidanceSlide = direction;
                        npc.avoidancePassOffset = sideDistance + direction * reach - npc.laneOffset;
                        npc.avoidanceRecovery = 2.f;
                        return;
                    }
                }
        }
    }
    // The forward leg may be blocked until the body has moved inward for several ticks.
    // Keep that safe lateral progress instead of rolling it back along with the forward leg.
    if (std::abs(inward) > .00001f && attempt(inward, offset, false))
        return;
    restore();
    // Old frames may already be wedged into the wrong side. Back out locally
    // until a checked side becomes available; preserve every route node and the final destination.
    const float backLimit = (std::max)(0.f, (before.x - origin.x) * forward.x + (before.z - origin.z) * forward.z);
    const float backStep = (std::min)({limit, npc.speed * seconds, backLimit});
    const ActorVector back{before.x - forward.x * backStep, before.y, before.z - forward.z * backStep};
    if (clear && clear(before, back)) npc.position = back;
}

std::uint32_t NpcSimulation::Random(NpcState &npc)
{
    auto x = npc.random ? npc.random : 1u;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    return npc.random = x;
}

bool NpcWalkArea::Contains(ActorVector p, float radius) const
{
    const float uu = u.x * u.x + u.z * u.z, vv = v.x * v.x + v.z * v.z;
    if (uu < .0001f || vv < .0001f)
        return false;
    const float dx = p.x - origin.x, dz = p.z - origin.z;
    const float a = (dx * u.x + dz * u.z) / uu, b = (dx * v.x + dz * v.z) / vv;
    const float mu = radius > 0 ? radius / std::sqrt(uu) : 0, mv = radius > 0 ? radius / std::sqrt(vv) : 0;
    return a >= mu - .0001f && a <= 1 - mu + .0001f && b >= mv - .0001f && b <= 1 - mv + .0001f;
}

float NpcWalkArea::OutsideDistance(ActorVector p) const
{
    const float width = std::hypot(u.x, u.z), depth = std::hypot(v.x, v.z);
    if (width < .0001f || depth < .0001f)
        return 1.e30f;
    const float dx = p.x - origin.x, dz = p.z - origin.z;
    const float a = (dx * u.x + dz * u.z) / width, b = (dx * v.x + dz * v.z) / depth;
    return std::hypot(a - (std::clamp)(a, 0.f, width), b - (std::clamp)(b, 0.f, depth));
}

std::vector<ActorVector> NpcWalkArea::Samples(float spacing, float radius) const
{
    std::vector<ActorVector> points;
    const float width = std::hypot(u.x, u.z), depth = std::hypot(v.x, v.z);
    if (spacing <= 0 || width <= 2 * radius || depth <= 2 * radius)
        return points;
    spacing = (std::max)(spacing, std::sqrt(width * depth / 1024.f));
    const int nx = (std::max)(1, static_cast<int>(std::ceil((width - 2 * radius) / spacing)));
    const int nz = (std::max)(1, static_cast<int>(std::ceil((depth - 2 * radius) / spacing)));
    for (int x = 0; x <= nx; ++x)
        for (int z = 0; z <= nz; ++z)
        {
            const float a = radius / width + (1 - 2 * radius / width) * x / nx;
            const float b = radius / depth + (1 - 2 * radius / depth) * z / nz;
            points.push_back({origin.x + u.x * a + v.x * b, .04f, origin.z + u.z * a + v.z * b});
        }
    return points;
}

void NpcSimulation::ConfigureStreetLife(NpcState &npc, std::uint32_t seed)
{
    npc.random = (seed + 1u) * 747796405u + 2891336453u;
    std::array<unsigned, static_cast<size_t>(NpcPersonality::Count)> personalities{};
    std::array<unsigned, static_cast<size_t>(NpcInterest::Count)> interests{};
    for (size_t i = 0; i < personalities.size(); ++i)
        personalities[i] = PersonalityWeight(npc, static_cast<NpcPersonality>(i));
    const auto select = [&](const auto &weights) {
        unsigned total = 0;
        for (const auto weight : weights) total += weight;
        if (!total) return weights.size(); // Fail closed: never fall back to a forbidden Shopping interest.
        unsigned roll = Random(npc) % total;
        for (size_t i = 0; i < weights.size(); ++i)
        {
            if (roll < weights[i]) return i;
            roll -= weights[i];
        }
        return weights.size();
    };
    npc.personality = static_cast<NpcPersonality>(select(personalities));
    // Select the NEW personality first: previous/default traits must not leak into interest selection.
    for (size_t i = 0; i < interests.size(); ++i)
        interests[i] = InterestWeight(npc, static_cast<NpcInterest>(i));
    npc.interest = static_cast<NpcInterest>(select(interests));
    npc.autonomous = !NpcOccupationIsStationary(npc.occupation);
    // Opposite travel directions get opposite lateral offsets, plus a small personal variation.
    npc.laneOffset = npc.autonomous ? .28f + (Random(npc) % 13) * .01f : 0;
    npc.socialAfter = 5.f + Random(npc) % 25;
    npc.decisionAfter = (Random(npc) % 10) * .1f;
}

unsigned NpcSimulation::PersonalityWeight(const NpcState &npc, NpcPersonality p)
{
    if (static_cast<size_t>(p) >= static_cast<size_t>(NpcPersonality::Count)) return 0;
    // User-authored eligibility precedes all cultural/profession bonuses: jobs cannot bypass it.
    if (npc.race == NpcRace::Barbarian && p != NpcPersonality::Bold &&
        p != NpcPersonality::Loyal && p != NpcPersonality::Proud) return 0;
    if (npc.race == NpcRace::Dwarf && p != NpcPersonality::Bold && p != NpcPersonality::Loyal &&
        p != NpcPersonality::Practical && p != NpcPersonality::Ambitious &&
        p != NpcPersonality::Meticulous && p != NpcPersonality::Proud) return 0;
    unsigned w = 4; // Individual variation within each race's allowed set.
    const auto add = [&](NpcPersonality value, unsigned amount) { if (p == value) w += amount; };
    switch (npc.race)
    {
    case NpcRace::Barbarian:
        add(NpcPersonality::Bold,18); add(NpcPersonality::Loyal,16);
        add(NpcPersonality::Proud,12); break;
    case NpcRace::Dwarf:
        add(NpcPersonality::Bold,12); add(NpcPersonality::Meticulous,12);
        add(NpcPersonality::Practical,10); add(NpcPersonality::Proud,8); break;
    case NpcRace::Elf:
        add(NpcPersonality::Cautious,12); add(NpcPersonality::Loyal,10);
        add(NpcPersonality::Proud,8); add(NpcPersonality::Reserved,6); break;
    case NpcRace::Beastman:
        add(NpcPersonality::Cautious,5); add(NpcPersonality::Practical,5);
        add(NpcPersonality::Sociable,4); add(NpcPersonality::Loyal,5); break;
    default: break;
    }
    switch (npc.occupation)
    {
    case NpcOccupation::Explorer:
        add(NpcPersonality::Cautious,12); add(NpcPersonality::Practical,10);
        add(NpcPersonality::Loyal,8); add(NpcPersonality::Ambitious,8); add(NpcPersonality::Suspicious,6); break;
    case NpcOccupation::Mage:
        add(NpcPersonality::Curious,18); add(NpcPersonality::Meticulous,16);
        add(NpcPersonality::Proud,10); add(NpcPersonality::Reserved,8); break;
    case NpcOccupation::Blacksmith:
        add(NpcPersonality::Meticulous,20); add(NpcPersonality::Practical,12); add(NpcPersonality::Proud,10); break;
    case NpcOccupation::Merchant: case NpcOccupation::Appraiser:
        add(NpcPersonality::Frugal,16); add(NpcPersonality::Practical,12); add(NpcPersonality::Meticulous,10);
        if (npc.occupation == NpcOccupation::Merchant) add(NpcPersonality::Sociable,10);
        break;
    case NpcOccupation::Alchemist:
        add(NpcPersonality::Curious,16); add(NpcPersonality::Meticulous,20); break;
    case NpcOccupation::Priest:
        add(NpcPersonality::Loyal,16); add(NpcPersonality::Meticulous,8); add(NpcPersonality::Reserved,6); break;
    case NpcOccupation::Paladin:
        add(NpcPersonality::Cautious,16); add(NpcPersonality::Loyal,16); add(NpcPersonality::Proud,10); break;
    case NpcOccupation::Administrator: case NpcOccupation::GuildClerk:
    case NpcOccupation::Investigator: case NpcOccupation::Judge:
        add(NpcPersonality::Meticulous,18); add(NpcPersonality::Cautious,12);
        if (npc.occupation == NpcOccupation::Investigator) add(NpcPersonality::Suspicious,8);
        break;
    case NpcOccupation::Innkeeper: case NpcOccupation::Cook:
        add(NpcPersonality::Sociable,12); add(NpcPersonality::Practical,10); add(NpcPersonality::Meticulous,6); break;
    default: break;
    }
    return w;
}

bool NpcSimulation::InterestAllowed(const NpcState &npc, NpcInterest interest)
{
    const size_t race = static_cast<size_t>(npc.race), i = static_cast<size_t>(interest);
    if (race >= sizeof(RaceInterests) / sizeof(RaceInterests[0]) || i >= static_cast<size_t>(NpcInterest::Count)) return false;
    if (!RaceInterests[race][i]) return false;
    if ((interest == NpcInterest::Training || interest == NpcInterest::Exploration) &&
        npc.occupation != NpcOccupation::Explorer) return false;
    // A training marker alone is not a mage profession; neither does it grant explorer-only interests.
    return interest != NpcInterest::Arcane || npc.occupation == NpcOccupation::Mage;
}

unsigned NpcSimulation::InterestAffinity(NpcPersonality personality, NpcInterest interest)
{
    const size_t p = static_cast<size_t>(personality), i = static_cast<size_t>(interest);
    if (p >= static_cast<size_t>(NpcPersonality::Count) || i >= static_cast<size_t>(NpcInterest::Count)) return 0;
    return PersonalityInterests[p][i];
}

unsigned NpcSimulation::InterestWeight(const NpcState &npc, NpcInterest interest)
{
    if (!InterestAllowed(npc, interest)) return 0;
    const unsigned affinity = InterestAffinity(npc.personality, interest);
    if (!affinity) return 0; // Profession/cultural bonuses never resurrect an excluded pair.
    unsigned w = interest == NpcInterest::Food ? 6 : interest == NpcInterest::Earnings ? 7 :
                 interest == NpcInterest::Leisure || interest == NpcInterest::Supplies ? 5 :
                 interest == NpcInterest::Shopping ? 4 : 2;
    const auto add = [&](NpcInterest value, unsigned amount) { if (interest == value) w += amount; };
    switch (npc.race)
    {
    case NpcRace::Barbarian:
        add(NpcInterest::Training,12); add(NpcInterest::Fellowship,10); add(NpcInterest::Equipment,8); break;
    case NpcRace::Dwarf:
        add(NpcInterest::Equipment,12); add(NpcInterest::Materials,15);
        add(NpcInterest::Trade,6); add(NpcInterest::Tradition,6); break;
    case NpcRace::Elf:
        add(NpcInterest::Spirits,18); add(NpcInterest::Fellowship,5); break;
    case NpcRace::Beastman:
        add(NpcInterest::SoulBeasts,14); add(NpcInterest::Fellowship,5); break;
    default: break;
    }
    switch (npc.occupation)
    {
    case NpcOccupation::Explorer:
        add(NpcInterest::Exploration,20); add(NpcInterest::Supplies,15); add(NpcInterest::Equipment,15);
        add(NpcInterest::Earnings,12); add(NpcInterest::Fellowship,10); add(NpcInterest::Training,10); break;
    case NpcOccupation::Mage:
        add(NpcInterest::Arcane,90); add(NpcInterest::Materials,12); break;
    case NpcOccupation::Blacksmith:
        add(NpcInterest::Materials,65); add(NpcInterest::Equipment,50); break;
    case NpcOccupation::Alchemist:
        add(NpcInterest::Materials,90); break;
    case NpcOccupation::Appraiser:
        add(NpcInterest::Trade,65); add(NpcInterest::Equipment,15); break;
    case NpcOccupation::Merchant:
        add(NpcInterest::Trade,65); add(NpcInterest::Shopping,25); add(NpcInterest::Earnings,15); break;
    case NpcOccupation::Priest:
        add(NpcInterest::Faith,100); break;
    case NpcOccupation::Paladin:
        add(NpcInterest::Faith,60); break;
    case NpcOccupation::Innkeeper:
        add(NpcInterest::Food,45); add(NpcInterest::Trade,20); break;
    case NpcOccupation::Cook:
        add(NpcInterest::Food,80); add(NpcInterest::Materials,12); break;
    case NpcOccupation::Administrator: case NpcOccupation::GuildClerk:
    case NpcOccupation::Investigator: case NpcOccupation::Judge:
        add(NpcInterest::Earnings,20); break;
    default: break;
    }
    return w * affinity;
}

bool NpcSimulation::CanVisit(const NpcState &npc, NpcWorkplace place)
{
    if (static_cast<size_t>(place) >= static_cast<size_t>(NpcWorkplace::Count)) return false;
    if (place == NpcWorkplace::MageTower) return npc.race == NpcRace::Human && npc.occupation == NpcOccupation::Mage;
    if (place == NpcWorkplace::Temple) return npc.race == NpcRace::Human;
    return true; // Passing a temple/tower on a public street is not a purposeful visit.
}

unsigned NpcSimulation::SocialChance(const NpcState &npc) { return Traits(npc).social; }
float NpcSimulation::SocialCooldown(const NpcState &npc) { return Traits(npc).cooldown; }

namespace
{
unsigned NameGroup(const NpcState &npc)
{
    return npc.race == NpcRace::Beastman ? 4u + (std::min)(3u, static_cast<unsigned>(npc.tribe)) :
           (std::min)(3u, static_cast<unsigned>(npc.race));
}

NpcNameData::Register NameRegister(const NpcState &npc)
{
    using R = NpcNameData::Register;
    if (npc.race != NpcRace::Human) return R::Everyday; // Never erase a tribe's vocabulary with a human job pool.
    switch (npc.occupation)
    {
    case NpcOccupation::Mage: case NpcOccupation::Alchemist: case NpcOccupation::Appraiser: return R::Scholarly;
    case NpcOccupation::Administrator: case NpcOccupation::GuildClerk:
    case NpcOccupation::Investigator: case NpcOccupation::Judge: return R::Civic;
    case NpcOccupation::Priest: case NpcOccupation::Paladin: return R::Temple;
    case NpcOccupation::Merchant: case NpcOccupation::Innkeeper: case NpcOccupation::Cook: return R::Trade;
    case NpcOccupation::Explorer: return R::Martial;
    default: return R::Everyday;
    }
}

unsigned GivenCount(const NpcState &npc) { return NameRegister(npc) == NpcNameData::Register::Everyday ? 32u : 40u; }

const wchar_t *GivenName(const NpcState &npc, unsigned index)
{
    if (index < 32)
        return npc.female ? NpcNameData::Female[NameGroup(npc)][index] : NpcNameData::Male[NameGroup(npc)][index];
    const unsigned row = static_cast<unsigned>(NameRegister(npc)) - 1;
    return npc.female ? NpcNameData::ProfessionalFemale[row][index - 32] :
                        NpcNameData::ProfessionalMale[row][index - 32];
}

const wchar_t *ParentOrFamily(const NpcState &npc, unsigned index)
{
    // Male: father's personal name. Female: mother's personal name. Neither is a hereditary clan surname.
    if (npc.race == NpcRace::Barbarian)
        return npc.female ? NpcNameData::Female[1][index] : NpcNameData::Male[1][index];
    return NpcNameData::Family[NameGroup(npc)][index];
}

std::uint32_t NameSeed(const NpcState &npc)
{
    auto x = static_cast<std::uint32_t>(npc.identity) ^ static_cast<std::uint32_t>(npc.identity >> 32) ^
             (NameGroup(npc) + 1) * 0x9e3779b9u ^ (npc.female ? 0x85ebca6bu : 0u) ^
             static_cast<unsigned>(NameRegister(npc)) * 0xc2b2ae35u;
    x ^= x >> 16; x *= 0x7feb352du;
    x ^= x >> 15; x *= 0x846ca68bu;
    return x ^ (x >> 16); // Independent mixing replaces the correlated parcel*97 + slot*29 pattern.
}

std::wstring CreatedName(const NpcState &npc, unsigned probe)
{
    const unsigned given = GivenCount(npc), capacity = given * 32;
    const auto seed = NameSeed(npc);
    unsigned stride = (seed >> 16) | 1u;
    const auto gcd = [](unsigned a, unsigned b) {
        while (b) { const auto remainder = a % b; a = b; b = remainder; }
        return a;
    };
    while (gcd(stride, capacity) != 1) stride += 2;
    const unsigned rank = static_cast<unsigned>((seed + static_cast<std::uint64_t>(stride) * (probe % capacity)) % capacity);
    const unsigned first = rank % given, parent = rank / given;
    auto name = std::wstring(GivenName(npc, first));
    if (probe >= capacity) // Only after *all* plain combinations are unavailable: compound personal names.
        name += L"-" + std::wstring(GivenName(npc, (first + probe / capacity) % given));
    // Avoid self-parent names for barbarians without filtering or changing their gender-specific parent pool.
    const unsigned family = npc.race == NpcRace::Barbarian && first == parent ? (parent + 1) % 32 : parent;
    return name + L" " + ParentOrFamily(npc, family);
}

bool ReservedName(const std::wstring &name)
{
    for (const auto &entry : NpcNameData::References)
        if (name == entry.name) return true;
    for (const auto entry : NpcNameData::UserAssignedHumanNames)
        if (name == entry) return true;
    return false;
}
}

void NpcNameRegistry::Assign(NpcState &npc)
{
    const auto previous = m_assigned.find(npc.identity);
    if (previous != m_assigned.end())
    {
        npc.name = previous->second.name;
        npc.referenceName = previous->second.reference;
        return;
    }
    npc.name.clear();
    npc.referenceName = false;
    // Borrow a complete reference name once, and only for matching race/sex/occupation/tribe.
    // Actual biography, allegiance, rank, story-era and appearance are not instantiated by a name.
    for (const auto &entry : NpcNameData::References)
        if (npc.race == entry.race && npc.female == entry.female && npc.occupation == entry.occupation &&
            (npc.race != NpcRace::Beastman || npc.tribe == entry.tribe) && m_owners.find(entry.name) == m_owners.end())
        {
            npc.name = entry.name;
            npc.referenceName = true;
            break;
        }
    // These names have a user-assigned game race, not verified canonical profiles.
    // Keep the NPC's sex, occupation, appearance, behavior and identity unchanged.
    if (npc.name.empty() && npc.race == NpcRace::Human)
    {
        constexpr unsigned count = static_cast<unsigned>(sizeof(NpcNameData::UserAssignedHumanNames) /
                                                         sizeof(NpcNameData::UserAssignedHumanNames[0]));
        const unsigned start = NameSeed(npc) % count;
        for (unsigned offset = 0; offset < count; ++offset)
        {
            const auto name = NpcNameData::UserAssignedHumanNames[(start + offset) % count];
            if (m_owners.find(name) != m_owners.end()) continue;
            npc.name = name;
            npc.referenceName = true;
            break;
        }
    }
    if (npc.name.empty())
    {
        const unsigned capacity = GivenCount(npc) * 32;
        const unsigned limit = capacity * GivenCount(npc); // >=32768 candidates/profile, bounded creation-only work.
        for (unsigned probe = 0; probe < limit; ++probe)
        {
            auto candidate = CreatedName(npc, probe);
            if (ReservedName(candidate) || m_owners.find(candidate) != m_owners.end()) continue;
            npc.name = std::move(candidate);
            break;
        }
    }
    if (npc.name.empty())
    {
        // Beyond even compound vocabulary (far above the supported city population): a readable
        // identity-encoded personal-name extension, never rename an existing resident or print a serial number.
        constexpr const wchar_t *syllables[] = {L"라", L"네", L"시", L"오", L"무", L"제", L"하", L"비",
                                                L"르", L"카", L"도", L"엘", L"나", L"테", L"구", L"아"};
        auto key = npc.identity;
        npc.name = GivenName(npc, NameSeed(npc) % GivenCount(npc));
        npc.name += L"-";
        do { npc.name += syllables[key & 15]; key >>= 4; } while (key);
        npc.name += L" " + std::wstring(ParentOrFamily(npc, NameSeed(npc) % 32));
        while (m_owners.find(npc.name) != m_owners.end()) npc.name.insert(npc.name.find(L' '), L"르");
    }
    m_owners.emplace(npc.name, npc.identity);
    m_assigned.emplace(npc.identity, Entry{npc.name, npc.referenceName});
}

void NpcSimulation::AssignIdentity(NpcState &npc, unsigned district, unsigned parcel, unsigned slot,
                                  NpcNameRegistry *names)
{
    npc.identity = (static_cast<std::uint64_t>(district) << 40) |
                   (static_cast<std::uint64_t>(parcel) << 20) | (slot + 1u);
    if (names) names->Assign(npc);
    else
    {
        // Standalone callers retain deterministic names; world creation always supplies its shared registry.
        npc.name = CreatedName(npc, 0);
        npc.referenceName = false;
    }
}

unsigned NpcSimulation::VisitWeight(const NpcState &npc, NpcWorkplace place)
{
    if (!CanVisit(npc, place)) return 0;
    const auto interest = InterestAllowed(npc, npc.interest) && InterestAffinity(npc.personality, npc.interest)
        ? npc.interest : NpcInterest::Count;
    unsigned weight = 1;
    if ((interest == NpcInterest::Shopping && place == NpcWorkplace::Shop) ||
        (interest == NpcInterest::Food && place == NpcWorkplace::Inn) ||
        (interest == NpcInterest::Equipment && place == NpcWorkplace::Workshop) ||
        (interest == NpcInterest::Faith && place == NpcWorkplace::Temple) ||
        (interest == NpcInterest::Leisure && place == NpcWorkplace::PublicSpace) ||
        (interest == NpcInterest::Arcane && place == NpcWorkplace::MageTower))
        weight += 10;
    if (((interest == NpcInterest::Supplies || interest == NpcInterest::Trade || interest == NpcInterest::Earnings) && place == NpcWorkplace::Shop) ||
        ((interest == NpcInterest::Materials || interest == NpcInterest::Training) && place == NpcWorkplace::Workshop) ||
        ((interest == NpcInterest::Fellowship || interest == NpcInterest::Exploration || interest == NpcInterest::Earnings || interest == NpcInterest::Training) && place == NpcWorkplace::Guild) ||
        ((interest == NpcInterest::Tradition || interest == NpcInterest::Spirits || interest == NpcInterest::SoulBeasts) && place == NpcWorkplace::PublicSpace))
        weight += 10;
    if (npc.race == NpcRace::Dwarf && place == NpcWorkplace::Workshop) weight += 6;
    if (npc.race == NpcRace::Elf && place == NpcWorkplace::PublicSpace) weight += 6;
    if (npc.race == NpcRace::Barbarian && place == NpcWorkplace::Guild) weight += 5;
    if (npc.personality == NpcPersonality::Loyal && place == NpcWorkplace::Guild) weight += 4;
    if (npc.personality == NpcPersonality::Frugal && place == NpcWorkplace::Shop) weight += 4;
    if (npc.occupation == NpcOccupation::Explorer &&
        (place == NpcWorkplace::Workshop || place == NpcWorkplace::Shop || place == NpcWorkplace::Guild))
        weight += 6;
    if (npc.occupation == NpcOccupation::Mage && place == NpcWorkplace::MageTower)
        weight += 40;
    return weight;
}

size_t NpcSimulation::ChooseStreetGoal(NpcState &npc, const std::vector<NpcNavNode> &graph,
                                      const std::vector<size_t> &streets, const std::vector<NpcVisitPoint> &visits)
{
    const auto valid = [&](size_t node) {
        if (node >= graph.size() || node == npc.node || node == npc.previousGoal || graph[node].neighbors.empty())
            return false;
        if (npc.node >= graph.size() || graph[node].component != graph[npc.node].component)
            return false;
        if (npc.occupation == NpcOccupation::Mage && npc.places[1] < graph.size())
        {
            const auto a = graph[npc.places[1]].position, b = graph[node].position;
            if (std::hypot(a.x - b.x, a.z - b.z) > 20)
                return false;
        }
        return true;
    };
    const unsigned baseChance = Traits(npc).visit;
    const unsigned visitChance = npc.interest == NpcInterest::Leisure && InterestWeight(npc, npc.interest)
        ? baseChance / 2 : baseChance;
    size_t selected = graph.size();
    npc.visiting = NpcWorkplace::PublicSpace;
    if (!visits.empty() && Random(npc) % 100 < visitChance)
    {
        unsigned total = 0;
        for (const auto &visit : visits)
        {
            if (!valid(visit.node))
                continue;
            const unsigned weight = VisitWeight(npc, visit.place);
            if (!weight) continue; // Hard exclusions must not reach modulo zero or fall back to a forbidden visit.
            total += weight;
            if (Random(npc) % total < weight)
            {
                selected = visit.node;
                npc.visiting = visit.place;
                npc.visitFacing = visit.entrance;
            }
        }
    }
    if (selected == graph.size() && !streets.empty())
    {
        // Bounded random sampling, not a scan/path search for every point in the city.
        for (int attempt = 0; attempt < 16; ++attempt)
        {
            const size_t node = streets[Random(npc) % streets.size()];
            if (!valid(node))
                continue;
            const float distance = std::hypot(graph[node].position.x - npc.position.x,
                                               graph[node].position.z - npc.position.z);
            if (distance > 2)
            {
                selected = node;
                break;
            }
        }
    }
    return selected;
}

float NpcSimulation::VisitDuration(const NpcState &npc)
{
    if (npc.visiting == NpcWorkplace::PublicSpace)
        return .3f + static_cast<float>(npc.random % 10) * .1f;
    return Traits(npc).browse + (npc.random % 20) * .1f;
}

ActorVector NpcSimulation::RoutePoint(const NpcState &npc, const std::vector<NpcNavNode> &graph, size_t cursor)
{
    const size_t node = npc.route[cursor];
    auto p = graph[node].position;
    if (npc.laneOffset <= 0 || npc.route.size() < 2)
        return p;
    const auto a = graph[npc.route[cursor ? cursor - 1 : 0]].position;
    const auto b = graph[npc.route[cursor ? cursor : 1]].position;
    const float dx = b.x - a.x, dz = b.z - a.z, length = std::hypot(dx, dz);
    if (length > .0001f)
    {
        p.x += dz / length * (npc.laneOffset + npc.avoidance);
        p.z -= dx / length * (npc.laneOffset + npc.avoidance);
    }
    return p;
}

const wchar_t *NpcPersonalityName(NpcPersonality personality)
{
    constexpr const wchar_t *names[] = {L"사교적", L"과묵함", L"호기심 많음", L"실용적", L"호방함", L"신중함",
        L"경계심 강함", L"의리 중시", L"야심 있음", L"검소함", L"꼼꼼함", L"자존심 강함"};
    static_assert(sizeof(names) / sizeof(names[0]) == static_cast<size_t>(NpcPersonality::Count), "Personality names");
    const size_t i = static_cast<size_t>(personality);
    return i < static_cast<size_t>(NpcPersonality::Count) ? names[i] : L"미설정";
}

ActorVector NpcSimulation::RouteDirection(const NpcState &npc, const std::vector<NpcNavNode> &graph)
{
    if (npc.activity != NpcActivity::Travelling || npc.route.size() < 2 || npc.routeCursor >= npc.route.size())
        return {};
    const size_t cursor = npc.routeCursor ? npc.routeCursor : 1;
    if (npc.route[cursor - 1] >= graph.size() || npc.route[cursor] >= graph.size())
        return {};
    const auto a = graph[npc.route[cursor - 1]].position, b = graph[npc.route[cursor]].position;
    const float length = std::hypot(b.x - a.x, b.z - a.z);
    return length > .0001f ? ActorVector{(b.x - a.x) / length, 0, (b.z - a.z) / length} : ActorVector{};
}

float NpcSimulation::PersonalRadius(int appearance)
{
    // Torso/arms, not the deliberately small gameplay collision circle. Tails are excluded.
    return appearance == 1 ? .62f : appearance == 2 ? .50f : appearance == 3 ? .39f :
           appearance == 5 ? .56f : .48f;
}

float NpcSimulation::CrowdOffset(ActorId self, ActorVector forward, float speed, float radius,
                                float currentOffset, float previousTarget,
                                const NpcAvoidanceNeighbor *neighbors, size_t count)
{
    const float length = std::hypot(forward.x, forward.z);
    if (length < .0001f)
        return 0;
    forward.x /= length;
    forward.z /= length;
    const ActorVector right = {forward.z, 0, -forward.x};
    struct Interval { float lo, hi; };
    std::array<Interval, NpcCrowd::AvoidanceNeighbors> occupied{};
    size_t used = 0;
    float preferred = 1, sidePenalty = .08f, nearest = 1.e30f;
    for (size_t i = 0; i < (std::min)(count, occupied.size()); ++i)
    {
        const auto &other = neighbors[i];
        if (!other.actor || other.actor == self)
            continue;
        const float along = forward.x * other.relative.x + forward.z * other.relative.z;
        const float relativeSpeed = forward.x * other.velocity.x + forward.z * other.velocity.z - speed;
        const float time = std::abs(relativeSpeed) > .01f
            ? (std::clamp)(-along / relativeSpeed, 0.f, 1.f) : 0;
        const float closest = along + relativeSpeed * time;
        const float clearance = radius + other.radius + .12f;
        if (std::abs(closest) >= clearance)
            continue;
        const float side = right.x * other.relative.x + right.z * other.relative.z;
        const float predicted = side + (right.x * other.velocity.x + right.z * other.velocity.z) * time;
        const float width = std::sqrt((std::max)(0.f, clearance * clearance - closest * closest)) + .08f;
        const float lo = currentOffset + (std::min)(side, predicted) - width;
        const float hi = currentOffset + (std::max)(side, predicted) + width;
        if (lo > NpcCrowd::AvoidanceLimit || hi < -NpcCrowd::AvoidanceLimit)
            continue;
        occupied[used++] = {lo, hi};
        const float distance2 = other.relative.x * other.relative.x + other.relative.z * other.relative.z;
        if (distance2 < nearest)
        {
            nearest = distance2;
            // Coincident parallel walkers choose opposite sides, not the same right-hand sidestep.
            // Oncoming walkers both keep right; already separated walkers keep their existing side.
            const bool oncoming = forward.x * other.velocity.x + forward.z * other.velocity.z < -.1f;
            preferred = std::abs(side) > .04f ? (side > 0 ? -1.f : 1.f) :
                        oncoming ? 1.f : self < other.actor ? -1.f : 1.f;
            sidePenalty = std::abs(side) <= .04f && !oncoming ? .8f : .08f;
        }
    }
    if (!used)
        return 0;
    float best = currentOffset, bestCost = 1.e30f;
    const auto consider = [&](float candidate) {
        candidate = (std::clamp)(candidate, -NpcCrowd::AvoidanceLimit, NpcCrowd::AvoidanceLimit);
        float cost = std::abs(candidate) + .3f * std::abs(candidate - previousTarget) +
                     (candidate * preferred < -.001f ? sidePenalty : 0);
        for (size_t i = 0; i < used; ++i)
            if (candidate > occupied[i].lo && candidate < occupied[i].hi)
                cost += 100 + 100 * (std::min)(candidate - occupied[i].lo, occupied[i].hi - candidate);
        if (cost < bestCost)
        {
            best = candidate;
            bestCost = cost;
        }
    };
    consider(0);
    consider(previousTarget);
    consider(-NpcCrowd::AvoidanceLimit);
    consider(NpcCrowd::AvoidanceLimit);
    for (size_t i = 0; i < used; ++i)
    {
        consider(occupied[i].lo - .01f);
        consider(occupied[i].hi + .01f);
    }
    return best; // No stop, speed reduction, route search, or destination mutation.
}

bool NpcSimulation::CanChat(const NpcState &npc)
{
    return npc.autonomous && !NpcOccupationIsStationary(npc.occupation) && !npc.socialPartner &&
           npc.socialAfter <= 0 && !npc.waiting &&
           (npc.activity == NpcActivity::Rest || npc.activity == NpcActivity::Browsing ||
            npc.activity == NpcActivity::Travelling);
}

bool NpcSimulation::BeginChat(NpcState &a, NpcState &b)
{
    if (!a.actor || !b.actor || a.actor == b.actor || !CanChat(a) || !CanChat(b))
        return false;
    const float dx = b.position.x - a.position.x, dz = b.position.z - a.position.z;
    if (std::hypot(dx, dz) < .5f || std::hypot(dx, dz) > 2.2f)
        return false;
    a.socialPartner = b.actor;
    b.socialPartner = a.actor;
    a.socialSpeech.clear();
    b.socialSpeech.clear();
    a.passingChat = b.passingChat = a.activity == NpcActivity::Travelling || b.activity == NpcActivity::Travelling;
    const bool leadA = Random(a) % 2 == 0;
    const unsigned topic = ConversationTopic(leadA ? a : b);
    a.socialTopic = topic + (leadA ? 0 : 1);
    b.socialTopic = topic + (leadA ? 1 : 0); // A non-mage listener never speaks the mage's research line.
    a.holdFor = b.holdFor = a.passingChat ? 1.5f : 2.f + (Random(a) % 15) * .1f;
    a.socialAfter = SocialCooldown(a) + Random(a) % 15;
    b.socialAfter = SocialCooldown(b) + Random(b) % 15;
    if (!a.passingChat)
    {
        a.activity = b.activity = NpcActivity::Chatting;
        a.yaw = -std::atan2(dx, dz);
        b.yaw = -std::atan2(-dx, -dz);
        a.route.clear();
        b.route.clear();
    } // Passing greetings preserve movement, routes and destination.
    return true;
}

void NpcSimulation::EndChat(NpcState &npc)
{
    npc.socialSpeech.clear();
    npc.socialPartner = 0;
    npc.holdFor = 0;
    if (!npc.passingChat)
    {
        npc.activity = npc.visiting == NpcWorkplace::PublicSpace ? NpcActivity::Rest : NpcActivity::Browsing;
        npc.decisionAfter = .15f;
    }
    npc.passingChat = false;
}

const wchar_t *NpcInterestName(NpcInterest interest)
{
    constexpr const wchar_t *names[] = {L"생활용품", L"식사", L"무구 손질", L"신전 신앙", L"휴식·산책", L"술식 연구",
        L"원정 보급", L"수입·세금", L"동료·원정대", L"전투 수련", L"동족·전통", L"제작·재료",
        L"거래·시세", L"미궁 정보", L"정령·세계수", L"영혼수 전승"};
    static_assert(sizeof(names) / sizeof(names[0]) == static_cast<size_t>(NpcInterest::Count), "Interest names");
    const size_t i = static_cast<size_t>(interest);
    return i < static_cast<size_t>(NpcInterest::Count) ? names[i] : L"미설정";
}

const wchar_t *NpcVisitName(NpcWorkplace workplace)
{
    switch (workplace)
    {
    case NpcWorkplace::Shop: return L"가게 둘러보기";
    case NpcWorkplace::Workshop: return L"장비 구경";
    case NpcWorkplace::Inn: return L"여관·식사 방문";
    case NpcWorkplace::Guild: return L"길드 방문";
    case NpcWorkplace::Temple: return L"신전 방문";
    case NpcWorkplace::MageTower: return L"마탑 방문";
    default: return L"거리 산책";
    }
}

const wchar_t *NpcSocialLine(const NpcState &npc)
{
    if (!npc.socialSpeech.empty())
        return npc.socialSpeech.c_str();
    if (npc.socialTopic == 16)
    {
        if (npc.race == NpcRace::Barbarian)
            return npc.female ? L"조상들이 지킨 건 나도 지킬 거야." : L"우리 조상들이 지킨 거다! 나도 끝까지 지킬 거야.";
        if (npc.race == NpcRace::Dwarf)
            return npc.female ? L"제 망치를 걸고 한 약속이에요. 꼭 지켜야죠." : L"내 망치를 걸고 한 약속이네. 지켜야 하지 않겠나.";
    }
    // Conversational flavor, not reports of unobserved stock arrivals, weather or world incidents.
    // Interest in spirits/soul beasts does not assert that the speaker has a contract.
    struct Lines { const wchar_t *common, *polite, *barbarian; };
    constexpr Lines lines[] = {
        {L"어디 가는 길인가?", L"어디 가는 길이에요?", L"어디 가냐?"},
        {L"저기 큰길 쪽이네. 자넨 어느 쪽인가?", L"저기 큰길 쪽이요. 그쪽은요?", L"저기 큰길 쪽이다. 넌?"},
        {L"다음 탐사 준비는 끝났나?", L"다음 탐사 준비는 다 하셨어요?", L"다음엔 언제 미궁에 들어가냐? 준비는 됐어?"},
        {L"장비는 다 봤네. 보급품만 더 사면 되겠네.", L"장비는 다 봤어요. 보급품만 더 사면 돼요.", L"장비는 다 봤어. 먹을 것만 더 챙기면 된다!"},
        {L"끼니는 챙겼나?", L"끼니는 챙기셨어요?", L"밥 먹었냐?"},
        {L"아직이네. 뭘 좀 먹고 와야겠군.", L"아직이요. 뭐라도 좀 먹고 와야겠어요.", L"아직! 뭘 좀 먹으러 가자."},
        {L"이번 달 세금까지 내려니 지갑이 빠듯하네.", L"이번 달 세금까지 내려니 지갑이 빠듯해요.", L"세금 내고 나면 손에 남는 게 별로 없다!"},
        {L"낼 돈은 따로 챙겨 두게. 섞이면 금세 써 버리네.", L"낼 돈은 따로 빼 두세요. 같이 두면 저도 모르게 쓰더라고요.", L"세금 낼 돈부터 빼 놔."},
        {L"미궁에 들기 전에 무기부터 손봐 두게.", L"미궁에 가기 전에 무기부터 손봐 두세요.", L"무기는 멀쩡할 때 손봐! 싸우다 부러지면 끝이다."},
        {L"그래야겠군. 안에서 고장 나면 손쓸 도리가 없지 않나.", L"그래야겠네요. 안에서 고장 나면 손쓸 도리가 없잖아요.", L"맞아. 싸우다 부러진 걸로 뭘 하겠냐!"},
        {L"식량은 넉넉히 챙기는 편이네. 돌아오는 데 시간이 걸릴 수 있거든.", L"식량은 좀 넉넉히 챙겨요. 돌아오는 데 시간이 걸릴 수도 있잖아요.", L"먹을 건 넉넉히 챙겨! 배고프면 힘을 못 쓴다."},
        {L"나도 그리하겠네. 며칠치 더 사 둬야겠군.", L"저도 그렇게 해야겠어요. 며칠치 더 사 둘게요.", L"그래, 한 번 사더라도 쓸 만한 걸로 사."},
        {L"등을 맡길 사람 하나 구하기가 어렵군.", L"등을 맡길 만한 사람 하나 만나기가 어렵네요.", L"같이 싸울 놈은 많아도 등을 맡길 놈은 드물다."},
        {L"같이 나서는 것보다 같이 돌아오는 게 더 어렵지 않나.", L"같이 나서는 것보다 같이 돌아오는 게 더 어렵잖아요.", L"끝까지 서로 챙겨야 동료지!"},
        {L"틈날 때 몸을 단련해 두게. 미궁에선 바로 티가 나네.", L"틈날 때 몸을 단련해 두세요. 미궁에선 바로 티가 나요.", L"평소에 몸을 써 둬라! 싸움터에선 쉴 틈 없다."},
        {L"좋은 말이네. 다치지 않을 만큼은 해 둬야겠군.", L"그렇겠네요. 다치지 않을 만큼은 해 둬야겠어요.", L"그래도 다칠 때까지 하진 마. 싸울 힘은 남겨 둬."},
        {L"동족이 지켜 온 풍습이 있네. 나도 잊지 않으려 하네.", L"동족이 지켜 온 풍습이 있어요. 저도 오래 기억하고 싶어요.", L"우리 조상들이 지킨 건 나도 지킨다!"},
        {L"어떤 풍습인가? 내게도 들려주게.", L"어떤 풍습이에요? 저한테도 들려주세요.", L"그래, 네 동족 이야기도 좀 들려줘!"},
        {L"신전에 들러 기도하고 갈 참이네.", L"신전에 들러 기도하고 가려고요.", L"신전에 가서 기도하고 올 거다."},
        {L"그렇군. 조심히 다녀오게.", L"그렇군요. 조심히 다녀오세요.", L"그래, 조심히 다녀와라."},
        {L"술식이 자꾸 어긋나는군. 자료를 다시 살펴봐야겠네.", L"술식이 자꾸 어긋나네요. 자료를 다시 살펴봐야겠어요.", L"술식에 쓸 자료부터 다시 볼 거다."},
        {L"이번엔 잘 풀렸으면 좋겠군.", L"이번엔 잘 풀렸으면 좋겠어요.", L"그래, 이번엔 꼭 해내라!"},
        {L"재료부터 제대로 골라야 하네. 값만 보고 살 순 없네.", L"재료부터 잘 골라야 해요. 값만 보고 살 수는 없잖아요.", L"재료부터 제대로 골라!"},
        {L"그렇군. 살 때 한 번 더 살펴보겠네.", L"그렇겠네요. 살 때 한 번 더 살펴볼게요.", L"맞아. 싸다고 아무거나 집어 오면 손해다."},
        {L"정령 이야기는 들을 때마다 흥미롭네.", L"정령 이야기는 들을 때마다 재미있어요.", L"정령 이야기를 더 들려줘!"},
        {L"그 이야기는 어디서 들었나? 나도 들어 보고 싶군.", L"그 이야기는 어디서 들으셨어요? 저도 들어 보고 싶어요.", L"오래 전해 온 이야기라니 더 듣고 싶다."},
        {L"영혼수 이야기를 조금 더 해 주겠나?", L"영혼수 이야기를 조금 더 해 주실래요?", L"영혼수 이야기도 더 해 봐!"},
        {L"그래, 그만큼 각별한 인연이란 말일세.", L"네, 그만큼 각별한 인연이에요.", L"그만큼 각별한 사이란 말이다!"},
        {L"같은 물건이라도 두어 곳 더 보고 사게.", L"같은 물건이라도 두어 곳 더 보고 사세요.", L"같은 물건이라고 덥석 사지 마. 값부터 비교해!"},
        {L"그래야겠군. 급할 것도 없으니 더 둘러보겠네.", L"그러게요. 급할 것도 없으니 더 둘러볼게요.", L"맞아, 급하게 살 것 없다."},
        {L"돌아온 사람에게 미궁 안이 어땠는지 물어볼 참이네.", L"돌아온 분한테 미궁 안이 어땠는지 물어보려고요.", L"미궁에서 돌아온 놈한테 직접 물어봐야겠다!"},
        {L"직접 본 건지도 확인해 보게.", L"직접 본 건지도 물어보세요.", L"직접 본 건지부터 물어봐. 헛소문이면 곤란해."}};
    static_assert(sizeof(lines) / sizeof(lines[0]) == 32, "Every topic needs two speaker lines");
    const auto &line = lines[npc.socialTopic < 32 ? npc.socialTopic : 0];
    if (npc.race == NpcRace::Barbarian) return line.barbarian;
    return NpcUsesPoliteSpeech(npc) ? line.polite : line.common;
}

const char *NpcConversationKind(const NpcState &npc)
{
    if (npc.passingChat) return "greeting";
    constexpr const char *kinds[] = {"small_talk", "expedition_talk", "food_talk", "money_talk",
        "equipment_talk", "supplies_talk", "companions_talk", "training_talk", "tradition_talk", "faith_talk",
        "arcane_talk", "materials_talk", "spirits_talk", "soulbeast_talk", "trade_talk", "exploration_talk"};
    static_assert(sizeof(kinds) / sizeof(kinds[0]) == 16, "Conversation topic labels");
    return kinds[npc.socialTopic < 32 ? npc.socialTopic / 2 : 0];
}

void NpcSimulation::Settle(NpcState &npc, const std::vector<NpcNavNode> &graph, int destination)
{
    if (NpcOccupationIsStationary(npc.occupation))
        destination = 1;
    if (destination < 0 || destination > 2 || npc.places[destination] >= graph.size())
        return;

    npc.node = npc.places[destination];
    npc.position = graph[npc.node].position;
    npc.destination = destination;
    npc.route.clear();
    npc.routeCursor = 0;
    npc.blockedFor = npc.repathAfter = npc.holdFor = 0;
    npc.avoidance = npc.avoidanceTarget = npc.avoidanceRecovery = 0;
    npc.waiting = npc.yielding = npc.moving = false;
    npc.activity = destination == 0 ? NpcActivity::Home : destination == 1 ? NpcActivity::Work : NpcActivity::Rest;
}
