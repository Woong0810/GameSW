#include "stdafx.h"
#include "PrototypeWorld.h"
#include "UiAssets.h"
#include <algorithm>
#include <cmath>
#include <random>
#include <utility>

namespace
{
std::mt19937 &SleepRandom()
{
    static std::mt19937 random{std::random_device{}()};
    return random;
}
}

bool PrototypeWorld::SleepKey(unsigned char key)
{
    if (!m_crystalCave) return false;
    if (m_inventory.Stamina().Sleeping())
        return true; // Sleeping players cannot wake, open menus, teleport or return by keyboard input.
    if (key != 'b' || m_inventoryOpen || m_caveMapOpen || m_dialogueNpc || m_transportMenu >= 0)
        return false;
    if (NightSleepKey()) return true;
    BeginPlayerSleep();
    return true;
}

void PrototypeWorld::BeginPlayerSleep()
{
    if (!m_crystalCave || m_observing || m_npcPaused || m_cavePlayerHp <= 0 || !ActorActive(m_playerActor) ||
        m_playerSleepBlend > .05f || m_playerAttackTime > 0 || m_playerHitTime > 0 ||
        m_playerKnockbackTime > 0 || m_shieldResponseTime > 0 || CavePlayerActionBlocked())
    {
        m_systemMessages.Push(L"[수면] 미궁에서 생존한 플레이어가 공격·피격 동작을 마친 뒤 잘 수 있습니다.", SystemMessageKind::Status);
        return;
    }
    if (m_caveInvulnerability > 0)
    {
        m_systemMessages.Push(L"[수면] 피격 무적이 끝난 뒤 잠들 수 있습니다.", SystemMessageKind::Status);
        return;
    }
    if (SleepThreatAt(m_player))
    {
        m_systemMessages.Push(L"[수면] 적의 시야 안이거나 추적·공격을 받고 있어 잠들 수 없습니다.", SystemMessageKind::Status);
        return;
    }
    if (!m_inventory.BeginSleep()) return;
    m_sleepAmbush.Begin(std::uniform_int_distribution<int>(0, 99)(SleepRandom()),
                       std::uniform_real_distribution<double>(0., 1.)(SleepRandom()));
    CancelPlayerAttack();
    m_moving = false;
    m_playerWalkBlend = m_playerRunBlend = 0;
    m_systemMessages.Push(L"[수면] 몬스터 피격 또는 2시간 후 기상 · 직접 기상 불가 · 추가 습격 80% · 방패 방어 불가.", SystemMessageKind::Status);
}

void PrototypeWorld::WakePlayer(const wchar_t *reason, bool resumeRest)
{
    const int minutes = static_cast<int>(m_inventory.Stamina().SleptMinutes());
    if (!m_inventory.Wake()) return;
    m_sleepAmbush.Cancel(); // Cancel an unspawned event; already spawned monsters remain in the world.
    if (m_night.rest && m_night.phase==NightCompanion::Phase::PlayerSleep)
    {
        if (resumeRest)
        { m_night.phase=NightCompanion::Phase::Threat; m_nightThreat=true; m_night.safeSeconds=0; }
        else StopNightRest(L"플레이어가 잠에서 깨어 공동 휴식을 중단했습니다.");
    }
    m_systemMessages.Push(L"[수면 종료] " + std::to_wstring(minutes) + L"게임분 수면 · " + reason, SystemMessageKind::Status);
}

