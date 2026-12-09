#include "stdafx.h"
#include "PrototypeWorld.h"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <utility>

namespace
{
using Essence::Kind;

Color EssenceColor(Kind kind)
{
    switch (kind)
    {
    case Kind::Goblin: return {.53f, 1.f, .24f, 1.f};
    case Kind::Gnome: return {.47f, .84f, 1.f, 1.f};
    case Kind::Ghoul: return {.88f, .57f, 1.f, 1.f};
    case Kind::BladeWolf: return {1.f, .82f, .28f, 1.f};
    default: return Essence::For(kind).grade == 8 ? Color{.61f, .83f, 1.f, 1.f} : Color{.91f, .96f, .82f, 1.f};
    }
}
}

size_t PrototypeWorld::AbsorbedEssenceCount() const
{
    return static_cast<size_t>(std::count_if(m_absorbedEssences.begin(), m_absorbedEssences.end(),
        [](const auto *essence) { return essence != nullptr; }));
}

size_t PrototypeWorld::EssenceCapacity() const
{
    return PlayerProgression::Level(m_playerExperience);
}

void PrototypeWorld::ApplyEssenceStats()
{
    std::array<float, static_cast<size_t>(PlayerStatus::Stat::Count)> totals{};
    for (const auto *essence : m_absorbedEssences)
        if (essence)
            for (const auto &modifier : essence->modifiers)
                totals[static_cast<size_t>(modifier.stat)] += static_cast<float>(modifier.amount);
    for (size_t i = 0; i < totals.size(); ++i)
        m_playerStats.SetContribution(static_cast<PlayerStatus::Stat>(i), PlayerStatus::Source::Essence, totals[i]);
}

void PrototypeWorld::SetEssence(size_t slot, const Essence::Definition *essence)
{
    const int previousStaminaMaximum = m_debugInvulnerable ? m_playerStats.MaxStamina() : 0;
    m_inspectedEssence = 0;
    if (const auto *old = m_absorbedEssences[slot])
    {
        EssenceEffects(old->kind) = {};
        if (old->kind == Kind::Gnome)
            m_essenceCamouflaged = false;
        if (old->kind == m_essenceDashKind)
            m_essenceDashRemaining = 0;
        if (old->kind == Kind::BladeWolf)
        {
            m_essenceTracks = {};
            m_essenceTrackCursor = 0;
        }
        if (old->kind == Kind::Goblin)
        {
            m_essenceTrap.reset();
            m_triggeredEssenceTrapUntil = 0;
            if (m_inactiveCaveFloor)
                m_inactiveCaveFloor->essenceTrap.reset();
        }
    }
    m_absorbedEssences[slot] = essence;
    if (essence)
        EssenceEffects(essence->kind).lastHurt = m_essenceTime;
    ApplyEssenceStats();
    if (m_debugInvulnerable)
        m_inventory.PreserveCurrentStamina(previousStaminaMaximum, m_playerStats.MaxStamina());
    m_cavePlayerHp = (std::min)(m_cavePlayerHp, m_playerStats.MaxHp());
}

void PrototypeWorld::DebugRemoveEssence()
{
    if ((!m_districtWorld && !m_crystalCave) || m_observing || m_caveMapOpen || m_cityMapOpen ||
        m_dialogueNpc || m_townService != TownService::None || m_exchangeOpen || m_transportMenu >= 0 ||
        m_townMealTime > 0 || (m_crystalCave && (m_cavePlayerHp <= 0 || m_playerSleepBlend > .05f)))
        return;

    const auto last = std::find_if(m_absorbedEssences.rbegin(), m_absorbedEssences.rend(),
        [](const auto *essence) { return essence != nullptr; });
    if (last == m_absorbedEssences.rend())
    {
        m_systemMessages.Push(L"[디버그] 흡수한 정수가 없습니다.");
        return;
    }
    const std::wstring name = (*last)->name;
    SetEssence(static_cast<size_t>(last.base() - m_absorbedEssences.begin() - 1), nullptr);
    m_systemMessages.Push(L"[디버그] " + name + L" 정수를 삭제했습니다.");
}

void PrototypeWorld::ResetCaveEssence()
{
    m_groundEssences.clear();
    m_essenceTracks = {};
    m_essenceTrackCursor = 0;
    m_groundEssenceId = m_inspectedEssence = 0;
    m_essenceTime = m_camouflageStarted = m_essenceDashRemaining = 0;
    m_essenceDashKind = Kind::Count;
    m_essenceCamouflaged = false;
    m_essenceStealthNoticeAt = 0;
    m_essenceTrap.reset();
    m_triggeredEssenceTrapUntil = 0;
    ResetCaveEssenceEffects();
    m_cavePlayerDisabledUntil = 0;
    m_cavePlayerSilencedUntil = 0;
    m_cavePlayerBreakOnDamage = false;
}

void PrototypeWorld::DropCaveEssence(const CaveMonster &monster)
{
    const uint64_t life = (static_cast<uint64_t>(monster.spawn.id) << 32) | monster.generation;
    const auto expedition = static_cast<uint64_t>(m_caveStartedAt);
    const auto kind = Essence::MonsterKind(monster.spawn.monster, monster.visual);
    if (Essence::RollPercent(life ^ (expedition * 0x9e3779b97f4a7c15ULL)) >= Essence::DropPercent(kind))
        return;
    m_groundEssences.push_back({monster.position, kind, ++m_groundEssenceId,
        m_essenceTime + Essence::GroundLifetimeSeconds});
}

