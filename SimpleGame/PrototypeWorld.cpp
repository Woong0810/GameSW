#include "stdafx.h"
#include "PrototypeWorld.h"
#include "PlayerControl.h"
#include "TownHospitality.h"
#include <algorithm>
#include <cmath>
#include <utility>

namespace
{
constexpr float Pi = 3.14159265359f;
constexpr Color Stone = {.47f, .49f, .48f, 1}, Trim = {.61f, .60f, .54f, 1};
constexpr Color Roof = {.13f, .19f, .25f, 1}, Gold = {.52f, .39f, .19f, 1};
constexpr Color Window = {.07f, .11f, .15f, 1}, Green = {.18f, .25f, .20f, 1};
constexpr Color WarmWindow = {.95f, .65f, .30f, 1};
constexpr Color Paving = {.43f, .44f, .41f, 1}, Water = {.13f, .28f, .32f, 1};
}

PrototypeWorld::PrototypeWorld(PrototypeRenderer &renderer, std::shared_ptr<MonitorExport> monitor,
                               const CitySave::State *checkpoint)
    : m_monitorExport(monitor ? monitor : std::make_shared<MonitorExport>()), m_renderer(renderer)
{
    auto &post = m_renderer.Post();
    post.exposure = .95f;
    post.environmentStrength = .72f;
    post.bloomStrength = .10f;
    post.vignetteStrength = .34f;
    post.edgeBlurStrength = .18f;
    post.edgeStart = .85f;
    post.edgeEnd = 1.45f;

    // Normal startup is district 7's square; the optional temple review switch is off.
    post.enabled = false;
    post.exposure = 1.1f;
    post.environmentStrength = .95f;
    if (checkpoint)
        RestoreReturnCheckpoint(*checkpoint);
    else
        SelectDistrictWorld(TempleReviewStart ? 5 : 7);
}

std::optional<CitySave::State> PrototypeWorld::TakeReturnCheckpoint()
{
    if (!std::exchange(m_returnCheckpointReady, false) || !m_districtWorld || m_crystalCave)
        return {};
    CitySave::State state;
    state.gameMinutes = m_gameMinutes;
    state.monitorSeconds = m_monitorClock;
    state.inventory = m_inventory;
    state.stats = m_playerStats;
    state.exchange = m_exchangePolicy;
    state.history = m_worldHistory;
    state.lastPublishedNews = m_newsLastEvent;
    state.experience = m_playerExperience;
    state.rank = m_explorerRank;
    state.district = m_activeDistrict;
    state.reachedSecondFloor = m_reachedSecondFloor;
    state.survivedSecondFloor = m_survivedSecondFloor;
    state.firstKills = m_firstMonsterKills;
    for (size_t slot = 0; slot < m_absorbedEssences.size(); ++slot)
        if (const auto *essence = m_absorbedEssences[slot]) state.essences[slot] = essence->kind;
    state.explorers.reserve(m_caveExplorerMemory.size());
    for (const auto &saved : m_caveExplorerMemory)
    {
        const auto &npc = saved.second;
        CitySave::ExplorerMemory entry;
        entry.profile = npc.profile;
        entry.profile.position = {npc.position.x, npc.position.y, npc.position.z};
        entry.relation = npc.relation;
        entry.deceased = npc.hp <= 0;
        entry.secondFloor = npc.floor == CaveFloor::SecondFloor;
        for (const auto &item : npc.pack.gear)
            entry.gear.push_back({0, item.id, item.durability});
        entry.goods = npc.pack.goods;
        entry.stones = npc.pack.magicStones;
        state.explorers.push_back(std::move(entry));
    }
    for (const auto &profile : m_caveReturnees)
        state.returnees.push_back(profile.identity);
    return state;
}

void PrototypeWorld::RestoreReturnCheckpoint(const CitySave::State &state)
{
    m_playerExperience = state.experience;
    m_explorerRank = state.rank;
    m_reachedSecondFloor = state.reachedSecondFloor;
    m_survivedSecondFloor = state.survivedSecondFloor;
    m_firstMonsterKills = state.firstKills;
    m_worldHistory = state.history;
    m_newsLastEvent = state.lastPublishedNews;
    m_monitorClock = state.monitorSeconds;
    for (size_t slot = 0; slot < state.essences.size(); ++slot)
        if (state.essences[slot]) m_absorbedEssences[slot] = &Essence::For(*state.essences[slot]);
    for (const auto &entry : state.explorers)
    {
        auto &npc = m_caveExplorerMemory[entry.profile.identity];
        npc.profile = entry.profile;
        npc.position = {entry.profile.position.x, entry.profile.position.y, entry.profile.position.z};
        npc.hp = entry.deceased ? 0 : 1; // Living explorers receive current role stats when they next enter.
        npc.floor = entry.secondFloor ? CaveFloor::SecondFloor : CaveFloor::CrystalCave;
        npc.relation = entry.relation;
        for (const auto &item : entry.gear)
            npc.pack.gear.push_back({item.id, item.durability});
        npc.pack.goods = entry.goods;
        npc.pack.magicStones = entry.stones;
    }
    for (const auto id : state.returnees)
        m_caveReturnees.push_back(m_caveExplorerMemory.at(id).profile);
    // Reuse the plaza positions reserved during a normal return, without starting another fade.
    m_sceneTransition = SceneTransition::CaveReturn;
    m_caveReturnDistrict = state.district;
    SelectDistrictWorld(m_caveReturnDistrict);
    m_sceneTransition = SceneTransition::None;
    m_inventory = state.inventory;
    m_playerStats = state.stats;
    ApplyPlayerLevelStats();
    ApplyEssenceStats();
    m_exchangePolicy = state.exchange;
    m_gameMinutes = state.gameMinutes;
    m_systemMessages.Clear();
    m_systemMessages.Push(L"[이어하기] " + TownHospitality::DateTime(m_gameMinutes) + L" 귀환 기록을 불러왔습니다.");
}

void PrototypeWorld::ReportReturnSave(bool saved)
{
    m_systemMessages.Push(saved ? L"[저장] 도시 귀환 기록을 자동 저장했습니다."
                                : L"[저장] 귀환 기록을 저장하지 못했습니다. 저장 폴더를 확인하세요.",
        saved ? SystemMessageKind::Gain : SystemMessageKind::Loss);
}

std::uint32_t PrototypeWorld::Hash(int value)
{
    std::uint32_t x = static_cast<std::uint32_t>(value) + 0x9e3779b9U;
    x = (x ^ (x >> 16)) * 0x85ebca6bU;
    x = (x ^ (x >> 13)) * 0xc2b2ae35U;
    return x ^ (x >> 16);
}

Color PrototypeWorld::Tint(Color c, float f)
{
    return {c.r * f, c.g * f, c.b * f, c.a};
}

void PrototypeWorld::Tri(V a, V b, V c, Color color, bool shade)
{
    if (shade)
    {
        const V u = {b.x - a.x, b.y - a.y, b.z - a.z}, v = {c.x - a.x, c.y - a.y, c.z - a.z};
        const V n = {u.y * v.z - u.z * v.y, u.z * v.x - u.x * v.z, u.x * v.y - u.y * v.x};
        const float length = std::sqrt(n.x * n.x + n.y * n.y + n.z * n.z);

        if (length > .0001f)
            color = Tint(color, .52f + .48f * (std::max)(0.f, (-.45f * n.x + .82f * n.y + .35f * n.z) / length));
    }

    m_faces.push_back({{{a, b, c}}, color, m_currentActor ? m_currentActor : m_actorParent});
}