void PrototypeWorld::UpdateSleepAmbush()
{
    const bool shared=m_night.identity && m_night.ambushRolled;
    const double slept = m_inventory.Stamina().SleptMinutes();
    if (!m_crystalCave || m_observing || m_npcPaused ||
        (shared ? (!m_night.ambushPending || m_gameMinutes<m_night.ambushDue || m_gameMinutes<m_night.ambushRetry) :
            (!m_inventory.Stamina().Sleeping() || !m_sleepAmbush.Ready(slept))) || m_cavePlayerHp<=0) return;
    // Do not roll again on failure: retry placement at most once per 10 game minutes.
    m_sleepAmbush.Retry(slept);
    if (shared) m_night.ambushRetry=m_gameMinutes+10.;
    size_t slot = m_caveMonsters.size(), raiders = 0;
    for (size_t i = 0; i < m_caveMonsters.size(); ++i)
    {
        const auto &monster = m_caveMonsters[i];
        if (!monster.sleepRaider) continue;
        ++raiders;
        const bool dust = monster.deathDustToken &&
            m_caveDeathDust[monster.deathDustSlot].token == monster.deathDustToken &&
            m_caveDeathDust[monster.deathDustSlot].remaining > 0;
        if (slot == m_caveMonsters.size() && PlayerSleep::CanReuse(monster.hp <= 0, dust)) slot = i;
    }
    if (slot == m_caveMonsters.size() && raiders >= PlayerSleep::RaiderCapacity) return;

    V spawn{};
    bool found = false;
    const float start = std::uniform_real_distribution<float>(0.f, 6.2831853f)(SleepRandom());
    for (int trial = 0; trial < PlayerSleep::PlacementTrials; ++trial)
    {
        const float angle = start + trial * 2.399963f;
        const float radius = 8.f + static_cast<float>(trial % 7);
        spawn = {m_player.x + std::cos(angle) * radius, .04f, m_player.z + std::sin(angle) * radius};
        if (CaveExplorerNearby(spawn,CavePopulation::WaitingNoSpawnRadius)) continue;
        if (!m_caveLayout.Walkable(spawn.x, spawn.z, 1.25f) || !m_caveLayout.ClearWalk(
            {spawn.x, spawn.z}, {m_player.x, m_player.z}, 1.25f)) continue;
        const bool occupied = std::any_of(m_caveMonsters.begin(), m_caveMonsters.end(), [&](const CaveMonster &other) {
            return other.hp > 0 && std::hypot(other.position.x-spawn.x, other.position.z-spawn.z) < 2.f;
        });
        if (!occupied) { found = true; break; }
    }
    if (!found) return; // Never spawn in a wall, through a sealed room, or on top of another actor.
    CaveMonster monster;
    monster.spawn.id = 0x80000000u | (++m_sleepSpawnSerial);
    monster.spawn.groupId = monster.spawn.id;
    monster.spawn.position = {spawn.x, spawn.z};
    monster.spawn.monster = m_caveFloor == CaveFloor::SecondFloor ?
        CrystalCaveLayout::SecondFloorMonster(CrystalCaveLayout::SecondFloorRegion({spawn.x,spawn.z})) :
        CrystalCaveLayout::BiomeMonster(m_player.x, m_player.z, std::uniform_int_distribution<uint32_t>(0, 3)(SleepRandom()));
    monster.stats = MonsterStatus::ForFloor(monster.spawn.monster,m_caveFloor == CaveFloor::SecondFloor,monster.spawn.grade);
    monster.hp = monster.stats.MaxHp();
    monster.position = spawn;
    monster.target = m_player;
    monster.heading = std::atan2(-(m_player.x-spawn.x), m_player.z-spawn.z);
    monster.state = CaveMonster::State::Chase;
    monster.memory = 30.f;
    monster.active = monster.sleepRaider = true;
    monster.groupBegin = slot;
    monster.groupEnd = slot + 1;
    if (slot < m_caveMonsters.size())
    {
        monster.actor = m_caveMonsters[slot].actor;
        monster.sleepTrap = m_caveMonsters[slot].sleepTrap;
        if (monster.sleepTrap < m_caveTraps.size()) m_caveTraps[monster.sleepTrap].triggered = true;
        m_caveMonsters[slot] = std::move(monster);
    }
    else
    {
        m_caveMonsters.push_back(std::move(monster));
    }
    auto &raider = m_caveMonsters[slot];
    if (!m_caveLayout.Settings().secondFloor && raider.spawn.monster == CrystalCaveLayout::Monster::Goblin)
        raider.sleepTrap = AddCaveTrap(slot, raider.sleepTrap);
    m_sleepAmbush.Cancel();
    if (shared) m_night.ambushPending=false;
    // Spawn is not a hit: the ordinary movement, wind-up and damage rules must still run.
    m_systemMessages.Push(L"[수면] 어둠 속에서 무언가 다가오는 소리가 들립니다.", SystemMessageKind::Status);
}