const PrototypeWorld::GroundEssence *PrototypeWorld::NearbyCaveEssence() const
{
    const GroundEssence *nearest = nullptr;
    float best = Essence::PickupRange;
    for (const auto &drop : m_groundEssences)
    {
        const float distance = std::hypot(drop.position.x - m_player.x, drop.position.z - m_player.z);
        const bool inspected = drop.id == m_inspectedEssence;
        if (drop.expires <= m_essenceTime || distance > (inspected ? Essence::PickupRange : best) ||
            !m_caveLayout.ClearSight({m_player.x, m_player.z}, {drop.position.x, drop.position.z}))
            continue;
        nearest = &drop;
        best = distance;
        if (inspected)
            return nearest; // Confirm the inspected orb, even if another monster has since died closer.
    }
    return nearest;
}

bool PrototypeWorld::CanUseEssenceControls() const
{
    return m_crystalCave && !m_observing && !m_inventoryOpen && !m_caveMapOpen &&
        !m_dialogueNpc && !m_npcPaused && m_cavePlayerHp > 0 && ActorActive(m_playerActor) && !CavePlayerActionBlocked() &&
        !m_inventory.Stamina().Sleeping() && m_playerSleepBlend <= .05f &&
        m_playerAttackTime <= 0 && m_playerKnockbackTime <= 0 && !m_playerKnockbackThisFrame;
}

bool PrototypeWorld::CanUseEssence() const
{
    return m_essenceDashRemaining <= 0 && CanUseEssenceControls();
}

void PrototypeWorld::InspectCaveEssence()
{
    if (!CanUseEssence())
        return;
    const auto *drop = NearbyCaveEssence();
    if (!drop)
    {
        m_inspectedEssence = 0;
        return;
    }
    const auto &essence = Essence::For(drop->kind);
    const bool duplicate = HasEssence(drop->kind);
    const auto end = m_absorbedEssences.begin() + EssenceCapacity();
    const auto slot = std::find(m_absorbedEssences.begin(), end, nullptr);
    if (drop->id == m_inspectedEssence)
    {
        if (duplicate || slot == end)
        {
            m_systemMessages.Push(duplicate ? L"[정수] 이미 흡수한 종류입니다." :
                L"[정수] 보유 한도가 찼습니다. 레벨을 올리거나 신전에서 정수를 제거하세요.");
            return;
        }
        const auto index = static_cast<size_t>(slot - m_absorbedEssences.begin());
        SetEssence(index, &essence);
        m_groundEssences.erase(m_groundEssences.begin() + (drop - m_groundEssences.data()));
        m_inspectedEssence = 0;
        m_systemMessages.Push(std::wstring(L"[정수] ") + essence.name + L" 정수 흡수 · " + EssenceSlotLabels[index] + L" " + essence.active,
                              SystemMessageKind::Gain);
        return;
    }
    m_inspectedEssence = drop->id;
    m_systemMessages.Push(std::wstring(L"[정수] ") + essence.name + L" · " + std::to_wstring(essence.grade) +
                          L"등급" + Essence::FamilyName(essence.family));
    std::wstring stats;
    int count = 0;
    for (const auto &modifier : essence.modifiers)
    {
        if (!modifier.amount) continue;
        stats += (stats.empty() ? L"" : L" · ") +
            std::wstring(PlayerStatus::Definitions[static_cast<size_t>(modifier.stat)].name) +
            (modifier.amount < 0 ? L" " : L" +") + std::to_wstring(modifier.amount);
        if (++count == 4)
        {
            m_systemMessages.Push(L"[능력치] " + stats);
            stats.clear();
            count = 0;
        }
    }
    if (!stats.empty()) m_systemMessages.Push(L"[능력치] " + stats);
    m_systemMessages.Push(std::wstring(essence.active) + L" · " + essence.activeDescription);
    if (*essence.passive)
        m_systemMessages.Push(std::wstring(essence.passive) + L" · " + essence.passiveDescription);
    m_systemMessages.Push(duplicate ? L"[정수] 이미 흡수한 종류입니다." :
        slot == end ? L"[정수] 보유 한도가 찼습니다." : L"[정수] 흡수하려면 정수 가까이에서 T를 다시 누르세요.");
}

void PrototypeWorld::EndEssenceCamouflage()
{
    if (!m_essenceCamouflaged)
        return;
    m_essenceCamouflaged = false;
    EssenceEffects(Kind::Gnome).readyAt = m_essenceTime +
        (std::min)(Essence::CamouflageDuration, m_essenceTime - m_camouflageStarted);
    m_systemMessages.Push(L"[정수·액티브] 일체화 해제.", SystemMessageKind::Status);
}

bool PrototypeWorld::EssenceHides(V target) const
{
    return m_essenceCamouflaged &&
        std::hypot(target.x - m_player.x, target.z - m_player.z) <= Essence::CamouflageRadius;
}