void PrototypeWorld::Quad(V a, V b, V c, V d, Color color, bool shade)
{
    ActorScope actor(*this, "Surface", false, true);
    Tri(a, b, c, color, shade);
    Tri(a, c, d, color, shade);
}

void PrototypeWorld::Box(V p, float w, float d, float h, Color color, float angle)
{
    ActorScope actor(*this, "Box", false, true);
    const auto at = [&](float x, float y, float z) -> V {
        return {p.x + x * std::cos(angle) - z * std::sin(angle), p.y + y,
                p.z + x * std::sin(angle) + z * std::cos(angle)};
    };
    const V a = at(-w / 2, 0, -d / 2), b = at(w / 2, 0, -d / 2), c = at(w / 2, 0, d / 2), e = at(-w / 2, 0, d / 2);
    const V A = at(-w / 2, h, -d / 2), B = at(w / 2, h, -d / 2), C = at(w / 2, h, d / 2), E = at(-w / 2, h, d / 2);
    Quad(A, E, C, B, color);
    Quad(a, A, B, b, color);
    Quad(b, B, C, c, color);
    Quad(c, C, E, e, color);
    Quad(e, E, A, a, color);
}

void PrototypeWorld::Cylinder(V p, float radius, float height, Color color, int segments, float topRadius)
{
    ActorScope actor(*this, "Cylinder", false, true);

    if (topRadius < 0)
        topRadius = radius;
    const V center = {p.x, p.y + height, p.z};

    for (int i = 0; i < segments; ++i)
    {
        const float a = 2 * Pi * i / segments, b = 2 * Pi * (i + 1) / segments;
        const V lowA = {p.x + std::cos(a) * radius, p.y, p.z + std::sin(a) * radius};
        const V lowB = {p.x + std::cos(b) * radius, p.y, p.z + std::sin(b) * radius};
        const V highA = {p.x + std::cos(a) * topRadius, p.y + height, p.z + std::sin(a) * topRadius};
        const V highB = {p.x + std::cos(b) * topRadius, p.y + height, p.z + std::sin(b) * topRadius};
        Quad(lowA, highA, highB, lowB, color);

        if (topRadius > 0)
            Tri(center, highB, highA, color);
    }
}

void PrototypeWorld::House(V p, float w, float d, float h, Color roof, float angle, float condition)
{
    ActorScope actor(*this, "House", false);
    ++m_houses;
    Block(p, w, d, h, angle);
    using Environment = RafdoniaModels::Environment;
    const auto estate = condition >= 1.1f && w >= 20 ? Environment::NobleHouse :
        DistrictAt(p.x,p.z) == 5 && h <= 7 ? Environment::FarmHouse : Environment::None;
    if (PlaceRafdoniaProp(estate,p,{w,h+w*.58f,d},angle))
        return;
    const Color facade = Tint(Stone, condition * (.85f + (Hash(m_houses) % 17) * .008f));
    Box(p, w, d, h, facade, angle);
    const auto at = [&](float x, float y, float z) -> V {
        return {p.x + x * std::cos(angle) - z * std::sin(angle), p.y + y,
                p.z + x * std::sin(angle) + z * std::cos(angle)};
    };
    const float rise = w * .58f;
    Quad(at(-w * .6f, h, -d * .6f), at(-w * .6f, h, d * .6f), at(0, h + rise, d * .6f), at(0, h + rise, -d * .6f),
         roof);
    Quad(at(0, h + rise, -d * .6f), at(0, h + rise, d * .6f), at(w * .6f, h, d * .6f), at(w * .6f, h, -d * .6f), roof);
    Tri(at(-w * .5f, h, d * .5f), at(w * .5f, h, d * .5f), at(0, h + rise, d * .5f), facade);
    Tri(at(w * .5f, h, -d * .5f), at(-w * .5f, h, -d * .5f), at(0, h + rise, -d * .5f), facade);

    // Windows are real small quads on the facade, not image textures.
    const int floors = (std::max)(1, static_cast<int>(h / 3.4f));

    for (int floor = 0; floor < floors; ++floor)
        for (int side : {-1, 1})
        {
            const float x = side * w * .24f, y = 1.1f + floor * h / floors;
            const Color window = Hash(m_houses * 11 + floor * 2 + (side + 1) / 2) % 7 == 0 ? WarmWindow : Window;
            Quad(at(x - .45f, y, d * .5f + .03f), at(x + .45f, y, d * .5f + .03f),
                 at(x + .45f, y + 1.25f, d * .5f + .03f), at(x - .45f, y + 1.25f, d * .5f + .03f), window, false);
        }

    Box(at(w * .22f, h + rise * .3f, -d * .2f), .8f, .8f, 2, facade, angle);

    if (condition < .82f)
    {
        // Patchwork masonry and boarded windows make poorer alleys legible close up.
        Box(at(-w * .22f, 1, d * .5f + .08f), w * .35f, .15f, 1.4f, Tint(facade, .65f), angle);
        Box(at(w * .24f, 2, d * .5f + .14f), 1.3f, .18f, .24f, {.29f, .22f, .17f, 1}, angle);
    }
}

void PrototypeWorld::Tower(V p, float width, float height)
{
    ActorScope actor(*this, "Tower", false);
    Block(p, width, width, height);
    Box(p, width, width, height, Stone);
    Box({p.x, p.y + height - 1, p.z}, width + 1, width + 1, 1.4f, Trim);
    Cylinder({p.x, p.y + height + .4f, p.z}, width * .78f, width * 1.5f, Roof, 4, 0);
    Cylinder({p.x, p.y + height + width * 1.5f, p.z}, .22f, 3.5f, Gold, 6, .07f);

    for (int side : {-1, 1})
        Box({p.x + side * width * .24f, p.y + height * .57f, p.z + width * .5f + .03f}, .65f, .07f, height * .21f,
            Window);
}

void PrototypeWorld::Tree(V p, float h)
{
    ActorScope actor(*this, "Tree", false);
    Block(p, .65f, .65f, h * .4f);
    using Environment = RafdoniaModels::Environment;
    constexpr Environment trees[] = {Environment::TreeBroadleaf,Environment::TreePine,
                                     Environment::TreeBare,Environment::TreeOrchard};
    const unsigned choice = Hash(static_cast<int>(p.x)*131 + static_cast<int>(p.z));
    if (PlaceRafdoniaProp(trees[choice%std::size(trees)],p,{h*.60f,h*1.05f,h*.60f}))
        return;
    Box(p, .65f, .65f, h * .4f, {.30f, .24f, .16f, 1});
    Cylinder({p.x, p.y + h * .2f, p.z}, h * .3f, h * .65f, Green, 7, 0);
    Cylinder({p.x, p.y + h * .5f, p.z}, h * .22f, h * .55f, Tint(Green, 1.15f), 7, 0);
}

