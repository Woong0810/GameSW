#pragma once
#include "Actor.h"
#include <array>
#include <cstddef>
#include <functional>
#include <vector>

enum class NpcRole
{
    Worker, // Shared work pose/mesh group; not an occupation or social status.
    Merchant,
    Explorer,
    Guard,
    FacilityStaff
};

// Appearance is independent of occupation. Heights are user-approved game art values,
// including hair/ears, rather than claims about canonical species averages.
enum class NpcRace { Human, Barbarian, Dwarf, Elf, Beastman };
enum class BeastTribe { RedCat, BlackBear, BlueWolf, WhiteRabbit };

inline NpcRole AllowedNpcRole(NpcRace race, NpcRole role)
{
    if (race != NpcRace::Human && (role == NpcRole::Guard || role == NpcRole::FacilityStaff))
        return NpcRole::Explorer;
    return race == NpcRace::Barbarian ? NpcRole::Explorer : role;
}

inline float NpcHeight(int appearance)
{
    constexpr float heights[] = {1.80f, 2.10f, 1.40f, 1.80f, 1.75f, 2.00f, 1.85f, 1.75f};
    return heights[appearance >= 0 && appearance < 8 ? appearance : 0];
}

inline const wchar_t *NpcAncestryName(int appearance)
{
    constexpr const wchar_t *names[] = {L"인간", L"바바리안", L"드워프", L"요정", L"적묘족",
                                       L"흑곰족", L"청랑족", L"백토족"};
    return names[appearance >= 0 && appearance < 8 ? appearance : 0];
}

enum class NpcActivity
{
    Home,
    Work,
    Rest,
    Travelling,
    Unreachable
};

struct NpcSchedule
{
    int leaveHome = 7 * 60, leaveWork = 18 * 60, returnHome = 21 * 60;

    int Destination(double minutes) const;
};

enum class NpcSocialClass { Commoner, Noble };
enum class NpcCombatRole { None, Guardian, Melee, Ranged, Scout };
enum class NpcTraining { Ordinary, Arcane, Divine };
enum class NpcWorkplace { SupplyPoint, Shop, Workshop, Inn, Administration, Guild, Temple, MageTower, PublicSpace, Count };
enum class NpcOccupation
{
    None = -1, // Unspecified occupation; the displayed passerby label is a life role, not a new job.
    Explorer,
    Merchant,
    Blacksmith,
    Alchemist,
    Appraiser,
    Innkeeper,
    Cook,
    Administrator,
    GuildClerk,
    Investigator,
    Judge,
    Priest,
    Mage,
    Paladin,
    Count
};

enum class NpcRaceAccess { All, HumanOnly, DwarfOnly, HumanOrBeastman };
enum class NpcMobility { Stationary, DailyRoutine };

// Daily schedules are game design values; stationary occupations keep schedule fields unused (zero).
struct NpcOccupationInfo
{
    const wchar_t *name;
    NpcRole role;
    NpcWorkplace workplace;
    NpcSchedule schedule;
    const wchar_t *workAction;
    const wchar_t *information;
    NpcRaceAccess races = NpcRaceAccess::HumanOnly; // Explicit game-design eligibility, independent of render role.
    NpcMobility mobility = NpcMobility::Stationary;
};

const NpcOccupationInfo &NpcOccupationDetails(NpcOccupation occupation);
bool NpcOccupationAllowed(NpcRace race, NpcOccupation occupation);
bool NpcOccupationIsStationary(NpcOccupation occupation);

// Facility workers and the reserved mage pair do not enter the 75:25 ambient quota.
struct NpcPopulationBudget
{
    size_t facilities = 0, mages = 0, passersby = 0, explorers = 0;
    size_t Ambient() const { return passersby + explorers; }
};
NpcPopulationBudget PlanNpcPopulation(size_t capacity, bool hasFacilities, bool hasMageTower);
NpcOccupation AmbientNpcOccupation(size_t ordinal, const NpcPopulationBudget &budget);
const wchar_t *NpcSocialClassName(NpcSocialClass socialClass);
const wchar_t *NpcCombatRoleName(NpcCombatRole role);

struct NpcNavNode
{
    ActorVector position;
    std::vector<size_t> neighbors;
};

struct NpcState
{
    ActorId actor = 0, workplaceActor = 0; // Fixed services own a post beside this actual building's doorway.
    size_t block = 0, node = 0, routeCursor = 0;

    NpcRole role = NpcRole::Explorer;
    NpcOccupation occupation = NpcOccupation::Explorer;
    NpcSocialClass socialClass = NpcSocialClass::Commoner;
    bool citizen = true; // Citizenship is independent of both occupation and nobility.
    NpcCombatRole combatRole = NpcCombatRole::None;
    NpcTraining training = NpcTraining::Ordinary;
    NpcRace race = NpcRace::Human;
    BeastTribe tribe = BeastTribe::RedCat; // Used only for Beastman.
    int appearance = 0;
    bool female = false;
    int outfit = 0; // Vest/shirt, tunic, apron, short coat; independent of tribe.
    NpcSchedule schedule;
    std::array<size_t, 3> places{}; // Home, work, rest: outdoor approach points.
    std::vector<size_t> route;

    ActorVector position;
    float yaw = 0, speed = 1.4f;

    float blockedFor = 0, repathAfter = 0, holdFor = 0, actionTime = 0, stride = 0;
    bool waiting = false, yielding = false, moving = false;

    int destination = -1;
    NpcActivity activity = NpcActivity::Home;
};

// Pure schedule/path logic. Rendering, actor ownership and city geometry stay outside.
class NpcSimulation
{
public:
    using EdgeClear = std::function<bool(ActorVector, ActorVector)>;
    static int Destination(const NpcState &npc, double minutes);
    static bool Plan(NpcState &npc, const std::vector<NpcNavNode> &graph, int destination, const EdgeClear &clear = {});
    static bool PlanNode(NpcState &npc, const std::vector<NpcNavNode> &graph, size_t target,
                         const EdgeClear &clear = {});
    static void Advance(NpcState &npc, const std::vector<NpcNavNode> &graph, float seconds);
    static void Settle(NpcState &npc, const std::vector<NpcNavNode> &graph, int destination);
};