bool PrototypeWorld::EssenceStealthActive() const
{
    return HasEssence(Kind::Gnome) && !m_moving && !m_essenceCamouflaged;
}

float PrototypeWorld::EssencePlayerOpacity() const
{
    if (!m_crystalCave || m_cavePlayerHp <= 0 || m_inventory.Stamina().Sleeping())
        return 1.f;
    if (m_essenceCamouflaged)
        return Essence::CamouflageOpacity;
    if (ArcherStealthActive())
        return .34f;
    if (HasEssence(Kind::CorruptedGnome) && EssenceEffects(Kind::CorruptedGnome).braced)
        return Essence::StealthOpacity;
    return EssenceStealthActive() ? Essence::StealthOpacity : 1.f;
}

float PrototypeWorld::CurrentSoul() const
{
    return (std::max)(0.f, static_cast<float>(m_playerStats.MaxSoul()) - m_spentSoul);
}

void PrototypeWorld::UseEssenceSkill(size_t slot)
{
    if (!CanUseEssence() || slot >= EssenceCapacity() || !m_absorbedEssences[slot])
        return;
    const auto kind = m_absorbedEssences[slot]->kind;
    auto &effect = EssenceEffects(kind);
    if (m_cavePlayerSilencedUntil > m_essenceTime)
    {
        m_systemMessages.Push(L"[정수] 벤시의 울음에 봉인되어 있습니다.", SystemMessageKind::Status);
        return;
    }
    if (kind == Kind::Gnome && m_essenceCamouflaged)
    {
        EndEssenceCamouflage();
        return;
    }
    if (m_essenceTime < effect.readyAt)
        return;
    const int soulCost = Essence::SoulCost(kind);
    if (!m_debugInvulnerable && CurrentSoul() < static_cast<float>(soulCost))
    {
        m_systemMessages.Push(L"[정수] 영혼력이 부족합니다. 필요 " + std::to_wstring(soulCost) + L".",
            SystemMessageKind::Status);
        return;
    }
    UpdatePlayerAim();
    const V forward{std::sin(m_facing), 0, std::cos(m_facing)};
    std::wstring result;
    switch (kind)
    {
    case Kind::Goblin:
    {
        V position{m_player.x + forward.x * 1.35f, m_player.y, m_player.z + forward.z * 1.35f};
        if (!Ground(position.x, position.z, position.y) ||
            !m_caveLayout.ClearWalk({m_player.x, m_player.z}, {position.x, position.z}, Essence::TrapRadius))
        {
            m_systemMessages.Push(L"[정수] 덫을 놓을 공간이 없습니다.");
            return;
        }
        m_essenceTrap = position;
        effect.readyAt = m_essenceTime + Essence::TrapCooldown;
        ShowEssenceEffect(kind,position,1.15f);
        break;
    }
    case Kind::Gnome:
        m_essenceCamouflaged = true;
        m_camouflageStarted = m_essenceTime;
        ShowEssenceEffect(kind,m_player,Essence::CamouflageRadius,EssenceFx::Wave);
        break;
    case Kind::Ghoul:
    {
        CaveMonster *target = nullptr;
        float best = Essence::ClawRange;
        for (auto &monster : m_caveMonsters)
        {
            if (monster.hp <= 0 || !monster.active)
                continue;
            const float dx = monster.position.x - m_player.x, dz = monster.position.z - m_player.z;
            const float distance = std::hypot(dx, dz);
            if (distance > best || dx * forward.x + dz * forward.z < distance * .5f ||
                !m_caveLayout.ClearSight({m_player.x, m_player.z}, {monster.position.x, monster.position.z}))
                continue;
            target = &monster;
            best = distance;
        }
        if (!target)
        {
            m_systemMessages.Push(L"[정수] 전방 2m 안에 할퀼 몬스터가 없습니다.");
            return;
        }
        auto stats = m_playerStats.Combat();
        stats.weaponPower = 0;
        const float attack = static_cast<float>(stats.AttackPower()) * Essence::ClawAttackScale;
        const int damage = (std::max)(1, static_cast<int>(std::lround(attack -
            (std::max)(0.f, target->stats.physicalResistance))));
        V contact = target->position;
        contact.y += .6f;
        DamageCaveMonster(*target, damage, contact);
        const bool bled = ApplyEssenceBleed(*target);
        ShowEssenceEffect(kind,target->position,1.45f,EssenceFx::Slash,true);
        result = target->hp == 0 ? L"적중 · 처치" : bled ? L"적중 · 출혈 4초" : L"적중 · 기존 출혈 유지";
        effect.readyAt = m_essenceTime + Essence::ClawCooldown;
        break;
    }
    case Kind::BladeWolf:
        if (!m_inventory.Stamina().CanMove(m_playerStats.MaxStamina()))
        {
            m_systemMessages.Push(L"[정수] 기력이 부족해 돌진할 수 없습니다.", SystemMessageKind::Status);
            return;
        }
        if (!m_caveLayout.ClearWalk({m_player.x, m_player.z},
                {m_player.x + forward.x * .2f, m_player.z + forward.z * .2f}, CharacterDimensions::PlayerRadius))
        {
            m_systemMessages.Push(L"[정수] 전방이 막혀 돌진할 수 없습니다.", SystemMessageKind::Status);
            return;
        }
        m_essenceDashDirection = forward;
        m_essenceDashRemaining = Essence::DashDistance;
        m_essenceDashKind = kind;
        effect.readyAt = m_essenceTime + Essence::DashCooldown;
        ShowEssenceEffect(kind,m_player,2.5f,EssenceFx::Slash);
        break;
    default:
        if (!UseFieldEssenceSkill(kind, forward, result))
            return;
        break;
    }
    if (!m_debugInvulnerable)
        m_spentSoul += static_cast<float>(soulCost);
    const auto &skill = Essence::For(kind);
    std::wstring message = std::wstring(L"[정수·액티브] ") + skill.active + L" · " + skill.activeDescription;
    if (!result.empty()) message += L" · " + result;
    m_systemMessages.Push(std::move(message),SystemMessageKind::Status);
}