void PrototypeWorld::ApplyPlayerAilments(const CaveMonster &monster)
{
    using Kind = PlayerAilments::Kind;
    using Stat = PlayerStatus::Stat;
    const auto type = monster.spawn.monster;
    const auto power = Essence::MonsterKind(type,monster.visual);
    const bool claw = power == Essence::Kind::Ghoul || power == Essence::Kind::SaberTiger;
    if (m_cavePlayerHp <= 0 || (!claw && type != CrystalCaveLayout::Monster::Goblin && type != CrystalCaveLayout::Monster::BladeWolf))
        return;
    const PlayerAilments::Resistance resistance{m_playerStats.Value(Stat::PhysicalResistance),
        m_playerStats.Value(Stat::NaturalRecovery), m_playerStats.Value(Stat::PoisonResistance)};
    static std::mt19937 random(std::random_device{}());
    std::uniform_real_distribution<float> roll(0.f, 1.f);
    for (const auto kind : {Kind::Bleeding, Kind::ParalyticPoison})
    {
        if (kind == Kind::ParalyticPoison && type != CrystalCaveLayout::Monster::Goblin) continue;
        const bool wasActive = m_inventory.Ailments().Active(kind);
        const bool sand = kind == Kind::ParalyticPoison && HasEssence(Essence::Kind::Sandman);
        float chanceRoll = roll(random);
        if (kind == Kind::Bleeding && claw)
            chanceRoll = monster.essenceCasting ? 0.f : chanceRoll * (100.f * PlayerAilments::BaseChance / Essence::BleedChance);
        const bool applied = m_inventory.InflictAilment(kind, resistance, chanceRoll, sand ? .8f : 1.f);
        if (applied && sand && !wasActive)
            m_systemMessages.Push(L"[정수·패시브] 모래의 몸 · 이동 둔화 지속시간 20% 감소.");
        if (applied && !wasActive)
            m_systemMessages.Push(kind == Kind::Bleeding ? L"[출혈] 지속 피해 · 붕대로 지혈하세요." :
                L"[마비독] 이동·공격 속도 감소 · 약초로 치료하세요.", SystemMessageKind::Status);
    }
}

void PrototypeWorld::ToggleDebugInvulnerability()
{
    m_debugInvulnerable = !m_debugInvulnerable;
    m_systemMessages.Push(m_debugInvulnerable ? L"[디버그] 플레이어 무적 켬 · 포만감·기력 고정" : L"[디버그] 플레이어 무적 끔",
                          SystemMessageKind::Status);
}

void PrototypeWorld::UpdatePlayerAilments(float dt)
{
    const int before = m_cavePlayerHp;
    if (HasEssence(Essence::Kind::Deathfiend))
        m_inventory.LimitAilment(PlayerAilments::Kind::Bleeding, 3.);
    int simulatedHp = m_cavePlayerHp;
    m_inventory.AdvanceAilments(dt, m_crystalCave && !m_observing && !m_npcPaused && ActorActive(m_playerActor),
        m_debugInvulnerable ? simulatedHp : m_cavePlayerHp, m_playerStats.MaxHp());
    if (m_cavePlayerHp < before)
    {
        auto &recovery = EssenceEffects(Essence::Kind::Deathfiend);
        recovery.lastHurt = m_essenceTime;
        recovery.healing = 0;
        if (m_cavePlayerBreakOnDamage)
        {
            m_cavePlayerDisabledUntil = 0;
            m_cavePlayerBreakOnDamage = false;
        }
        if (m_cavePlayerHp<=0) WakePlayer(L"출혈로 사망했습니다.");
        m_playerLastDamage = before - m_cavePlayerHp;
        m_playerDamageNumberTime = PlayerHitReaction::NumberDuration;
        m_playerDamagePosition = {m_player.x, m_player.y + CharacterDimensions::PlayerHeight + .3f, m_player.z};
    }
    if (before > 0 && m_cavePlayerHp <= 0)
    {
        CancelPlayerAttack();
        m_inventoryOpen = m_caveMapOpen = false;
        m_playerWalkBlend = m_playerRunBlend = 0;
        m_systemMessages.Push(L"[사망] 출혈로 쓰러졌습니다.", SystemMessageKind::Status);
    }
}

