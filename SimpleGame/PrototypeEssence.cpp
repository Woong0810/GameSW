#include "stdafx.h"
#include "PrototypeWorld.h"

#include <algorithm>
#include <cmath>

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
    }
    return {1, 1, 1, 1};
}
}

void PrototypeWorld::ApplyEssenceStats()
{
    if (m_absorbedEssence)
        for (const auto &modifier : m_absorbedEssence->modifiers)
            if (modifier.amount)
                m_playerStats.SetContribution(modifier.stat, PlayerStatus::Source::Essence,
                                              static_cast<float>(modifier.amount));
}

void PrototypeWorld::SetEssence(const Essence::Definition *essence)
{
    if (m_absorbedEssence)
        for (const auto &modifier : m_absorbedEssence->modifiers)
            if (modifier.amount)
                m_playerStats.SetContribution(modifier.stat, PlayerStatus::Source::Essence, 0);
    m_absorbedEssence = essence;
    ApplyEssenceStats();
    m_cavePlayerHp = (std::min)(m_cavePlayerHp, m_playerStats.MaxHp());
}

void PrototypeWorld::ResetCaveEssence()
{
    m_groundEssences.clear();
    m_essenceTracks = {};
    m_essenceTrackCursor = 0;
    m_groundEssenceId = m_inspectedEssence = 0;
    m_essenceTime = m_essenceReadyAt = m_camouflageStarted = m_essenceDashRemaining = 0;
    m_essenceCamouflaged = false;
    m_essenceTracksVisible = false;
    m_essenceStealthNoticeAt = 0;
    m_essenceTrap.reset();
}

void PrototypeWorld::DropCaveEssence(const CaveMonster &monster)
{
    const uint64_t life = (static_cast<uint64_t>(monster.spawn.id) << 32) | monster.generation;
    const auto expedition = static_cast<uint64_t>(m_caveClosesAt);
    if (Essence::RollPercent(life ^ (expedition * 0x9e3779b97f4a7c15ULL)) >= Essence::TestDropPercent)
        return;
    // Use the spawn's kind, including respawns and sleep ambushes.
    m_groundEssences.push_back({monster.position, monster.spawn.monster, ++m_groundEssenceId,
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
        !m_dialogueNpc && !m_npcPaused && m_cavePlayerHp > 0 && ActorActive(m_playerActor) &&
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
    if (drop->id == m_inspectedEssence && !m_absorbedEssence)
    {
        SetEssence(&essence);
        m_groundEssences.erase(m_groundEssences.begin() + (drop - m_groundEssences.data()));
        m_inspectedEssence = 0;
        m_systemMessages.Push(std::wstring(L"[정수] ") + essence.name + L" 정수 흡수 · Space " + essence.active,
                              SystemMessageKind::Gain);
        return;
    }
    m_inspectedEssence = drop->id;
    std::wstring stats;
    for (const auto &modifier : essence.modifiers)
        if (modifier.amount)
            stats += (stats.empty() ? L"" : L" · ") +
                std::wstring(PlayerStatus::Definitions[static_cast<size_t>(modifier.stat)].name) +
                L" +" + std::to_wstring(modifier.amount);
    m_systemMessages.Push(std::wstring(L"[정수] ") + essence.name + L" · " + stats);
    m_systemMessages.Push(std::wstring(essence.active) + L" · " + essence.activeDescription);
    m_systemMessages.Push(std::wstring(essence.passive) + L" · " + essence.passiveDescription);
    m_systemMessages.Push(m_absorbedEssence ? L"[정수] 보유 한도 1/1 · 신전에서 보유 정수를 제거할 수 있습니다."
                                           : L"[정수] 흡수하려면 정수 가까이에서 T를 다시 누르세요.");
}

void PrototypeWorld::EndEssenceCamouflage()
{
    if (!m_essenceCamouflaged)
        return;
    m_essenceCamouflaged = false;
    m_essenceReadyAt = m_essenceTime +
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
    return m_absorbedEssence && m_absorbedEssence->kind == Kind::Gnome && !m_moving && !m_essenceCamouflaged;
}

void PrototypeWorld::UseEssenceSkill()
{
    if (!CanUseEssence() || !m_absorbedEssence)
        return;
    if (m_essenceCamouflaged)
    {
        EndEssenceCamouflage();
        return;
    }
    if (m_essenceTime < m_essenceReadyAt)
        return;
    UpdatePlayerAim();
    const V forward{std::sin(m_facing), 0, std::cos(m_facing)};
    switch (m_absorbedEssence->kind)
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
        m_essenceReadyAt = m_essenceTime + Essence::TrapCooldown;
        m_systemMessages.Push(L"[정수·액티브] 마비독 덫 설치.", SystemMessageKind::Status);
        break;
    }
    case Kind::Gnome:
        m_essenceCamouflaged = true;
        m_camouflageStarted = m_essenceTime;
        m_systemMessages.Push(L"[정수·액티브] 일체화 발동 · 움직이거나 공격하면 해제됩니다.", SystemMessageKind::Status);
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
        m_systemMessages.Push(std::wstring(L"[정수·액티브] 할퀴기 적중") +
            (target->hp == 0 ? L" · 처치." : bled ? L" · 출혈 4초." : L" · 기존 출혈 유지."), SystemMessageKind::Status);
        m_essenceReadyAt = m_essenceTime + Essence::ClawCooldown;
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
        m_essenceReadyAt = m_essenceTime + Essence::DashCooldown;
        m_systemMessages.Push(L"[정수·액티브] 돌진 발동.", SystemMessageKind::Status);
        break;
    }
}