void PrototypeWorld::AdvanceEssence(float dt)
{
    m_essenceTime += dt;
    if (m_spentSoul > 0.f && !m_debugInvulnerable)
        m_spentSoul = (std::max)(0.f, m_spentSoul - dt / Essence::SoulRecoverySeconds);
    UpdateFieldEssence(dt);
    // Ground lifetime and cooldowns use real simulation seconds at every clock speed.
    m_groundEssences.erase(std::remove_if(m_groundEssences.begin(), m_groundEssences.end(),
        [&](const GroundEssence &drop) { return drop.expires <= m_essenceTime; }), m_groundEssences.end());
    if (m_essenceCamouflaged && (m_essenceTime - m_camouflageStarted >= Essence::CamouflageDuration ||
        m_moving || m_inventory.Stamina().Sleeping() || m_observing || m_playerKnockbackThisFrame))
        EndEssenceCamouflage();
    if (m_inspectedEssence)
    {
        const auto *drop = NearbyCaveEssence();
        if (!drop || drop->id != m_inspectedEssence)
            m_inspectedEssence = 0;
    }
}

void PrototypeWorld::ApplyEssenceOnHit(CaveMonster &monster)
{
    if (m_playerAttackKind == PlayerStatus::EquipmentKind::Shield)
        return;
    ApplyFieldEssenceOnHit(monster);
    if (monster.hp <= 0)
        return;
    if (HasEssence(Kind::Goblin))
    {
        if (ApplyEssencePoison(monster))
            m_systemMessages.Push(std::wstring(L"[정수·패시브] 마비독 · ") +
                CaveMonsterName(monster) + L"에게 3초 적용.", SystemMessageKind::Status);
    }
    if (HasEssence(Kind::Ghoul) && monster.essenceBleedTicks == 0)
    {
        const uint64_t seed = (m_playerAttackId * 0x9e3779b97f4a7c15ULL) ^ monster.spawn.id;
        if (Essence::RollPercent(seed) < Essence::BleedChance && ApplyEssenceBleed(monster))
            m_systemMessages.Push(std::wstring(L"[정수·패시브] 찢긴 상처 · ") +
                CaveMonsterName(monster) + L"에게 출혈 4초 적용.", SystemMessageKind::Status);
    }
}

bool PrototypeWorld::ApplyEssencePoison(CaveMonster &monster)
{
    if (monster.hp > 0 && monster.essencePoison <= 0)
    {
        monster.essencePoison = Essence::PoisonDuration;
        return true;
    }
    return false;
}

bool PrototypeWorld::ApplyEssenceBleed(CaveMonster &monster)
{
    if (monster.hp > 0 && monster.essenceBleedTicks == 0)
    {
        monster.essenceBleedTicks = Essence::BleedTicks;
        monster.essenceBleedTick = 1.f;
        return true;
    }
    return false;
}

void PrototypeWorld::AdvanceMonsterEssence(CaveMonster &monster, float dt)
{
    monster.essencePoison = (std::max)(0.f, monster.essencePoison - dt);
    if (monster.essenceBleedTicks == 0)
        return;
    monster.essenceBleedTick -= dt;
    if (monster.essenceBleedTick > 0)
        return;
    monster.essenceBleedTick += 1.f;
    --monster.essenceBleedTicks;
    --monster.hp;
    OnCaveMonsterDamaged(monster);
    MonsterJudgment::Damage(monster.judgment, 1, monster.stats.MaxHp());
    monster.judgmentDirty = true;
    if (monster.hp == 0)
    {
        m_systemMessages.Push(std::wstring(CaveMonsterName(monster)) + L" 출혈로 처치.");
        FinishCaveMonsterDeath(monster, true);
    }
}