void PrototypeWorld::Arch(V p, float span, float height, float depth, float angle)
{
    ActorScope actor(*this, "Arch", false);
    const auto at = [&](float x, float y, float z) -> V {
        return {p.x + x * std::cos(angle) - z * std::sin(angle), p.y + y,
                p.z + x * std::sin(angle) + z * std::cos(angle)};
    };
    const float r = span * .5f, spring = height - r;
    Block(at(-r - 1, 0, 0), 2, depth, height, angle);
    Block(at(r + 1, 0, 0), 2, depth, height, angle);
    Box(at(-r - 1, 0, 0), 2, depth, height, Stone, angle);
    Box(at(r + 1, 0, 0), 2, depth, height, Stone, angle);

    // Curved masonry above the opening. The arch remains genuinely hollow.
    for (int i = 0; i < 12; ++i)
    {
        const float a = Pi * i / 12, b = Pi * (i + 1) / 12;
        const float x1 = std::cos(a) * r, x2 = std::cos(b) * r;
        const float y1 = spring + std::sin(a) * r, y2 = spring + std::sin(b) * r;
        Quad(at(x1, y1, depth / 2), at(x1, height + 2, depth / 2), at(x2, height + 2, depth / 2), at(x2, y2, depth / 2),
             Stone);
        Quad(at(x2, y2, -depth / 2), at(x2, height + 2, -depth / 2), at(x1, height + 2, -depth / 2),
             at(x1, y1, -depth / 2), Stone);
        Quad(at(x1, y1, -depth / 2), at(x1, y1, depth / 2), at(x2, y2, depth / 2), at(x2, y2, -depth / 2),
             Tint(Stone, .8f));
    }

    Box(at(0, height + 2, 0), span + 4, depth + 1, 1, Trim, angle);
}

void PrototypeWorld::Fountain(V p, float r)
{
    ActorScope actor(*this, "Fountain", false);

    // Conservative square footprint keeps the character outside the basin.
    Block(p, 2 * r, 2 * r, 10);
    Cylinder(p, r, 1, Trim, 48);
    Cylinder({p.x, p.y + 1.02f, p.z}, r * .88f, .15f, Water, 48);
    Cylinder({p.x, p.y + 1.2f, p.z}, r * .22f, 3, Stone, 12);
    Cylinder({p.x, p.y + 4.2f, p.z}, r * .5f, .65f, Trim, 32);
    Cylinder({p.x, p.y + 4.87f, p.z}, r * .41f, .1f, Tint(Water, 1.2f), 32);
    Cylinder({p.x, p.y + 4.97f, p.z}, .75f, 4, Stone, 8, .35f);
    Cylinder({p.x, p.y + 8.97f, p.z}, 1.2f, 2.1f, Gold, 6, 0);
}

void PrototypeWorld::Pointer(int x, int y)
{
    m_pointerX = x;
    m_pointerY = y;
    m_pointerValid = x >= 0 && y >= 0 && x < m_renderer.Width() && y < m_renderer.Height();
}

void PrototypeWorld::PointerOutside()
{
    m_pointerValid = false;
    m_pointerLeftDown = false;
}

void PrototypeWorld::UpdatePlayerAim(bool rebaseAttack)
{
    if (!m_pointerValid || m_observing || m_inventoryOpen || m_exchangeOpen || m_caveMapOpen ||
        m_inventory.Stamina().Sleeping() ||
        m_dialogueNpc || m_transportMenu >= 0 || !ActorActive(m_playerActor) ||
        (m_crystalCave && m_cavePlayerHp <= 0) ||
        m_pointerX >= m_renderer.Width() || m_pointerY >= m_renderer.Height())
        return;

    RefreshViewBasis();
    const auto feet = Project(m_player);
    PlayerControl::Direction direction{};
    if (!PlayerControl::GroundDirection(m_pointerX - feet.x, m_pointerY - feet.y,
                                        Scale(), m_yaw, m_pitch, direction))
        return;
    const float heading = std::atan2(direction.x, direction.z);
    if (heading == m_facing)
        return;

    // Only intentional aiming may rebase a live swing; external actor edits
    // still fail the existing stale-transform check instead of hitting remotely.
    const bool rebase = rebaseAttack && m_playerAttackTime > 0 && m_playerAttackPathReady && PlayerAttackTransformCurrent();
    m_facing = heading;
    SyncPlayerActor();
    if (rebase)
        BuildPlayerAttackPath();
}

void PrototypeWorld::StartPlayerAttack(bool shieldAttack, bool deliberateFriendlyFire)
{
    if (m_observing || m_inventoryOpen || m_caveMapOpen || m_dialogueNpc ||
        m_transportMenu >= 0 || m_playerAttackTime > 0 || m_essenceDashRemaining > 0 || !ActorActive(m_playerActor) ||
        !ActorActive(m_playerEquipmentActor) || (m_crystalCave && (m_cavePlayerHp <= 0 || CavePlayerActionBlocked())))
        return;

    if (m_inventory.Stamina().Sleeping())
        return; // Attacking is neither possible nor a wake command while asleep.
    if (m_playerSleepBlend > .05f) return; // Finish getting up before a new swing.

    const auto kind = shieldAttack ?
        (m_playerStats.ShieldEquipped() ? PlayerStatus::EquipmentKind::Shield : PlayerStatus::EquipmentKind::None) :
        m_playerStats.WeaponKind();
    if (kind == PlayerStatus::EquipmentKind::None)
        return;

    if (kind == PlayerStatus::EquipmentKind::Bow)
    {
        m_playerFriendlyFire = deliberateFriendlyFire;
        TryCaveBowShot();
        return;
    }

    const bool frenzy = HasEssence(Essence::Kind::Werewolf) && EssenceEffects(Essence::Kind::Werewolf).activeUntil > m_essenceTime;
    if (!m_renderer.PlayerAttackReady(kind))
    {
        m_systemMessages.Push(L"[공격] 애니메이션/도끼 궤적 데이터 로드 실패. player.attack, axe.mesh, axe.blade를 확인하세요.");
        return;
    }

    // Charge once, only after an actual swing can start. Shield strikes cost the same;
    // passive automatic shield defense has no additional stamina cost.
    if (m_crystalCave && !m_npcPaused &&
        !m_inventory.SpendAttackStamina(m_playerStats.MaxStamina(), PreservePlayerResources(), frenzy && !shieldAttack ? 1.25 : 1.))
    {
        m_systemMessages.Push(L"[기력] 공격할 기력이 부족합니다. 안전한 곳에서 B로 잠을 자세요.", SystemMessageKind::Status);
        return;
    }

    EndEssenceCamouflage();
    EssenceEffects(Essence::Kind::GoblinArcher).activeUntil = 0;
    UpdatePlayerAim(); // Aim from this click before taking the attack's world transform.
    m_playerAttackKind = kind;
    m_playerFriendlyFire = deliberateFriendlyFire;
    m_playerAttackTime = PlayerAttack::Duration;
    m_playerAttackHitStop = 0;
    m_playerAttackHitStopApplied = false;
    if (++m_playerAttackId == 0)
        ++m_playerAttackId;
    m_playerAttackFrom = m_playerAttackTo = -1;
    m_playerAttackPathReady = false; // A new swing must not inherit the previous ribbon's history.
    BuildPlayerAttackPath();
}

