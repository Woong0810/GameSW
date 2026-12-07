#pragma once
#include "ShopKind.h"
#include "Actor.h"
#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <unordered_map>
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
    Unreachable,
    Browsing,
    Chatting
};

struct NpcSchedule
{
    int leaveHome = 7 * 60, leaveWork = 18 * 60, returnHome = 21 * 60;

    int Destination(double minutes) const;
};

enum class NpcSocialClass { Commoner, Noble };
enum class NpcCombatRole { None, Guardian, Melee, Ranged, Scout, Skirmisher, Caster, Support };
enum class NpcFieldDuty { None, Scout, Guide };
enum class NpcCombatTalent { None, SpiritArrow, IceAndCorrosion, DivineHealing, DivineWard, GoblinVenom, CallGhoul };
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
    AbilityUser,
    Summoner,
    Count
};

enum class NpcRaceAccess { All, HumanOnly, DwarfOnly, HumanOrBeastman };
enum class NpcMobility { Stationary, DailyRoutine };
enum class NpcPersonality
{
    Sociable, Reserved, Curious, Practical, Bold, Cautious, Suspicious, Loyal,
    Ambitious, Frugal, Meticulous, Proud, Count
};
enum class NpcInterest
{
    Shopping, Food, Equipment, Faith, Leisure, Arcane, Supplies, Earnings,
    Fellowship, Training, Tradition, Materials, Trade, Exploration, Spirits, SoulBeasts, Count
};

namespace NpcCrowd
{
inline constexpr size_t BlockCapacity = 48, PlazaCapacity = 32;
inline constexpr int PathBudget = 4, DecisionBudget = 8, SocialBudget = 4, SocialPairLimit = 6;
inline constexpr size_t PathExpansionLimit = 512;
inline constexpr size_t NavigationNodeLimit = 2048;
inline constexpr size_t AvoidanceNeighbors = 8;
inline constexpr int AvoidanceBudget = 64;
inline constexpr float AvoidanceLimit = 1.1f, SidestepSpeed = 1.8f;
}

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
NpcPopulationBudget PlanNpcPopulation(size_t capacity, bool hasFacilities, bool hasMageTower, size_t facilityCount = 4);
NpcOccupation AmbientNpcOccupation(size_t ordinal, const NpcPopulationBudget &budget);
const wchar_t *NpcSocialClassName(NpcSocialClass socialClass);
const wchar_t *NpcCombatRoleName(NpcCombatRole role);
const wchar_t *NpcFieldDutyName(NpcFieldDuty duty);
const wchar_t *NpcCombatTalentName(NpcCombatTalent talent);

struct NpcNavNode
{
    ActorVector position;
    std::vector<size_t> neighbors;
    size_t component = 0;
};

struct NpcWalkArea
{
    ActorVector origin, u, v; // Orthogonal full-edge vectors of an authored paving rectangle.
    bool Contains(ActorVector point, float radius) const;
    float OutsideDistance(ActorVector point) const;
    std::vector<ActorVector> Samples(float spacing, float radius) const;
};

struct NpcVisitPoint
{
    size_t node;
    NpcWorkplace place;
    ActorId building = 0;
    ActorVector entrance{};
};

struct NpcAvoidanceNeighbor
{
    ActorId actor = 0;
    ActorVector relative, velocity; // Same local coordinate system as the route; velocity is not relative.
    float radius = .48f;
};

struct NpcRumorKnowledge
{
    std::uint32_t rumor = 0;
    std::uint64_t source = 0;
    double learned = 0;
    unsigned hops = 0;
};

struct NpcState
{
    std::uint64_t identity = 0; // Stable district/parcel/slot key, independent of actor creation order.
    std::wstring name, socialSpeech;
    bool referenceName = false; // Borrowed original name only; not a canonical character/biography implementation.
    std::array<NpcRumorKnowledge, 4> rumors{};
    double playerNewsAfter = 0;
    ActorId actor = 0, workplaceActor = 0; // Fixed services own a post beside this actual building's doorway.
    ShopKind shop = ShopKind::None;
    size_t block = 0, node = 0, routeCursor = 0;