void PrototypeWorld::UpdateMonsterEssenceTrail(CaveMonster &monster, V before)
{
    if (m_essenceTrap && monster.active)
    {
        const V trap = *m_essenceTrap;
        const float dx = monster.position.x - before.x, dz = monster.position.z - before.z;
        const float lengthSquared = dx * dx + dz * dz;
        const float t = lengthSquared > 0 ?
            (std::clamp)(((trap.x - before.x) * dx + (trap.z - before.z) * dz) / lengthSquared, 0.f, 1.f) : 0.f;
        if (std::hypot(trap.x - before.x - dx * t, trap.z - before.z - dz * t) <= Essence::TrapRadius &&
            m_caveLayout.ClearSight({trap.x, trap.z}, {before.x + dx * t, before.z + dz * t}))
        {
            const bool poisoned = ApplyEssencePoison(monster);
            m_essenceTrap.reset();
            m_triggeredEssenceTrap = trap;
            m_triggeredEssenceTrapUntil = m_essenceTime + .48f;
            ShowEssenceEffect(Kind::Goblin,trap,1.6f,EssenceFx::Wave,true);
            m_systemMessages.Push(std::wstring(L"[정수·액티브] 덫 발동 · ") +
                CaveMonsterName(monster) +
                (poisoned ? L"에게 마비독 3초 적용." : L"의 기존 마비독 유지."), SystemMessageKind::Status);
        }
    }
    if (!HasEssence(Kind::BladeWolf) ||
        monster.nextEssenceTrack > m_essenceTime || !monster.moving ||
        std::hypot(monster.position.x - m_player.x, monster.position.z - m_player.z) > Essence::TrackDetailRange)
        return;
    if (monster.nextEssenceTrack > 0 &&
        std::hypot(monster.position.x - monster.essenceTrackPosition.x,
                   monster.position.z - monster.essenceTrackPosition.z) < .3f)
        return;
    monster.nextEssenceTrack = m_essenceTime + Essence::TrackInterval;
    monster.essenceTrackPosition = monster.position;
    m_essenceTracks[m_essenceTrackCursor] = {monster.position, m_essenceTime + Essence::TrackLifetime};
    m_essenceTrackCursor = (m_essenceTrackCursor + 1) % m_essenceTracks.size();
}

void PrototypeWorld::ShowEssenceEffect(Kind kind, V position, float radius, EssenceFx shape, bool impact)
{
    auto &effect = EssenceEffects(kind);
    effect.cues[effect.cueCursor] = {position,m_essenceTime,radius,m_facing,shape,impact};
    effect.cueCursor = (effect.cueCursor + 1) % effect.cues.size();
}

void PrototypeWorld::BuildEssenceCues()
{
    for (const auto *essence : m_absorbedEssences)
        if (essence)
            BuildEssenceCues(essence->kind);
}

void PrototypeWorld::BuildEssenceCues(Kind kind)
{
    for (const auto &cue : EssenceEffects(kind).cues)
    {
        const float age = m_essenceTime - cue.start;
        const float lifetime = kind == Kind::GoblinSwordsman && !cue.impact ? .6f : .85f;
        if (cue.radius <= 0 || age >= lifetime ||
            std::hypot(cue.position.x-m_cameraX,cue.position.z-m_cameraZ) > 55.f) continue;
        const float progress = age / lifetime;
        const float fade = 1.f-progress;
        const bool sand = cue.shape == EssenceFx::Sand, slash = cue.shape == EssenceFx::Slash;
        const bool wave = cue.shape == EssenceFx::Wave;
        Color glow = sand ? Color{1.f,.72f,.33f,1} : EssenceColor(kind);
        glow.a = (cue.impact ? .98f : .84f)*fade;
        const int segments = sand || slash ? 14 : 24;
        const float arc = sand ? 2.094395f : slash ? 2.5f : 6.2831853f;
        const float stepAngle = arc / static_cast<float>(segments);
        const float radius = cue.radius*(.28f + .72f*(1.f-fade*fade));
        const auto point = [&](float angle, float r, float y) -> V {
            return {cue.position.x+std::sin(angle)*r,cue.position.y+y,cue.position.z+std::cos(angle)*r};
        };
        for (int ring = 0; ring < (wave || sand ? 2 : 1); ++ring)
        {
            const float r = radius*(ring == 0 ? 1.f : .72f);
            const float width = sand ? .42f : slash ? .24f : .15f;
            const float y = sand ? .32f+static_cast<float>(ring)*.36f :
                slash ? .9f : .09f+static_cast<float>(ring)*.02f;
            for (int i = 0; i < segments; ++i)
            {
                const float a = cue.heading - arc*.5f + stepAngle*static_cast<float>(i);
                const float b = a + stepAngle;
                Quad(point(a,r,y),point(b,r,y),point(b,r+width,y),point(a,r+width,y),glow,false);
                if (i%2 == 0 && ring == 0)
                {
                    const float rise = (sand ? .9f : 1.2f)*progress+.3f;
                    const float drift = sand ? .16f*std::sin(static_cast<float>(i)+progress*6.f) : 0.f;
                    Quad(point(a+drift,r,y+rise),point(a+.06f+drift,r,y+rise),
                         point(a+.06f+drift,r+.09f,y+rise+.28f),point(a+drift,r+.09f,y+rise+.28f),glow,false);
                }
            }
        }
    }
}