void PrototypeWorld::BuildPlayerAttackPath()
{
    SyncPlayerActor();
    const std::array<float, 4> movement{m_stride, m_playerWalkBlend, m_playerRunBlend, m_playerMoveAngle};
    const bool localChanged = m_localAttackKind != m_playerAttackKind || movement != m_localAttackMovement;
    if (m_playerAttackPathReady && !localChanged && PlayerAttackTransformCurrent())
        return;
    m_playerAttackEquipmentTransform = m_sceneGraph.Find(m_playerEquipmentActor)->WorldTransform();
    const auto &equipment = m_playerAttackEquipmentTransform;
    const PlayerAttack::Vec origin{m_player.x, m_player.y, m_player.z};
    const auto clipWall = [&](PlayerAttack::Vec point) {
        if (!m_crystalCave || m_caveLayout.ClearSight({origin.x, origin.z}, {point.x, point.z}))
            return point;
        const float dx = point.x - origin.x, dz = point.z - origin.z;
        float low = 0, high = 1;
        for (int step = 0; step < 10; ++step)
        {
            const float middle = (low + high) * .5f;
            if (m_caveLayout.ClearSight({origin.x, origin.z}, {origin.x + dx * middle, origin.z + dz * middle}))
                low = middle;
            else
                high = middle;
        }
        point.x = origin.x + dx * low;
        point.z = origin.z + dz * low;
        return point;
    };

    // Reuse stationary local samples. Moving legs change the shared grounding
    // offset, so rebake only when their phase/blend/direction or equipment changes.
    if (localChanged)
    {
        for (size_t i = 0; i < m_playerLocalAttackPath.size(); ++i)
            m_playerLocalAttackPath[i] = m_renderer.PlayerBlade(PlayerAttack::SliceTime(i), 0, 0, 0, 1, 0,
                m_playerAttackKind, m_stride, m_playerWalkBlend, m_playerRunBlend, m_playerMoveAngle);
        m_localAttackKind = m_playerAttackKind;
        m_localAttackMovement = movement;
    }
    const float c = std::cos(equipment.yaw), s = std::sin(equipment.yaw);
    for (size_t i = 0; i < m_playerAttackPath.size(); ++i)
    {
        auto &blade = m_playerAttackPath[i];
        for (size_t j = 0; j < blade.size(); ++j)
        {
            const auto &p = m_playerLocalAttackPath[i][j];
            const PlayerAttack::Vec point{equipment.position.x + (p.x * c - p.z * s) * equipment.scale,
                                         equipment.position.y + p.y * equipment.scale,
                                         equipment.position.z + (p.x * s + p.z * c) * equipment.scale};
            blade[j] = clipWall(PlayerAttack::ExpandReach(point, origin));
        }
    }
    for (size_t i = 0; i < m_playerAttackCloseEdges.size(); ++i)
        m_playerAttackCloseEdges[i] = clipWall(PlayerAttack::CloseEdge(
            {origin.x, origin.y + .055f, origin.z}, m_facing, i));
    m_playerAttackPathReady = true;
}

void PrototypeWorld::CancelPlayerAttack()
{
    m_playerAttackTime = 0;
    m_playerAttackKind = PlayerStatus::EquipmentKind::None;
    m_playerAttackHitStop = 0;
    m_playerAttackHitStopApplied = false;
    m_playerAttackFrom = m_playerAttackTo = -1;
    m_playerAttackPathReady = false;
}

void PrototypeWorld::UpdatePlayerAttackSweep(float previousRemaining)
{
    m_playerAttackFrom = m_playerAttackTo = -1;
    if (previousRemaining <= 0 || !m_playerAttackPathReady)
        return;
    if (!PlayerAttackTransformCurrent())
    {
        CancelPlayerAttack(); // External actor edits/teleports cannot reuse stale world-space paths.
        return;
    }

    // Leave already drawn samples in world space. Across this update, blend
    // each crossed sample from the prior placement to the newly resolved one.
    // A slow frame must not place its whole strike at the frame's final position.
    const float before = PlayerAttack::Duration - previousRemaining;
    const float after = PlayerAttack::Duration - m_playerAttackTime;
    for (size_t i = 0; i < m_playerAttackPath.size(); ++i)
    {
        const float time = PlayerAttack::SliceTime(i);
        const float weight = after > before ? (std::clamp)((time - before) / (after - before), 0.f, 1.f) : 0.f;
        m_playerAttackPath[i] = PlayerAttack::Interpolate(m_playerPreviousAttackPath[i], m_playerAttackPath[i], weight);
    }

    m_playerAttackFrom = (std::max)(PlayerAttack::StrikeBegin, PlayerAttack::Duration - previousRemaining);
    m_playerAttackTo = (std::min)(PlayerAttack::StrikeEnd, PlayerAttack::Duration - m_playerAttackTime);
    if (m_playerAttackTo <= m_playerAttackFrom)
        return;

    m_playerAttackMinimum = {1e10f, 1e10f, 1e10f};
    m_playerAttackMaximum = {-1e10f, -1e10f, -1e10f};
    const auto extend = [&](const PlayerAttack::Blade &blade) {
        for (const auto &p : blade)
        {
            m_playerAttackMinimum.x = (std::min)(m_playerAttackMinimum.x, p.x);
            m_playerAttackMinimum.y = (std::min)(m_playerAttackMinimum.y, p.y);
            m_playerAttackMinimum.z = (std::min)(m_playerAttackMinimum.z, p.z);
            m_playerAttackMaximum.x = (std::max)(m_playerAttackMaximum.x, p.x);
            m_playerAttackMaximum.y = (std::max)(m_playerAttackMaximum.y, p.y);
            m_playerAttackMaximum.z = (std::max)(m_playerAttackMaximum.z, p.z);
        }
    };
    for (size_t i = 0; i < PlayerAttack::SweepSteps; ++i)
    {
        PlayerAttack::Blade a{}, b{};
        if (PlayerAttack::Strip(m_playerAttackPath, i, m_playerAttackFrom, m_playerAttackTo, a, b))
        {
            extend(a);
            extend(b);
        }
    }
}

bool PrototypeWorld::PlayerAttackTransformCurrent() const
{
    if (!ActorActive(m_playerEquipmentActor))
        return false;
    const auto &now = m_sceneGraph.Find(m_playerEquipmentActor)->WorldTransform();
    const auto &start = m_playerAttackEquipmentTransform;
    return now.position.x == start.position.x && now.position.y == start.position.y &&
           now.position.z == start.position.z && now.yaw == start.yaw && now.scale == start.scale;
}

void PrototypeWorld::BeginSceneTransition(SceneTransition transition)
{
    CloseNpcDialogue();
    m_inventoryOpen = m_exchangeOpen = false;
    CancelPlayerAttack();
    m_moving = false;
    m_sceneTransitionTime = 0;
    m_sceneTransition = transition;
}

void PrototypeWorld::UpdateSceneTransition(float dt)
{
    const float previous = m_sceneTransitionTime;
    m_sceneTransitionTime += dt;
    // Apply the scene/clock change once, behind the fully opaque part of the fade.
    if (previous < SceneFadeOut && m_sceneTransitionTime >= SceneFadeOut)
    {
        if (m_sceneTransition == SceneTransition::CaveReturn)
            ReturnFromCrystalCave();
        else if (m_sceneTransition == SceneTransition::CaveFloorChange)
            ChangeCaveFloor();
        else
        {
            m_gameMinutes = m_lodgingWakeMinute;
            m_systemMessages.Push(L"[숙박] " + TownHospitality::DateTime(m_gameMinutes) +
                L"에 여관 앞에서 일어났습니다. -" + std::to_wstring(m_lodgingPrice) + L"스톤", SystemMessageKind::Loss);
            UpdateGuildInvestigations();
        }
    }
    if (m_sceneTransition == SceneTransition::CaveFloorChange && previous >= SceneFadeOut && m_crystalCave)
        UpdateCaveChunks();
    if (m_sceneTransitionTime >= SceneTransitionEnd)
        m_sceneTransition = SceneTransition::None;
}