void PrototypeWorld::StartPlayerHitResponse(const CaveMonster &monster, int damage)
{
    if (m_dialogueNpc) CloseNpcDialogue();
    if (m_cavePlayerHp<=0) WakePlayer(L"습격으로 사망했습니다.", true);
    if (m_cavePlayerBreakOnDamage)
    {
        m_cavePlayerDisabledUntil = 0;
        m_cavePlayerBreakOnDamage = false;
    }
    auto &center = EssenceEffects(Essence::Kind::Megalith);
    const bool braced = HasEssence(Essence::Kind::Megalith) && center.braced;
    if (braced)
    {
        center.braced = false;
        center.stationarySince = m_essenceTime;
        m_systemMessages.Push(L"[정수·패시브] 고정된 중심 · 경직 저항.");
    }
    const float dx = m_player.x - monster.position.x, dz = m_player.z - monster.position.z;
    const float length = std::hypot(dx, dz);
    m_playerHitDirection = {length > .001f ? dx / length : -std::sin(monster.heading), 0,
                            length > .001f ? dz / length : std::cos(monster.heading)};
    m_playerHitTime = PlayerHitReaction::RecoilDuration;
    m_playerKnockbackTime = braced ? 0.f : PlayerHitReaction::KnockbackDuration;
    m_playerKnockbackScale = 1.f;
    m_playerDamageNumberTime = PlayerHitReaction::NumberDuration;
    m_playerLastDamage = damage;
    const auto *actor = m_sceneGraph.Find(m_playerActor);
    const float scale = actor ? actor->WorldTransform().scale : 1.f;
    m_playerDamagePosition = {m_player.x, m_player.y + CharacterDimensions::PlayerHeight * scale + .3f, m_player.z};
    m_caveInvulnerability = PlayerHitReaction::Invulnerability;
    m_moving = false;

    // Non-lethal hits keep the attack ID, animation time and per-target hit IDs.
    if (m_cavePlayerHp <= 0)
    {
        CancelPlayerAttack();
        m_playerWalkBlend = m_playerRunBlend = 0;
        m_inventoryOpen = m_caveMapOpen = false;
        m_systemMessages.Push(L"[사망] 몬스터의 공격으로 쓰러졌습니다.", SystemMessageKind::Status);
    }
}

void PrototypeWorld::UpdatePlayerHitResponse(float dt)
{
    m_playerKnockbackThisFrame = false;
    if (!m_crystalCave)
        return;
    // Age before accepting this frame's hits; a long frame still displays a new hit.
    m_playerHitTime = HitFeedback::Advance(m_playerHitTime, dt);
    m_playerDamageNumberTime = HitFeedback::Advance(m_playerDamageNumberTime, dt);
    m_shieldResponseTime = HitFeedback::Advance(m_shieldResponseTime, dt);
    m_caveInvulnerability = HitFeedback::Advance(m_caveInvulnerability, dt);
    if (m_observing || !ActorActive(m_playerActor))
    {
        m_playerKnockbackTime = 0;
        return;
    }
    if (m_playerKnockbackTime <= 0)
        return;

    m_playerKnockbackThisFrame = true;
    const bool rebaseAttack = m_playerAttackTime > 0 && m_playerAttackPathReady && PlayerAttackTransformCurrent();
    const float before = m_playerKnockbackTime;
    m_playerKnockbackTime = HitFeedback::Advance(before, dt);
    const auto *actor = m_sceneGraph.Find(m_playerActor);
    const float scale = actor ? actor->WorldTransform().scale : 1.f;
    const float distance = PlayerHitReaction::KnockbackDistance * scale * m_playerKnockbackScale *
        (PlayerHitReaction::KnockbackProgress(m_playerKnockbackTime) - PlayerHitReaction::KnockbackProgress(before));
    const V origin = m_player;
    const int steps = (std::max)(1, static_cast<int>(std::ceil(distance / PlayerHitReaction::KnockbackStep)));
    for (int step = 0; step < steps; ++step)
    {
        const V previous = m_player;
        // Same grounded body collision as normal movement, in at most 5 cm increments.
        MovePlayer(m_playerHitDirection.x * distance / steps, m_playerHitDirection.z * distance / steps);
        if (std::hypot(m_player.x - previous.x, m_player.z - previous.z) < .00001f)
        {
            m_playerKnockbackTime = 0;
            break;
        }
    }
    if (m_player.x != origin.x || m_player.z != origin.z)
    {
        SyncPlayerActor();
        if (rebaseAttack)
            BuildPlayerAttackPath(); // Same swing, freshly wall-clipped from the displaced body.
    }
}