void PrototypeWorld::BuildCaveEssences()
{
    const ActorId previousActor = m_currentActor;
    const bool previousCapture = m_capturingPlayer;
    m_currentActor = m_playerActor;
    m_capturingPlayer = true;
    BuildFieldEssenceEffects();
    BuildEssenceCues();
    if (m_essenceCamouflaged)
    {
        constexpr int sides = 28, bands = 6;
        constexpr float radius = Essence::CamouflageRadius;
        constexpr float rimWidth = .045f;
        const Color shell{.37f, .76f, 1.f, .16f};
        const Color rim{.53f, .85f, 1.f, .65f};
        const float base = m_player.y + .065f;
        std::array<V, sides> lower{}, upper{};
        for (int side = 0; side < sides; ++side)
        {
            const float angle = static_cast<float>(side) * (6.2831853f / sides);
            lower[side] = {m_player.x + radius * std::cos(angle), base, m_player.z + radius * std::sin(angle)};
        }
        for (int side = 0; side < sides; ++side)
        {
            const V a = lower[side], b = lower[(side + 1) % sides];
            const auto inset = [&](V point) -> V {
                return {point.x + (m_player.x - point.x) * (rimWidth / radius), base,
                        point.z + (m_player.z - point.z) * (rimWidth / radius)};
            };
            Tri(a, b, inset(a), rim, false);
            Tri(b, inset(b), inset(a), rim, false);
        }
        for (int band = 1; band <= bands; ++band)
        {
            const float latitude = static_cast<float>(band) * (1.5707963f / bands);
            const float ringRadius = radius * std::cos(latitude), height = base + radius * std::sin(latitude);
            for (int side = 0; side < sides; ++side)
            {
                const float angle = static_cast<float>(side) * (6.2831853f / sides);
                upper[side] = band == bands ? V{m_player.x, height, m_player.z} :
                    V{m_player.x + ringRadius * std::cos(angle), height, m_player.z + ringRadius * std::sin(angle)};
            }
            for (int side = 0; side < sides; ++side)
            {
                const int next = (side + 1) % sides;
                Tri(lower[side], lower[next], upper[side], shell, false);
                if (band != bands)
                    Tri(lower[next], upper[next], upper[side], shell, false);
            }
            lower = upper;
        }
    }
    for (const auto &drop : m_groundEssences)
    {
        if (std::hypot(drop.position.x - m_cameraX, drop.position.z - m_cameraZ) > 40.f)
            continue;
        const Color color = EssenceColor(drop.kind);
        const float phase = m_essenceTime * 2.6f + static_cast<float>(drop.id % 31);
        const float hover = .14f * std::sin(phase);
        const Point screen = Project(drop.position);
        const float margin = Scale() * 2;
        if (screen.x < -margin || screen.x > static_cast<float>(m_renderer.Width()) + margin ||
            screen.y < -margin || screen.y > static_cast<float>(m_renderer.Height()) + margin)
            continue;
        if (PlaceRemaining(RemainingModels::Asset::cave_essence_wisp,
                           {drop.position.x,drop.position.y + hover,drop.position.z},{1,1,1},0,
                           {.85f + .15f*color.r,.85f + .15f*color.g,.85f + .15f*color.b,1},phase))
            continue;
        const auto point = [&](float x, float y) -> V {
            return {drop.position.x + x * m_yawCos, drop.position.y + y + hover,
                    drop.position.z - x * m_yawSin};
        };
        // A rounded core feeds an upward-tapering tail; the wave travels toward increasing Y.
        struct WispKnot { float y, x, width; };
        constexpr WispKnot shape[] = {{.57f, 0, 0}, {.65f, -.01f, .17f}, {.83f, 0, .28f},
            {1.02f, .015f, .24f}, {1.22f, .04f, .17f}, {1.43f, .10f, .10f},
            {1.66f, .19f, .045f}, {1.88f, .28f, 0}};
        std::array<float, std::size(shape)> centers{};
        for (size_t i = 0; i < centers.size(); ++i)
            centers[i] = shape[i].x + .23f * (std::max)(0.f, shape[i].y - .85f) *
                std::sin(phase - shape[i].y * 6.f);
        struct WispLayer { float width, opacity; Color tint; };
        const WispLayer layers[] = {{1.65f, .17f, color}, {1.f, .53f, color},
            {.47f, .8f, {.56f + .44f * color.r, .56f + .44f * color.g, .56f + .44f * color.b, 1.f}}};
        for (const auto &layer : layers)
        {
            const auto edge = [&](size_t i, float side) {
                return point(centers[i] + side * shape[i].width * layer.width, shape[i].y);
            };
            for (size_t i = 1; i < std::size(shape); ++i)
            {
                const auto tail = shape[i - 1], head = shape[i];
                const V a = edge(i - 1, -1.f), b = edge(i - 1, 1.f);
                const V c = edge(i, 1.f), d = edge(i, -1.f);
                Color tint = layer.tint;
                tint.a = layer.opacity * (std::clamp)((1.94f - tail.y) / 1.02f, .12f, 1.f);
                if (tail.width > 0)
                    Tri(a, b, d, tint, false);
                if (head.width > 0)
                    Tri(b, c, d, tint, false);
            }
        }
        for (int spark = 0; spark < 3; ++spark)
        {
            const float offset = static_cast<float>(spark) * .333333f;
            const float rise = std::fmod(m_essenceTime * .56f + phase * .013f + offset, 1.f);
            const float x = .40f * std::sin(phase + offset * 6.2831853f - rise * 3.f);
            const float y = .85f + rise * .95f;
            const float size = .035f + .025f * (1.f - rise);
            const Color sparkColor{color.r, color.g, color.b, .7f * (1.f - rise)};
            const V top = point(x, y + size), bottom = point(x, y - size);
            const V left = point(x - size, y), right = point(x + size, y);
            Tri(top, left, right, sparkColor, false);
            Tri(bottom, right, left, sparkColor, false);
        }
    }
    if (m_essenceTrap)
    {
        if (!PlaceRemaining(RemainingModels::Asset::player_goblin_essence_trap,*m_essenceTrap))
            Cylinder({m_essenceTrap->x, m_essenceTrap->y + .035f, m_essenceTrap->z},
                     .35f, .07f, EssenceColor(Kind::Goblin), 8);
    }
    if (m_triggeredEssenceTrapUntil > m_essenceTime)
    {
        const float opacity = (std::min)(1.f,(m_triggeredEssenceTrapUntil - m_essenceTime) / .28f);
        PlaceRemaining(RemainingModels::Asset::player_goblin_essence_trap_triggered,m_triggeredEssenceTrap,
                       {1,1,1},0,{1,1,1,opacity});
    }
    if (HasEssence(Kind::BladeWolf))
        for (const auto &track : m_essenceTracks)
            if (track.expires > m_essenceTime &&
                std::hypot(track.position.x - m_player.x, track.position.z - m_player.z) <= Essence::TrackDetailRange &&
                m_caveLayout.ClearSight({m_player.x, m_player.z}, {track.position.x, track.position.z}))
                Cylinder({track.position.x, track.position.y + .055f, track.position.z}, .15f, .026f,
                         {.72f, .55f, .19f, 1}, 4);
    m_currentActor = previousActor;
    m_capturingPlayer = previousCapture;
}