void PrototypeWorld::Update(float dt, float horizontal, float vertical, bool fast)
{
    if (ExpeditionFailed())
        return;
    if (InSceneTransition())
    {
        UpdateSceneTransition(dt);
        UpdateMonitor(dt);
        return;
    }
    if (m_inventory.Stamina().Sleeping())
    {
        if (!m_crystalCave || m_observing || !ActorActive(m_playerActor) || m_cavePlayerHp <= 0)
            WakePlayer(L"수면 가능한 상태가 아니어서 종료했습니다.");
        horizontal=vertical=0;
        fast=false;
    }
    m_playerSleepBlend = PlayerSleep::AdvanceBlend(m_playerSleepBlend, m_inventory.Stamina().Sleeping(), dt);
    if (m_crystalCave && m_caveMapOpen)
    {
        UpdateMonitor(dt); // Map pauses gameplay, not the local observer's heartbeat.
        return;
    }
    SyncActors();
    SyncPlayerActor();
    UpdatePlayerHitResponse(dt);
    m_time += dt;

    if (m_observing || (m_crystalCave && m_cavePlayerHp <= 0))
        CancelPlayerAttack();

    // Advance once in both city and cave. Sweep every crossed strike sample,
    // even when a long frame skips the entire strike interval.
    const float previousAttackTime = m_playerAttackTime;
    // Check BEFORE normal movement: only our collision-resolved movement/aim
    // may relocate a swing. External actor edits still invalidate stale paths.
    if (previousAttackTime > 0 && m_playerAttackPathReady && !PlayerAttackTransformCurrent())
        CancelPlayerAttack();
    if (m_playerAttackPathReady)
        m_playerPreviousAttackPath = m_playerAttackPath;
    const float attackMotionDt = HitFeedback::ConsumePause(m_playerAttackHitStop, dt);
    float ailmentAttackScale = m_crystalCave ? m_inventory.Ailments().AttackScale() : 1.f;
    if (HasEssence(Essence::Kind::Skeleton) && ailmentAttackScale < 1.f)
        ailmentAttackScale = .65f;
    float playerAttackDt = attackMotionDt * ailmentAttackScale;
    if (HasEssence(Essence::Kind::Werewolf) && EssenceEffects(Essence::Kind::Werewolf).activeUntil > m_essenceTime &&
        m_playerAttackKind != PlayerStatus::EquipmentKind::Shield)
    {
        const float beforeRecovery = (std::max)(0.f, m_playerAttackTime - (PlayerAttack::Duration - PlayerAttack::StrikeEnd));
        playerAttackDt += (std::max)(0.f, playerAttackDt - beforeRecovery) * .25f;
    }
    m_playerAttackTime = (std::max)(0.f, m_playerAttackTime - playerAttackDt);

    const double gameMinutesBefore = m_gameMinutes;
    if (m_crystalCave) PrepareNightFrame(dt,std::hypot(horizontal,vertical)>.01f || m_playerAttackTime>0);
    if (m_crystalCave)
    {
        if (!m_npcPaused)
            m_gameMinutes = (std::min)(m_caveClosesAt, m_gameMinutes + NightMinutes(dt));
        UpdateCaveFloorClosure(gameMinutesBefore);
    }
    UpdateTransport();
    UpdateEconomy(dt);
    m_caveMovementScale=PlayerSleep::MovementMultiplier(m_gameMinutes-gameMinutesBefore,dt);

    const auto hungerBefore = m_inventory.Survival().Stage();
    const int hpBeforeHunger = m_cavePlayerHp;
    m_inventory.AdvanceSurvival(m_gameMinutes - gameMinutesBefore,
                               m_crystalCave && !m_observing && ActorActive(m_playerActor),
                               m_cavePlayerHp, m_playerStats.MaxHp(), PreservePlayerResources());
    const auto hungerNow = m_inventory.Survival().Stage();
    if (m_cavePlayerHp < hpBeforeHunger && m_cavePlayerHp<=0)
        WakePlayer(L"굶주림으로 사망했습니다.");
    if (hungerNow != hungerBefore)
        m_systemMessages.Push(hungerNow == PlayerSurvival::Hunger::Starving
            ? L"[기아] 포만감 0 · 이동속도 80% 감소, 게임 시간 1분마다 최대 HP 1% 손실. 식량을 드세요."
            : L"[허기] 포만감 30 이하 · 이동속도 10~80% 감소 (포만감이 낮을수록 증가). 식량을 준비하세요.", SystemMessageKind::Status);
    UpdatePlayerAilments(dt);
    if (ExpeditionFailed())
        return;
    if (m_crystalCave && m_gameMinutes >= m_caveClosesAt)
    {
        BeginSceneTransition(SceneTransition::CaveReturn);
        return;
    }
    if (m_dialogueNpc)
        UpdateNpcInteraction();

    if (m_dialogueNpc || m_transportMenu >= 0 || m_inventoryOpen ||
        m_inventory.Stamina().Sleeping() || m_playerSleepBlend > .05f ||
        (m_crystalCave && (m_cavePlayerHp <= 0 || CavePlayerActionBlocked() ||
            (!m_observing && !m_inventory.Stamina().CanMove(m_playerStats.MaxStamina())))) || m_playerKnockbackThisFrame)
        horizontal = vertical = 0;

    if (m_districtWorld)
    {
        UpdateDistrictChunks();
        SyncActors();
    }

    const float walkSpeed = m_scaleStudy ? (fast ? StudyRunSpeed : StudyWalkSpeed) :
        12.f * MovementSpeedScale * (fast ? 1.8f : 1.f);
    // Hit-stop freezes movement and the lower clip as well as the strike clock.
    const float movementDt = previousAttackTime > 0 ? attackMotionDt : dt;
    const float attackSpeed = PlayerAttack::MovementScale((previousAttackTime + m_playerAttackTime) * .5f);
    const float speed = m_observing ? 65 * dt * (fast ? 2.5f : 1.f) / m_zoom :
        walkSpeed * m_playerSpeedMultiplier * movementDt * attackSpeed *
            (m_crystalCave ? m_inventory.Survival().MovementScale() * m_inventory.Ailments().MovementScale() : 1.f);
    m_companionMoveBudget = m_crystalCave && !m_observing ? speed : 0.f;
    const float length = std::hypot(horizontal, vertical);
    m_moving = false;
    bool staminaMoving = false;
    const float poseBlend = 1.f - std::exp(-12.f * movementDt);
    // Preserve cycle phase while crossing between Walk and Run. Blend stride
    // metadata at the same weight as the rendered poses.
    m_playerRunBlend += (((fast && length > .01f && !m_observing) ? 1.f : 0.f)
                        - m_playerRunBlend) * poseBlend;

    const bool canDash = m_essenceDashRemaining > 0 && CanUseEssenceControls() &&
        m_inventory.Stamina().CanMove(m_playerStats.MaxStamina());
    if (!canDash)
        m_essenceDashRemaining = 0;
    if ((canDash || length > .01f) && (m_observing || ActorActive(m_playerActor)))
    {
        const float dashStep = canDash ? (std::min)(m_essenceDashRemaining, dt * Essence::DashSpeed * MovementSpeedScale) : 0.f;
        const float h = canDash ? 0.f : horizontal / length * speed;
        const float v = canDash ? 0.f : vertical / length * speed;
        const float dx = canDash ? m_essenceDashDirection.x * dashStep : h * std::cos(m_yaw) + v * std::sin(m_yaw);
        const float dz = canDash ? m_essenceDashDirection.z * dashStep : -h * std::sin(m_yaw) + v * std::cos(m_yaw);

        if (m_observing)
        {
            m_cameraX += dx;
            m_cameraZ += dz;
            const float radius = std::hypot(m_cameraX, m_cameraZ);
            const float limit = m_crystalCave     ? -m_caveLayout.Origin() * 1.42f
                                : m_districtWorld ? CityDistricts::WorldRadius + 150.f
                                : m_districtPlan  ? 950.f
                                : m_lodgingStudy  ? 340.f
                                : m_marketStudy   ? 260.f
                                : m_scaleStudy    ? 45.f
                                                  : 390.f;

            if (radius > limit && (!m_crystalCave || m_caveFloor != CaveFloor::SecondFloor))
            {
                m_cameraX *= limit / radius;
                m_cameraZ *= limit / radius;
            }

            m_view = 0;
        }
        else
        {
            const V before = m_player;
            MovePlayer(dx, dz, !canDash);
            if (canDash && m_essenceDashKind == Essence::Kind::Vulkar && HitEssenceCharge(before, m_player))
                m_essenceDashRemaining = 0;
            if (ExpeditionFailed())
                return;
            const float distance = std::hypot(m_player.x - before.x, m_player.z - before.z);
            if (m_crystalCave && !canDash && distance > .001f)
                m_companionMoveBudget = distance;
            if (canDash && m_essenceDashRemaining > 0)
                m_essenceDashRemaining = distance + .001f < dashStep ? 0.f : m_essenceDashRemaining - dashStep;
            staminaMoving = distance > 1.e-6f;
            m_moving = distance > .001f;
            if (m_moving)
            {
                m_playerMoveX = (m_player.x - before.x) / distance;
                m_playerMoveZ = (m_player.z - before.z) / distance;
            }
            m_renderer.PreparePlayerModel();
            const auto *playerActor = m_sceneGraph.Find(m_playerActor);
            const float actorScale = playerActor ? playerActor->WorldTransform().scale : 1.f;
            const float height = CharacterDimensions::PlayerHeight * actorScale;
            const float cycleDistance = (std::max)(.001f, height * m_renderer.PlayerLocomotionDistance(m_playerRunBlend));
            // Preserve the preferred short-step walk and its previous cadence.
            // Run retains its separate stride; debug speeds stay bounded.
            const float maxCyclesPerSecond = 1.4f + .8f*m_playerRunBlend;
            const float cycles = (std::min)(distance / cycleDistance,
                                            maxCyclesPerSecond * (std::max)(0.f, movementDt));
            m_stride = std::fmod(m_stride + cycles * 6.28318530718f, 6.28318530718f);
        }
    }

    if (HasEssence(Essence::Kind::Vulkar))
    {
        auto &effect = EssenceEffects(Essence::Kind::Vulkar);
        if (staminaMoving && fast && !canDash)
        {
            const V direction{m_playerMoveX, 0, m_playerMoveZ};
            if (direction.x * effect.runDirection.x + direction.z * effect.runDirection.z < .98f)
                effect.straightRun = 0;
            if (effect.straightRun == 0) effect.runDirection = direction;
            effect.straightRun += dt;
            if (effect.straightRun >= 2.f) effect.runCharged = true;
        }
        else
            effect.straightRun = 0;
    }
    m_playerWalkBlend += ((m_moving ? 1.f : 0.f) - m_playerWalkBlend) * poseBlend;

    // Use actual collision-resolved locomotion, not a held key against a wall.
    // Map returns before this point; city, observer, death and the debug clock pause do not advance fatigue.
    m_inventory.AdvanceStamina(m_gameMinutes - gameMinutesBefore,
        m_crystalCave && !m_observing && !m_npcPaused && m_cavePlayerHp > 0 && ActorActive(m_playerActor),
        m_playerStats.MaxStamina(), m_playerStats.Value(PlayerStatus::Stat::Endurance),
        staminaMoving, fast, CaveClockAccelerated(), m_debugInvulnerable);
    AdvanceNightTime(m_gameMinutes-gameMinutesBefore);
    if (m_inventory.Stamina().Sleeping() && !m_night.rest &&
        PlayerSleep::TimedOut(m_inventory.Stamina().SleptMinutes()))
        WakePlayer(L"2시간 수면을 마쳐 자동으로 일어났습니다.");
    UpdateSleepAmbush();

    if (!m_observing)
    {
        const float blend = 1 - std::exp(-12 * dt);
        m_cameraX += (m_player.x - m_cameraX) * blend;
        m_cameraZ += (m_player.z - m_cameraZ) * blend;
        m_cameraHeight += (m_player.y + (m_scaleStudy ? 1.5f : 2.f) - m_cameraHeight) * blend;
    }

    SyncPlayerActor();
    UpdatePlayerAim(false); // Batch movement, aim and lower-pose changes into one path refresh below.
    m_playerMoveAngle = PlayerControl::LocalMovementAngle(m_playerMoveX, m_playerMoveZ, m_facing);
    if (previousAttackTime > 0 && m_playerAttackPathReady)
        BuildPlayerAttackPath(); // Also retain the last crossed strike on a long frame ending the attack.
    UpdatePlayerAttackSweep(previousAttackTime);
    UpdateBuildingFade(dt);
    if (m_crystalCave)
    {
        // Stream once after movement, before updating monster actors and rendering.
        if (!m_npcPaused)
            AdvanceEssence(dt);
        UpdateCaveChunks();
        UpdateCaveHitFeedback(dt);
        UpdateCaveRespawns();
        UpdateCaveExplorers(dt);
        if (ExpeditionFailed())
            return;
        UpdateCaveMonsters(dt);
        if (ExpeditionFailed())
            return;
        UpdateCaveLoot(dt);
    }

    if (m_districtWorld)
    {
        UpdatePlayerDistrict();
        UpdateNpcs(dt);
        UpdateGuildInvestigations();
        UpdateCityGuards(dt);
    }

    UpdateNpcInteraction();
    UpdateMonitor(dt);
}