    NpcRole role = NpcRole::Explorer;
    NpcOccupation occupation = NpcOccupation::Explorer;
    NpcSocialClass socialClass = NpcSocialClass::Commoner;
    bool citizen = true; // Citizenship is independent of both occupation and nobility.
    NpcCombatRole combatRole = NpcCombatRole::None;
    NpcFieldDuty fieldDuty = NpcFieldDuty::None;
    NpcCombatTalent combatTalent = NpcCombatTalent::None;
    int explorerRank = 9;
    NpcTraining training = NpcTraining::Ordinary;
    NpcRace race = NpcRace::Human;
    BeastTribe tribe = BeastTribe::RedCat; // Used only for Beastman.
    int appearance = 0;
    bool female = false;
    int outfit = 0; // Vest/shirt, tunic, apron, short coat; independent of tribe.
    NpcSchedule schedule;
    // Autonomous street life is independent of the legacy commute schedule.
    bool autonomous = false;
    NpcPersonality personality = NpcPersonality::Reserved;
    NpcInterest interest = NpcInterest::Leisure;
    std::uint32_t random = 1;
    size_t goalNode = 0, previousGoal = static_cast<size_t>(-1);
    NpcWorkplace visiting = NpcWorkplace::PublicSpace;
    ActorVector visitFacing{};
    ActorId socialPartner = 0;
    unsigned socialTopic = 0;
    unsigned greetings = 0; // Incremented when a player opens an NPC greeting.
    float decisionAfter = 0, socialAfter = 0, coarseTime = 0, laneOffset = 0;
    float avoidance = 0, avoidanceTarget = 0, avoidanceAfter = 0;
    float avoidanceRecovery = 0; // Briefly prefer the existing route's center after a static obstruction.
    float avoidanceSlide = 0; // Remember a safe side while passing a static prop/player, never a new route.
    float avoidancePassOffset = 0, avoidanceProbeAfter = 0;
    std::array<ActorId, NpcCrowd::AvoidanceNeighbors> avoidanceNeighbors{};
    size_t avoidanceCount = 0;
    bool passingChat = false;
    std::array<size_t, 3> places{}; // Legacy home/work/rest; autonomous NPCs use spawn + mage anchor only.
    std::vector<size_t> route;

    ActorVector position;
    float yaw = 0, speed = 1.4f;

    float blockedFor = 0, repathAfter = 0, holdFor = 0, actionTime = 0, stride = 0;
    bool waiting = false, yielding = false, moving = false;

    int destination = -1;
    NpcActivity activity = NpcActivity::Home;
};

void AssignExplorerCombat(NpcState &npc, std::uint32_t seed);

inline bool NpcUsesPoliteSpeech(const NpcState &npc)
{
    return npc.race != NpcRace::Barbarian && (npc.female || npc.race == NpcRace::Human);
}

// Owned by the world, retained across actor/chunk resets for stable names during one run.
// Used only at creation, never in the movement/social update loop.
class NpcNameRegistry
{
public:
    void Assign(NpcState &npc);
    size_t Size() const { return m_assigned.size(); }

private:
    struct Entry { std::wstring name; bool reference = false; };
    std::unordered_map<std::uint64_t, Entry> m_assigned;
    std::unordered_map<std::wstring, std::uint64_t> m_owners;
};

// Pure legacy schedule, bounded path and autonomous behavior rules; no renderer/actor mutation.
class NpcSimulation
{
public:
    using EdgeClear = std::function<bool(ActorVector, ActorVector)>;
    static int Destination(const NpcState &npc, double minutes);
    static bool Plan(NpcState &npc, const std::vector<NpcNavNode> &graph, int destination, const EdgeClear &clear = {});
    static bool PlanNode(NpcState &npc, const std::vector<NpcNavNode> &graph, size_t target,
                         const EdgeClear &clear = {});
    static void Advance(NpcState &npc, const std::vector<NpcNavNode> &graph, float seconds,
                        const EdgeClear &clear = {});
    static void AdvanceStreet(NpcState &npc, const std::vector<NpcNavNode> &graph, float seconds,
                              const EdgeClear &clear);
    static void Settle(NpcState &npc, const std::vector<NpcNavNode> &graph, int destination);
    static void ConfigureStreetLife(NpcState &npc, std::uint32_t seed);
    static unsigned PersonalityWeight(const NpcState &npc, NpcPersonality personality);
    static bool InterestAllowed(const NpcState &npc, NpcInterest interest);
    static unsigned InterestAffinity(NpcPersonality personality, NpcInterest interest);
    static unsigned InterestWeight(const NpcState &npc, NpcInterest interest);
    static bool CanVisit(const NpcState &npc, NpcWorkplace place);
    static unsigned SocialChance(const NpcState &npc);
    static float SocialCooldown(const NpcState &npc);
    static void AssignIdentity(NpcState &npc, unsigned district, unsigned parcel, unsigned slot,
                               NpcNameRegistry *names = nullptr);
    static std::uint32_t Random(NpcState &npc);
    static unsigned VisitWeight(const NpcState &npc, NpcWorkplace place);
    static size_t ChooseStreetGoal(NpcState &npc, const std::vector<NpcNavNode> &graph,
                                   const std::vector<size_t> &streets, const std::vector<NpcVisitPoint> &visits);
    static float VisitDuration(const NpcState &npc);
    static ActorVector RoutePoint(const NpcState &npc, const std::vector<NpcNavNode> &graph, size_t cursor);
    static ActorVector RouteDirection(const NpcState &npc, const std::vector<NpcNavNode> &graph);
    static float PersonalRadius(int appearance);
    static float CrowdOffset(ActorId self, ActorVector forward, float speed, float radius,
                             float currentOffset, float previousTarget,
                             const NpcAvoidanceNeighbor *neighbors, size_t count);
    static bool CanChat(const NpcState &npc);
    static bool BeginChat(NpcState &a, NpcState &b);
    static void EndChat(NpcState &npc);
};

const wchar_t *NpcPersonalityName(NpcPersonality personality);
const wchar_t *NpcInterestName(NpcInterest interest);
const wchar_t *NpcVisitName(NpcWorkplace workplace);
const wchar_t *NpcSocialLine(const NpcState &npc);
const char *NpcConversationKind(const NpcState &npc);