bool PrototypeWorld::DrawCaveScentSignals()
{
    const float w = static_cast<float>(m_renderer.Width()), h = static_cast<float>(m_renderer.Height());
    if (w < 320.f || h < 360.f)
        return false;
    const float scentRange = -2.f * m_caveLayout.Origin() * Essence::ScentMapFraction;
    const float rangeSquared = scentRange * scentRange;
    const Point center{w * .5f, h * .5f};
    const float radiusX = center.x - 65.f, radiusY = center.y - 118.f;
    constexpr size_t directions = 8;
    struct Signal { Point point{}; float distanceSquared = 0; };
    struct Signals { std::array<Signal, directions> onScreen{}, atEdge{}; };
    Signals monsters, explorers;
    // Keep the closest source per direction and type, without activating distant AI.
    const auto sample = [&](V position, Signals &signals) {
        const float dx = position.x - m_player.x, dz = position.z - m_player.z;
        const float distanceSquared = dx * dx + dz * dz;
        if (distanceSquared > rangeSquared || distanceSquared < .001f)
            return;
        const Point p = Project({position.x, m_player.y, position.z});
        const float x = (p.x - center.x) / radiusX, y = (p.y - center.y) / radiusY;
        const float ax = std::abs(x), ay = std::abs(y);
        constexpr float octantSlope = .41421356f; // tan(22.5 degrees)
        const size_t direction = ay <= ax * octantSlope ? (x >= 0 ? 0 : 4) :
            ax <= ay * octantSlope ? (y >= 0 ? 2 : 6) :
            y >= 0 ? (x >= 0 ? 1 : 3) : (x >= 0 ? 7 : 5);
        const bool onScreen = ax <= 1.f && ay <= 1.f;
        auto &signal = (onScreen ? signals.onScreen : signals.atEdge)[direction];
        if (signal.distanceSquared == 0 || distanceSquared < signal.distanceSquared)
            signal = {p, distanceSquared};
    };
    for (const auto &monster : m_caveMonsters)
        if (monster.hp > 0)
            sample(monster.position, monsters);
    for (const auto &npc : m_caveExplorers)
        if (npc.hp > 0)
            sample(npc.position, explorers);

    bool detected = false;
    const auto draw = [&](const Signals &signals, const wchar_t *label, Color color, float inset) {
        for (const auto &signal : signals.onScreen)
            if (signal.distanceSquared > 0)
            {
                detected = true;
                const Point p = signal.point;
                m_renderer.Polygon({{p.x, p.y - 5.f}, {p.x + 5.f, p.y}, {p.x, p.y + 5.f}, {p.x - 5.f, p.y}}, color);
            }
        for (const auto &signal : signals.atEdge)
            if (signal.distanceSquared > 0)
            {
                detected = true;
                const float x = signal.point.x - center.x, y = signal.point.y - center.y;
                const float factor = 1.f / (std::max)(std::abs(x) / (radiusX - inset),
                                                       std::abs(y) / (radiusY - inset));
                const Point p{center.x + x * factor, center.y + y * factor};
                const float length = std::hypot(x, y);
                const Point axis{x / length, y / length};
                m_renderer.Polygon({{p.x + axis.x * 8.f, p.y + axis.y * 8.f},
                    {p.x - axis.x * 3.f - axis.y * 5.f, p.y - axis.y * 3.f + axis.x * 5.f},
                    {p.x - axis.x * 3.f + axis.y * 5.f, p.y - axis.y * 3.f - axis.x * 5.f}}, color);
                const int meters = 5 * static_cast<int>(std::ceil(std::sqrt(signal.distanceSquared) / 5.f));
                m_renderer.Text(p.x - 43.f, p.y + 9.f, std::wstring(label) + L" " + std::to_wstring(meters) + L"m",
                                color, 12, 90);
            }
    };
    draw(monsters, L"몬스터", {1.f, .65f, .24f, .95f}, 0.f);
    draw(explorers, L"탐험가", {.45f, .95f, .83f, .95f}, 22.f);
    return detected;
}