void PrototypeWorld::Zoom(int direction)
{
    if (m_crystalCave && m_caveMapOpen)
    {
        const float zoom = (std::clamp)(m_caveMapZoom * std::pow(1.25f,static_cast<float>(direction)),1.f,16.f);
        m_caveMapDirty |= zoom != m_caveMapZoom;
        m_caveMapZoom = zoom;
        return;
    }
    if (m_crystalCave)
    {
        m_zoom = (std::clamp)(m_zoom * std::pow(1.15f, static_cast<float>(direction)), 4.f, 18.f);
        if (!m_observing)
            m_walkZoom = m_zoom;
        return;
    }

    if (m_districtWorld)
    {
        m_zoom = (std::clamp)(m_zoom * std::pow(1.15f, static_cast<float>(direction)), .18f, 18.f);

        if (!m_observing)
            m_walkZoom = m_zoom;
        return;
    }

    if (m_districtPlan)
    {
        m_zoom = (std::clamp)(m_zoom * std::pow(1.15f, static_cast<float>(direction)), .35f, 2.4f);
        return;
    }

    if (m_layoutStudy)
    {
        m_zoom = (std::clamp)(m_zoom * std::pow(1.15f, static_cast<float>(direction)), .28f, 2.4f);
        return;
    }

    m_zoom = (std::clamp)(m_zoom * std::pow(1.15f, static_cast<float>(direction)),
                          m_marketStudy  ? 1.2f
                          : m_scaleStudy ? 2.5f
                                         : .35f,
                          m_scaleStudy ? 18.f : 10.f);

    if (!m_observing)
        m_walkZoom = m_zoom;
}

void PrototypeWorld::Rotate(int direction)
{
    m_yaw = std::remainder(m_yaw + direction * Pi / 12, 2 * Pi);
}

void PrototypeWorld::TogglePitch()
{
    if (m_layoutStudy)
    {
        m_pitch = m_pitch > 1.4f ? 1.05f : 1.5707963f;
        return;
    }

    m_pitch = m_pitch > .8f ? .65f : 1.12f;
}