void PrototypeWorld::ClearPlayerHitResponse()
{
    m_playerHitDirection = m_playerDamagePosition = {};
    m_playerHitTime = m_playerKnockbackTime = m_playerDamageNumberTime = 0;
    m_playerLastDamage = 0;
    m_playerKnockbackThisFrame = false;
    m_caveInvulnerability = 0;
    m_playerKnockbackScale = 1.f;
    m_shieldResponseTime = 0;
}

void PrototypeWorld::DrawPlayerHitHud()
{
    if (!m_crystalCave || m_inventoryOpen || m_caveMapOpen)
        return;
    const float w = static_cast<float>(m_renderer.Width()), h = static_cast<float>(m_renderer.Height());
    if (m_showHud)
    {
        const float offset = CaveHudOffset();
        const float width = (std::min)(280.f, w - 72.f);
        const float maximum = static_cast<float>(m_playerStats.MaxHp());
        const float current = (std::clamp)(m_cavePlayerHp / maximum, 0.f, 1.f);
        const float recent = m_playerDamageNumberTime > 0 ?
            (std::clamp)((m_cavePlayerHp + m_playerLastDamage) / maximum, current, 1.f) : current;
        UiAssets::Draw(m_renderer,UiAssets::Asset::ui_hud_status_panel,24,CaveHud::PanelY+offset,(std::min)(520.f,w-48.f),CaveHud::PanelHeight);
        UiAssets::Bar(m_renderer,UiAssets::Asset::ui_bar_fill_hp,36,CaveHud::HpY+offset,width,14,current,1,{1,1,1,1},recent);
        const float satiety = static_cast<float>(m_inventory.Survival().Satiety());
        const bool hungry = satiety <= 30;
        m_renderer.Text(36 + width + 10, CaveHud::HpY+offset-3, L"HP " + std::to_wstring(m_cavePlayerHp) + L"/" +
            std::to_wstring(m_playerStats.MaxHp()), {.9f,.8f,.8f,1}, 13, 160);
        const auto &stamina = m_inventory.Stamina();
        const int staminaMaximum = m_playerStats.MaxStamina();
        const bool exhausted = !stamina.CanMove(staminaMaximum);
        UiAssets::Bar(m_renderer,UiAssets::Asset::ui_bar_fill_stamina,36,CaveHud::StaminaY+offset,width,14,
                      static_cast<float>(stamina.Ratio(staminaMaximum)),1,exhausted ? Color{1,.65f,.55f,1} : Color{1,1,1,1});
        m_renderer.Text(36 + width + 10,CaveHud::StaminaY+offset-3,L"기력 " + std::to_wstring(static_cast<int>(stamina.Current(staminaMaximum))) +
            L"/" + std::to_wstring(staminaMaximum) + (stamina.Sleeping() ? L" · 수면" : exhausted ? L" · 탈진" : L""),{.75f,.85f,.95f,1},13,180);
        UiAssets::Bar(m_renderer,UiAssets::Asset::ui_bar_fill_satiety,36,CaveHud::SatietyY+offset,width,14,satiety/100.f,
                      1,hungry ? Color{1,.84f,.7f,1} : Color{1,1,1,1});
        m_renderer.Text(36 + width + 10, CaveHud::SatietyY+offset-3, L"포만감 " + std::to_wstring(static_cast<int>(std::ceil(satiety))) +
            L"/100", {.9f,.8f,.55f,1}, 13, 180);
        const int soulMaximum = m_playerStats.MaxSoul();
        const float soul = CurrentSoul();
        const float soulRatio = soulMaximum > 0 ? soul / static_cast<float>(soulMaximum) : 0.f;
        UiAssets::Bar(m_renderer,UiAssets::Asset::ui_bar_fill_durability,36,CaveHud::SoulY+offset,width,14,
                      soulRatio,1,{.66f,.79f,1.f,1});
        m_renderer.Text(36 + width + 10, CaveHud::SoulY+offset-3, L"영혼력 " + std::to_wstring(static_cast<int>(soul)) +
            L"/" + std::to_wstring(soulMaximum), {.71f,.84f,1.f,1}, 13, 180);
        DrawUiStatusIcons(HudStatusX,HudStatusY+offset,HudStatusSize);
        UiAssets::Draw(m_renderer,UiAssets::GoodIcon(TownGoods::Id::MagicTorch,m_inventory.TorchLit()),
                       36,CaveHud::TorchY+offset,20,20);
        m_renderer.Text(62, CaveHud::TorchY+offset+3, std::wstring(L"횃불 ") + (m_inventory.TorchLit() ? L"켬" : L"끔 · Tab에서 켜기") +
            L" · 잔여 " + std::to_wstring(static_cast<int>(std::ceil(m_inventory.TorchFuelMinutes()))) + L"게임 분",
            {.85f,.76f,.49f,1}, 13, (std::min)(470.f,w-86.f));
        if (stamina.Sleeping())
        {
            const int minutes = static_cast<int>(stamina.SleptMinutes());
            UiAssets::Draw(m_renderer,UiAssets::Asset::ui_notification_banner,24,CaveHud::SleepY+offset,(std::min)(520.f,w-48.f),86);
            m_renderer.Text(36,CaveHud::SleepY+offset+8,L"수면 중 · " + std::to_wstring(minutes/60) + L"시간 " +
                std::to_wstring(minutes%60) + L"분 · 시간 10배",{.82f,.9f,1,1},14,(std::min)(490.f,w-72.f));
            m_renderer.Text(36,CaveHud::SleepY+offset+34,
                m_night.rest ? L"직접 기상 불가 · 동료 경보 또는 2시간 후 기상"
                             : L"직접 기상 불가 · 몬스터 피격 또는 2시간 후 기상",
                {.82f,.9f,1,1},12,(std::min)(490.f,w-72.f));
            m_renderer.Text(36,CaveHud::SleepY+offset+58,L"NPC 수면 기습 적중 시 즉사 · 포만감·출혈 계속 진행",
                {1,.72f,.5f,1},12,(std::min)(490.f,w-72.f));
        }
    }
    if (m_playerDamageNumberTime > 0)
    {
        const float age = PlayerHitReaction::NumberDuration - m_playerDamageNumberTime;
        const Point p = Project(m_playerDamagePosition);
        const float fade = (std::min)(1.f, m_playerDamageNumberTime / .22f);
        if (p.x > 0 && p.x < w && p.y > 0 && p.y < h)
            m_renderer.Text(p.x + 38, p.y - 15 - age * 38,
                            L"-" + std::to_wstring(m_playerLastDamage), {1.f, .36f, .29f, fade}, 19, 100);
    }
    const float flash = PlayerHitReaction::Flash(m_playerHitTime);
    if (flash > 0)
    {
        const Color red{.65f, .05f, .035f, flash * .18f};
        m_renderer.Rect(0, 0, w, 8, red);
        m_renderer.Rect(0, h - 8, w, 8, red);
        m_renderer.Rect(0, 8, 8, h - 16, red);
        m_renderer.Rect(w - 8, 8, 8, h - 16, red);
    }
    if (m_cavePlayerHp <= 0)
    {
        const float width = (std::min)(360.f, w - 40.f), left = (w - width) * .5f;
        m_renderer.Rect(left, h * .36f, width, 82, {.08f, .025f, .025f, .92f});
        m_renderer.Text(left + 20, h * .36f + 12, L"사망", {.95f, .35f, .28f, 1}, 26, width - 40);
        m_renderer.Text(left + 20, h * .36f + 48, L"게임 오버", {.9f, .86f, .8f, 1}, 16, width - 40);
    }
}