void PrototypeWorld::DrawCaveEssenceHud()
{
    if (m_playerSleepBlend > .05f || m_observing || m_inventoryOpen || m_dialogueNpc)
        return;
    DrawFieldEssenceHud();
    const float offset = CaveHudOffset();
    float line = CaveHud::LootY + offset + 19.f;
    if (CavePlayerActionBlocked())
    {
        m_renderer.Text(36, line, L"행동 불가 · " +
            std::to_wstring(static_cast<int>(std::ceil(m_cavePlayerDisabledUntil - m_essenceTime))) + L"초",
            {1.f, .68f, .45f, 1.f}, 14, 250);
        line += 20.f;
    }
    const float width = static_cast<float>(m_renderer.Width()) - 72.f;
    if (const auto *drop = NearbyCaveEssence())
    {
        const std::wstring action = HasEssence(drop->kind) ? L" · 이미 흡수한 종류" :
            AbsorbedEssenceCount() >= EssenceCapacity() ? L" · 정수 보유 한도 도달" :
            drop->id == m_inspectedEssence ? L" · T 다시 눌러 흡수" : L" · T 살펴보기";
        m_renderer.Text(36, line, std::wstring(Essence::For(drop->kind).name) +
            L" 정수 (" + std::to_wstring(Essence::For(drop->kind).grade) + L"등급)" + action + L" · " + std::to_wstring(static_cast<int>(std::ceil(drop->expires - m_essenceTime))) + L"초",
            EssenceColor(drop->kind), 14, width);
        line += 20.f;
    }
    line = (std::max)(CaveHud::SleepY + offset + 12.f, line);
    for (size_t slot = 0; slot < EssenceCapacity(); ++slot)
        if (const auto *essence = m_absorbedEssences[slot])
        {
            DrawEssenceSlotHud(*essence, slot, line, width);
            line += 20.f;
        }
}

void PrototypeWorld::DrawEssenceSlotHud(const Essence::Definition &essence, size_t slot, float line, float width)
{
    const auto kind = essence.kind;
    const auto &effect = EssenceEffects(kind);
    const int soulCost = Essence::SoulCost(kind);
    const bool canAfford = m_debugInvulnerable || CurrentSoul() >= static_cast<float>(soulCost);
    const bool camouflaged = kind == Kind::Gnome && m_essenceCamouflaged;
    const std::wstring state = camouflaged ?
        L"은폐 " + std::to_wstring(static_cast<int>(std::ceil(Essence::CamouflageDuration - m_essenceTime + m_camouflageStarted))) + L"초" :
        m_essenceTime < effect.readyAt ?
            L"대기 " + std::to_wstring(static_cast<int>(std::ceil(effect.readyAt - m_essenceTime))) + L"초" :
            canAfford ? L"사용 가능" : L"영혼력 부족";
    std::wstring activeState = state;
    const float activeUntil = (std::max)(effect.activeUntil, effect.summonExpires);
    if (!camouflaged && activeUntil > m_essenceTime)
        activeState = L"발동 " + std::to_wstring(static_cast<int>(std::ceil(activeUntil - m_essenceTime))) + L"초";
    if (kind == Kind::GoblinArcher && ArcherStealthActive())
        activeState += L" · 공격 사거리 밖 은신";
    const auto &cue = effect.cues[(effect.cueCursor + effect.cues.size() - 1) % effect.cues.size()];
    const bool cueVisible = cue.radius > 0 && m_essenceTime - cue.start < 1.15f &&
        (kind != Kind::GoblinSwordsman || cue.impact || effect.activeUntil > m_essenceTime);
    const wchar_t *passiveState = L"";
    if (kind == Kind::Gnome)
        passiveState = EssenceStealthActive() ? L" 적용 중 (시각 탐지 거리 -20%)" : L" 대기 (정지 시 적용)";
    else if (kind == Kind::BladeWolf)
        passiveState = DrawCaveScentSignals() ? L" · 몬스터(주황) / 탐험가(청록)" : L" · 감지된 냄새 없음";
    const std::wstring passive = *essence.passive ?
        std::wstring(L"   /   ") + essence.passive + passiveState : L"";
    const std::wstring cost = m_debugInvulnerable ? L" · 영혼력 소모 없음" : L" · 영혼력 소모 " + std::to_wstring(soulCost);
    m_renderer.Text(36, line, std::wstring(EssenceSlotLabels[slot]) + L" · " + essence.active +
        L" · " + activeState + cost + passive + (cueVisible ? (cue.impact ? L"   【적중】" : L"   【발동】") : L""),
        EssenceColor(kind), 14, width);
}