void PrototypeWorld::Focus(int view)
{
    if (view == 15 && !m_districtWorld)
        return; // O observes the current district's temple; other scenes keep their camera.
    if (m_crystalCave)
    {
        CaveFocus(view);
        return;
    }
    if (view > 11 && !m_districtWorld)
        return;

    if (m_districtWorld)
    {
        DistrictWorldFocus(view);
        return;
    }

    if (m_districtPlan)
    {
        DistrictPlanFocus(view);
        return;
    }

    if (m_layoutStudy)
    {
        LayoutFocus(view);
        return;
    }

    if (m_scaleStudy)
    {
        StudyFocus(view);
        return;
    }

    if (!m_observing)
        m_walkZoom = m_zoom;
    m_observing = true;
    m_view = view;
    m_yaw = .05f;
    m_pitch = .8f;
    m_cameraX = 0;
    m_cameraZ = 5;
    m_cameraHeight = 10;
    m_zoom = .56f;

    if (view == 2)
    {
        m_cameraZ = 250;
        m_cameraHeight = 15;
        m_zoom = 2;
    }

    if (view == 3)
    {
        m_cameraZ = -35;
        m_cameraHeight = 25;
        m_zoom = 1.7f;
    }

    if (view == 4)
    {
        m_cameraX = -175;
        m_cameraZ = 100;
        m_cameraHeight = 8;
        m_zoom = 2;
    }

    if (view == 5)
    {
        m_cameraX = -95;
        m_cameraZ = 10;
        m_cameraHeight = 8;
        m_zoom = 1.8f;
    }

    if (view == 6)
    {
        m_cameraX = 185;
        m_cameraHeight = 8;
        m_zoom = 1.3f;
    }

    if (view == 7)
    {
        m_cameraX = -228;
        m_cameraZ = 178;
        m_cameraHeight = 8;
        m_zoom = 2;
    }
}

void PrototypeWorld::FollowPlayer()
{
    if (m_districtPlan)
    {
        DistrictPlanFocus(1);
        return;
    }

    if (m_layoutStudy)
    {
        LayoutFocus(1);
        return;
    }

    m_observing = false;
    m_view = 0;
    m_zoom = m_walkZoom;
    m_cameraX = m_player.x;
    m_cameraZ = m_player.z;
    m_cameraHeight = m_player.y + (m_scaleStudy ? 1.5f : 2.f);
}

void PrototypeWorld::Block(V base, float width, float depth, float height, float angle)
{
    const ActorId actor = m_currentActor ? m_currentActor : (!m_faces.empty() ? m_faces.back().actor : m_actorParent);
    m_obstacles.push_back({base, width, depth, height, angle, true, actor});
}

bool PrototypeWorld::CanStand(V p) const
{
    const Actor *player = m_sceneGraph.Find(m_playerActor);
    const float playerScale = player ? player->WorldTransform().scale : 1.f;
    const float radius = CharacterDimensions::PlayerRadius * playerScale;
    const auto clear = [&](size_t begin, size_t end) {
        for (size_t i = begin; i < end; ++i)
        {
            const auto &obstacle = m_obstacles[i];

            if (!obstacle.enabled)
                continue;

            if (p.y + CharacterDimensions::PlayerHeight * playerScale <= obstacle.base.y ||
                p.y + .35f * playerScale >= obstacle.base.y + obstacle.height)
                continue;

            const float dx = p.x - obstacle.base.x, dz = p.z - obstacle.base.z;
            const float x = dx * std::cos(obstacle.angle) + dz * std::sin(obstacle.angle);
            const float z = -dx * std::sin(obstacle.angle) + dz * std::cos(obstacle.angle);
            const float ox = (std::max)(0.f, std::abs(x) - obstacle.width * .5f);
            const float oz = (std::max)(0.f, std::abs(z) - obstacle.depth * .5f);

            if (ox * ox + oz * oz < radius * radius)
                return false;
        }

        return true;
    };

    if (m_districtWorld)
    {
        // Collision is independent of camera visibility. Only inspect parcels
        // near the requested player position, including boundaries shared by two.
        if (!NpcPlayerClear(m_player, p, radius, CharacterDimensions::PlayerHeight * playerScale))
            return false;

        constexpr float outerWall = CityDistricts::WorldRadius-5.f;
        if (p.x*p.x+p.z*p.z > outerWall*outerWall &&
            !clear(0,m_loadedChunkOrder.empty() ? m_obstacles.size() :
                m_worldChunks[m_loadedChunkOrder.front()].obstacleBegin))
            return false;
        for (size_t index : m_loadedChunkOrder)
        {
            const auto &chunk = m_worldChunks[index];
            if (p.x < chunk.minimum.x - radius || p.x > chunk.maximum.x + radius ||
                p.z < chunk.minimum.z - radius || p.z > chunk.maximum.z + radius)
                continue;

            if (!clear(chunk.obstacleBegin, chunk.obstacleEnd))
                return false;
        }

        return true;
    }

    return clear(0, m_obstacles.size());
}

void PrototypeWorld::MovePlayer(float dx, float dz, bool slide)
{
    // Short steps avoid tunnelling while running; axis fallback slides along walls.
    const int steps = (std::max)(1, static_cast<int>(std::ceil(std::hypot(dx, dz) / .2f)));
    const auto attempt = [&](float x, float z) {
        V next = {m_player.x + x, m_player.y, m_player.z + z};

        if (!Ground(next.x, next.z, next.y) || std::abs(next.y - m_player.y) > 1.6f || !CanStand(next))
            return false;

        if (m_crystalCave)
        {
            if (!m_caveFollowCount)
                m_caveFollowTrail[m_caveFollowCount++] = m_player;
            const auto last = m_caveFollowTrail[(m_caveFollowCount - 1) % m_caveFollowTrail.size()];
            const float trailDx = next.x - last.x, trailDz = next.z - last.z;
            if (trailDx*trailDx + trailDz*trailDz >= .64f)
                m_caveFollowTrail[m_caveFollowCount++ % m_caveFollowTrail.size()] = next;
        }
        m_player = next;
        return true;
    };

    for (int i = 0; i < steps; ++i)
        if (!attempt(dx / steps, dz / steps))
        {
            if (!slide)
                break;
            attempt(dx / steps, 0);
            attempt(0, dz / steps);
        }
}