void PrototypeWorld::AdvanceEssence(float dt)
{
    m_essenceTime += dt;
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
    if (!m_absorbedEssence || monster.hp <= 0 || m_playerAttackKind == PlayerStatus::EquipmentKind::Shield)
        return;
    if (m_absorbedEssence->kind == Kind::Goblin)
    {
        if (ApplyEssencePoison(monster))
            m_systemMessages.Push(std::wstring(L"[정수·패시브] 마비독 · ") +
                Essence::For(monster.spawn.monster).name + L"에게 3초 적용.", SystemMessageKind::Status);
    }
    else if (m_absorbedEssence->kind == Kind::Ghoul && monster.essenceBleedTicks == 0)
    {
        const uint64_t seed = (m_playerAttackId * 0x9e3779b97f4a7c15ULL) ^ monster.spawn.id;
        if (Essence::RollPercent(seed) < Essence::BleedChance && ApplyEssenceBleed(monster))
            m_systemMessages.Push(std::wstring(L"[정수·패시브] 찢긴 상처 · ") +
                Essence::For(monster.spawn.monster).name + L"에게 출혈 4초 적용.", SystemMessageKind::Status);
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
    MonsterJudgment::Damage(monster.judgment, 1, monster.stats.MaxHp());
    monster.judgmentDirty = true;
    if (monster.hp == 0)
    {
        m_systemMessages.Push(std::wstring(Essence::For(monster.spawn.monster).name) + L" 출혈로 처치.");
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
            m_systemMessages.Push(std::wstring(L"[정수·액티브] 덫 발동 · ") +
                Essence::For(monster.spawn.monster).name +
                (poisoned ? L"에게 마비독 3초 적용." : L"의 기존 마비독 유지."), SystemMessageKind::Status);
        }
    }
    if (!m_absorbedEssence || m_absorbedEssence->kind != Kind::BladeWolf ||
        monster.nextEssenceTrack > m_essenceTime || !monster.moving ||
        std::hypot(monster.position.x - m_player.x, monster.position.z - m_player.z) > Essence::TrackRange)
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

void PrototypeWorld::BuildCaveEssences()
{
    const ActorId previousActor = m_currentActor;
    const bool previousCapture = m_capturingPlayer;
    m_currentActor = m_playerActor;
    m_capturingPlayer = true;
    for (const auto &drop : m_groundEssences)
    {
        if (std::hypot(drop.position.x - m_cameraX, drop.position.z - m_cameraZ) > 40.f)
            continue;
        const auto color = EssenceColor(drop.kind);
        const float phase = m_essenceTime * 3.f + static_cast<float>(drop.id % 31);
        const V center{drop.position.x, drop.position.y + .86f + .12f * std::sin(phase), drop.position.z};
        const V top{center.x, center.y + .34f, center.z}, bottom{center.x, center.y - .34f, center.z};
        for (int face = 0; face < 4; ++face)
        {
            const float a = phase + static_cast<float>(face) * 1.5707963f, b = a + 1.5707963f;
            const V p{center.x + .23f * std::cos(a), center.y, center.z + .23f * std::sin(a)};
            const V q{center.x + .23f * std::cos(b), center.y, center.z + .23f * std::sin(b)};
            Tri(top, q, p, color, false);
            Tri(bottom, p, q, Color{color.r * .58f, color.g * .58f, color.b * .58f, 1}, false);
        }
    }
    if (m_essenceTrap)
        Cylinder({m_essenceTrap->x, m_essenceTrap->y + .035f, m_essenceTrap->z}, .35f, .07f, EssenceColor(Kind::Goblin), 8);
    m_essenceTracksVisible = false;
    if (m_absorbedEssence && m_absorbedEssence->kind == Kind::BladeWolf)
        for (const auto &track : m_essenceTracks)
            if (track.expires > m_essenceTime &&
                std::hypot(track.position.x - m_player.x, track.position.z - m_player.z) <= Essence::TrackRange &&
                m_caveLayout.ClearSight({m_player.x, m_player.z}, {track.position.x, track.position.z}))
            {
                m_essenceTracksVisible = true;
                Cylinder({track.position.x, track.position.y + .055f, track.position.z}, .15f, .026f,
                         {.72f, .55f, .19f, 1}, 4);
            }
    m_currentActor = previousActor;
    m_capturingPlayer = previousCapture;
}

void PrototypeWorld::DrawCaveEssenceHud()
{
    if (m_playerSleepBlend > .05f || m_observing || m_inventoryOpen || m_dialogueNpc)
        return;
    const float width = static_cast<float>(m_renderer.Width()) - 72.f;
    if (const auto *drop = NearbyCaveEssence())
    {
        const std::wstring action = m_absorbedEssence ? L" · 정수 보유 한도 1/1" :
            drop->id == m_inspectedEssence ? L" · T 다시 눌러 흡수" : L" · T 살펴보기";
        m_renderer.Text(36, CaveHud::LootY + 19.f, std::wstring(Essence::For(drop->kind).name) +
            L" 정수" + action + L" · " + std::to_wstring(static_cast<int>(std::ceil(drop->expires - m_essenceTime))) + L"초",
            EssenceColor(drop->kind), 14, width);
    }
    if (!m_absorbedEssence)
        return;
    const std::wstring state = m_essenceCamouflaged ?
        L"은폐 " + std::to_wstring(static_cast<int>(std::ceil(Essence::CamouflageDuration - m_essenceTime + m_camouflageStarted))) + L"초" :
        m_essenceTime < m_essenceReadyAt ?
            L"대기 " + std::to_wstring(static_cast<int>(std::ceil(m_essenceReadyAt - m_essenceTime))) + L"초" : L"사용 가능";
    const wchar_t *passiveState = L"";
    if (m_absorbedEssence->kind == Kind::Gnome)
        passiveState = EssenceStealthActive() ? L" 적용 중 (시각 탐지 거리 -20%)" : L" 대기 (정지 시 적용)";
    else if (m_absorbedEssence->kind == Kind::BladeWolf)
        passiveState = m_essenceTracksVisible ? L" · 흔적 감지" : L" · 주변 흔적 없음";
    m_renderer.Text(36, CaveHud::SleepY + 12.f, std::wstring(L"Space · ") + m_absorbedEssence->active +
        L" · " + state + L"   /   " + m_absorbedEssence->passive + passiveState, EssenceColor(m_absorbedEssence->kind), 14, width);
}
