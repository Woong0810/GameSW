#include "stdafx.h"
#include "NpcSimulation.h"
#include <algorithm>
#include <cmath>
#include <limits>
#include <queue>
#include <functional>

namespace
{
// Not in Occupations[]: citizenship and a passerby life role are not professions.
constexpr NpcOccupationInfo Passerby = {
    L"일반 행인", NpcRole::Worker, NpcWorkplace::PublicSpace, {540, 1080, 1260}, L"거리 구경",
    L"시장과 광장을 둘러보는 중입니다. 쉬었다가 집으로 돌아갈 생각이에요.",
    NpcRaceAccess::All, NpcMobility::DailyRoutine};
constexpr NpcOccupationInfo Occupations[] = {
    {L"탐험가", NpcRole::Explorer, NpcWorkplace::SupplyPoint, {360, 1020, 1200}, L"원정 준비",
     L"도시에서는 장비와 보급품을 점검하며 다음 미궁 탐사를 준비합니다.", NpcRaceAccess::All, NpcMobility::DailyRoutine},
    {L"상인", NpcRole::Merchant, NpcWorkplace::Shop, {0, 0, 0}, L"상품 정리",
     L"탐사 전에 필요한 보급품을 미리 챙기세요. 미궁 안에서는 작은 준비도 큰 차이가 납니다.", NpcRaceAccess::HumanOnly},
    {L"대장장이", NpcRole::Worker, NpcWorkplace::Workshop, {0, 0, 0}, L"장비 손질",
     L"무기와 방어구는 돌아올 때마다 상태를 살펴야 합니다. 작은 손상도 그냥 넘기지 마세요.", NpcRaceAccess::DwarfOnly},
    {L"연금술사", NpcRole::Worker, NpcWorkplace::Workshop, {0, 0, 0}, L"재료 점검",
     L"마석은 탐험가의 수입이면서 연금술에 쓰이는 중요한 재료이기도 합니다.", NpcRaceAccess::HumanOnly},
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
     L"신전에서 기도와 예배를 준비하고 있습니다. 치료와 정수 제거 서비스는 아직 이용할 수 없습니다.", NpcRaceAccess::HumanOnly},
    {L"마법사", NpcRole::Worker, NpcWorkplace::MageTower, {480, 1080, 1260}, L"마법 연구 준비",
     L"마탑에서 술식과 연구 자료를 살피고 있습니다. 주문 교육과 판매는 아직 준비되지 않았습니다.", NpcRaceAccess::HumanOnly, NpcMobility::DailyRoutine},
    {L"성기사", NpcRole::Worker, NpcWorkplace::Temple, {0, 0, 0}, L"신전 경계",
     L"이 자리에서 신전을 지키고 있습니다. 통로를 비워 주시면 감사하겠습니다.", NpcRaceAccess::HumanOnly},
};
static_assert(sizeof(Occupations) / sizeof(Occupations[0]) == static_cast<size_t>(NpcOccupation::Count),
              "Every occupation needs a profile");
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

NpcPopulationBudget PlanNpcPopulation(size_t capacity, bool hasFacilities, bool hasMageTower)
{
    NpcPopulationBudget budget;
    budget.mages = hasMageTower ? (std::min)(size_t{2}, capacity) : 0;
    budget.facilities = hasFacilities ? (std::min)(size_t{4}, capacity - budget.mages) : 0;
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
    constexpr const wchar_t *names[] = {L"없음", L"수호자", L"근접 전투", L"원거리 전투", L"탐색꾼"};
    const size_t index = static_cast<size_t>(role);
    return names[index < sizeof(names) / sizeof(names[0]) ? index : 0];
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
    if (npc.node >= graph.size() || target >= graph.size() || (clear && !clear(npc.position, graph[npc.node].position)))
    {
        npc.activity = NpcActivity::Unreachable;
        return false;
    }

    const size_t missing = graph.size();
    std::vector<float> distance(graph.size(), (std::numeric_limits<float>::max)());
    std::vector<size_t> parent(graph.size(), missing);
    using Entry = std::pair<float, size_t>;
    std::priority_queue<Entry, std::vector<Entry>, std::greater<Entry>> open;
    distance[npc.node] = 0;
    open.push({0, npc.node});

    while (!open.empty())
    {
        const auto current = open.top();
        open.pop();

        if (current.first > distance[current.second])
            continue;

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

            const float cost = current.first + std::hypot(a.x - b.x, a.z - b.z);

            if (cost >= distance[next])
                continue;

            distance[next] = cost;
            parent[next] = current.second;
            open.push({cost, next});
        }
    }

    if (target != npc.node && parent[target] == missing)
    {
        npc.activity = NpcActivity::Unreachable;
        return false;
    }

    npc.route.clear();
    npc.routeCursor = 0;

    for (size_t node = target; node != npc.node; node = parent[node])
        npc.route.push_back(node);

    // Return to the current edge's start before taking a newly planned route.
    npc.route.push_back(npc.node);
    std::reverse(npc.route.begin(), npc.route.end());
    npc.activity = NpcActivity::Travelling;
    return true;
}

void NpcSimulation::Advance(NpcState &npc, const std::vector<NpcNavNode> &graph, float seconds)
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

        const auto target = graph[next].position;
        const float dx = target.x - npc.position.x, dz = target.z - npc.position.z, length = std::hypot(dx, dz);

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
        npc.activity = npc.destination == 0   ? NpcActivity::Home
                       : npc.destination == 1 ? NpcActivity::Work
                                              : NpcActivity::Rest;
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
    npc.waiting = npc.yielding = npc.moving = false;
    npc.activity = destination == 0 ? NpcActivity::Home : destination == 1 ? NpcActivity::Work : NpcActivity::Rest;
}