void PrototypeWorld::BuildPlayer()
{
    SyncPlayerActor();
    const ActorId previousActor = m_currentActor;
    m_currentActor = m_playerActor;
    m_capturingPlayer = true;
    const size_t firstFace = m_faces.size();

    // Shared skinned box body, with the old boxes retained as a clip-load fallback.
    const float swing = m_moving ? std::sin(m_stride) * .32f : 0;
    const float bob = !m_renderer.PreparePlayerModel() && m_moving ? std::abs(std::sin(m_stride)) * .08f : 0;
    const auto at = [&](float x, float y, float z) -> V {
        return {m_player.x + x * std::cos(m_facing) + z * std::sin(m_facing), m_player.y + y,
                m_player.z - x * std::sin(m_facing) + z * std::cos(m_facing)};
    };
    const Color skin = {.79f, .56f, .37f, 1}, leather = {.27f, .15f, .11f, 1}, fur = {.58f, .53f, .44f, 1};
    Cylinder({m_player.x, m_player.y + .03f, m_player.z}, .85f, .035f, {.46f, .36f, .19f, 1}, 24);
    const size_t sleepFaceBegin = m_faces.size(); // Keep the ground locator flat.

    if (!m_renderer.PreparePlayerModel())
    {
        for (int side : {-1, 1})
        {
            Box(at(side * .3f, .08f, side * swing), .43f, .62f, .55f, leather, -m_facing);
            Box(at(side * .3f, .58f, side * swing * .5f), .42f, .45f, .65f, skin, -m_facing);
            Box(at(side * .76f, 1.33f + bob, -side * swing), .39f, .43f, 1.0f, skin, -m_facing);
        }

        Box(at(0, 1.1f + bob, 0), 1.05f, .65f, .45f, leather, -m_facing);
        Box(at(0, 1.5f + bob, 0), 1.3f, .72f, .95f, skin, -m_facing);
        Box(at(0, 1.38f + bob, 0), 1.18f, .77f, .18f, fur, -m_facing);
        Box(at(0, 2.46f + bob, 0), .62f, .63f, .65f, skin, -m_facing);
        Box(at(0, 3.03f + bob, -.03f), .71f, .70f, .22f, leather, -m_facing);

        for (int side : {-1, 1})
            Box(at(side * .16f, 2.79f + bob, .33f), .10f, .04f, .09f, Window, -m_facing);
    }
    const size_t equipmentBegin = m_faces.size();

    if (ActorActive(m_playerEquipmentActor) && m_playerStats.WeaponKind() == PlayerStatus::EquipmentKind::Axe &&
        !m_renderer.PreparePlayerEquipment())
    {
        Box(at(.98f, .70f + bob, .2f), .12f, .12f, 1.7f, leather, -m_facing);
        Box(at(1.14f, 1.88f + bob, .2f), .63f, .20f, .54f, {.64f, .68f, .69f, 1}, -m_facing);
    }

    const bool holdingBow = ActorActive(m_playerEquipmentActor) && m_playerStats.WeaponKind() == PlayerStatus::EquipmentKind::Bow;
    const bool importedBow = holdingBow && !m_renderer.CombatMesh(CombatModels::HuntingBow).empty();
    if (holdingBow && !importedBow)
    {
        const Color wood{.47f, .28f, .12f, 1}, cord{.87f, .81f, .69f, 1};
        const V knots[] = {at(.87f,.85f+bob,.43f), at(.87f,1.10f+bob,.24f), at(.87f,1.48f+bob,.19f),
                           at(.87f,1.86f+bob,.24f), at(.87f,2.11f+bob,.43f)};
        for (size_t i = 1; i < std::size(knots); ++i)
        {
            V start = knots[i - 1], end = knots[i];
            V outerStart = start, outerEnd = end;
            outerStart.x += .075f * std::cos(m_facing);
            outerStart.z -= .075f * std::sin(m_facing);
            outerEnd.x += .075f * std::cos(m_facing);
            outerEnd.z -= .075f * std::sin(m_facing);
            Quad(start, outerStart, outerEnd, end, wood, false);
            Quad(end, outerEnd, outerStart, start, wood, false);
        }
        Quad(knots[0], knots[4], at(.885f,2.11f+bob,.43f), at(.885f,.85f+bob,.43f), cord, false);
    }

    for (size_t i = equipmentBegin; i < m_faces.size(); ++i)
        for (V &point : m_faces[i].vertices)
        {
            const float dx = point.x-m_player.x, dz = point.z-m_player.z;
            const auto local = m_renderer.PlayerEquipmentPoint(
                (dx*std::cos(m_facing)-dz*std::sin(m_facing))/3.25f,
                (point.y-m_player.y-bob)/3.25f,
                (dx*std::sin(m_facing)+dz*std::cos(m_facing))/3.25f,
                m_stride, m_playerWalkBlend, m_playerRunBlend, PlayerAttack::Elapsed(m_playerAttackTime), m_playerMoveAngle);
            point = at(local[0]*3.25f, local[1]*3.25f+bob, local[2]*3.25f);
        }

    // Legacy body and equipment were authored at 3.25 m in every scene.
    {
        const float scale = CharacterDimensions::PlayerHeight / 3.25f;

        for (size_t i = firstFace; i < m_faces.size(); ++i)
            for (V &p : m_faces[i].vertices)
                p = {m_player.x + (p.x - m_player.x) * scale, m_player.y + (p.y - m_player.y) * scale,
                     m_player.z + (p.z - m_player.z) * scale};
    }

    const float actorScale = m_sceneGraph.Find(m_playerActor)->WorldTransform().scale;

    if (actorScale != 1.f)
        for (size_t i = firstFace; i < m_faces.size(); ++i)
            for (V &p : m_faces[i].vertices)
                p = {m_player.x + (p.x - m_player.x) * actorScale, m_player.y + (p.y - m_player.y) * actorScale,
                     m_player.z + (p.z - m_player.z) * actorScale};
    if (importedBow)
    {
        const bool shooting = m_crystalCave && m_caveBowShot.motionUntil > m_essenceTime &&
            m_renderer.BowMotionReady() && m_playerAttackTime <= 0.f;
        const float elapsed = shooting ? 10.f/30.f-(m_caveBowShot.motionUntil-m_essenceTime) : -1.f;
        const auto grip = m_renderer.PlayerBowGrip(m_stride,m_playerWalkBlend,m_playerRunBlend,elapsed,m_playerMoveAngle);
        const float yaw = m_facing-(shooting ? .803783f : 0.f), c = std::cos(yaw), s = std::sin(yaw);
        const float height = CharacterDimensions::PlayerHeight*actorScale;
        const V origin{m_player.x+(grip[0]*c+grip[2]*s)*height,m_player.y+grip[1]*height,
            m_player.z+(grip[2]*c-grip[0]*s)*height};
        if (!shooting || elapsed > .048f || !BuildCombatProp(CombatModels::HuntingBowDrawn,origin,m_facing,actorScale))
            BuildCombatProp(CombatModels::HuntingBow,origin,m_facing,actorScale);
    }
    if (m_crystalCave)
    {
        // The clip-load fallback uses the same recline as the GPU skin/sockets.
        if (m_playerSleepBlend > 0)
        {
            const auto root = PlayerSleep::Root(m_playerSleepBlend);
            const float height = CharacterDimensions::PlayerHeight * actorScale;
            const float c = std::cos(m_facing), s = std::sin(m_facing);
            for (size_t i = sleepFaceBegin; i < m_faces.size(); ++i)
                for (V &p : m_faces[i].vertices)
                {
                    const float dx = (p.x-m_player.x)/height, dz = (p.z-m_player.z)/height;
                    const float x = dx*c-dz*s, y = (p.y-m_player.y)/height, z = dx*s+dz*c;
                    const float py = root[5]*y + root[9]*z + root[13];
                    const float pz = root[6]*y + root[10]*z + root[14];
                    p = {m_player.x+(x*c+pz*s)*height, m_player.y+py*height,
                         m_player.z+(-x*s+pz*c)*height};
                }
        }
        // Rebuilt each frame: sample the same light field as the cave without
        // accumulating tint or changing the player's city appearance.
        const float light = (std::max)(m_caveLayout.Illumination(m_player.x, m_player.z), TorchIllumination(m_player.x, m_player.z));
        const float ambient = 1 - m_caveLayout.Darkness(m_player.x, m_player.z);
        const float brightness = (.055f * ambient + .85f * light) * 3.96f;
        const float opacity = EssencePlayerOpacity();

        for (size_t i = firstFace; i < m_faces.size(); ++i)
        {
            Color &color = m_faces[i].color;
            color.r *= brightness * .82f;
            color.g *= brightness * .95f;
            color.b *= brightness * 1.08f;
            if (i >= sleepFaceBegin)
                color.a *= opacity;
        }
    }

    m_capturingPlayer = false;
    m_currentActor = previousActor;
}
