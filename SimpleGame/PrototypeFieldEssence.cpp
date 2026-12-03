#include "stdafx.h"
#include "PrototypeWorld.h"

#include <algorithm>
#include <cmath>

namespace
{
using Essence::Kind;
using PlayerStatus::EquipmentKind;

template<class Point>
float Distance(Point a, Point b) { return std::hypot(a.x - b.x, a.z - b.z); }

template<class Point>
float Facing(Point from, Point to, Point direction)
{
    return (to.x - from.x) * direction.x + (to.z - from.z) * direction.z;
}

constexpr Color TrackingColor{1.f, .66f, .34f, .95f};
constexpr Color StatusColor{.73f, .9f, 1.f, .95f};
}

bool PrototypeWorld::HasEssence(Essence::Kind kind) const
{
    return m_crystalCave && m_absorbedEssence && m_absorbedEssence->kind == kind;
}

void PrototypeWorld::ResetCaveEssenceEffects()
{
    m_caveEssenceEffects = {};
    m_caveEssenceEffects.lastHurt = m_essenceTime;
}

bool PrototypeWorld::CavePlayerActionBlocked() const
{
    return m_crystalCave && m_cavePlayerDisabledUntil > m_essenceTime;
}

MonsterAttack::Profile PrototypeWorld::CaveAttackProfile(const CaveMonster &monster)
{
    if (monster.visual == LabyrinthModels::Monster::goblin_archer)
        return {12.f, .85f, 1.2f};
    return MonsterAttack::Profiles[static_cast<size_t>(monster.spawn.monster)];
}

void PrototypeWorld::StartCaveMonsterAbility(CaveMonster &monster)
{
    monster.essenceCasting = false;
    if (monster.essenceDecoyTarget || monster.essenceSilencedUntil > m_essenceTime ||
        monster.nextMonsterAbility > m_essenceTime ||
        (monster.visual != LabyrinthModels::Monster::stone_golem && monster.visual != LabyrinthModels::Monster::chimera_wolf))
        return;
    monster.essenceCasting = true;
    monster.nextMonsterAbility = m_essenceTime + 16.f;
    if (HasEssence(Kind::Banshee)) monster.essenceRevealedUntil = m_essenceTime + 2.f;
}

void PrototypeWorld::ResolveCaveMonsterAbility(CaveMonster &monster, CaveExplorer *target)
{
    if (!target && m_debugInvulnerable) return;
    const bool stone = monster.visual == LabyrinthModels::Monster::stone_golem;
    const float resistance = target ? target->stats.magicResistance : m_playerStats.Value(Essence::Stat::MagicResistance);
    const float duration = stone ? 4.f * (1.f - (std::clamp)(resistance / 30.f, 0.f, 1.f)) : 1.5f;
    if (duration <= 0)
    {
        m_systemMessages.Push(L"[항마력] 진압에 저항했습니다.");
        return;
    }
    if (target)
    {
        target->essenceDisabledUntil = m_essenceTime + duration;
        target->essenceBreaksOnDamage = stone;
        target->attackPhase = 0;
        target->profile.moving = false;
    }
    else if (!m_inventory.Stamina().Sleeping())
    {
        m_cavePlayerDisabledUntil = m_essenceTime + duration;
        m_cavePlayerBreakOnDamage = stone;
        CancelPlayerAttack();
        m_systemMessages.Push(stone ? L"[상태] 진압 · 피격되면 해제됩니다." : L"[상태] 포식자의 압박 · 잠시 행동할 수 없습니다.");
    }
}

bool PrototypeWorld::CaveCombatSight(V from, V to) const
{
    return m_caveLayout.ClearSight({from.x, from.z}, {to.x, to.z});
}

bool PrototypeWorld::ArcherStealthActive() const
{
    return HasEssence(Kind::GoblinArcher) && m_caveEssenceEffects.activeUntil > m_essenceTime;
}

float PrototypeWorld::EssenceSightScale(bool playerTarget, bool ignoreArcherStealth) const
{
    if (!playerTarget)
        return 1.f;
    float scale = EssenceStealthActive() ? Essence::StillSightScale : 1.f;
    if (!ignoreArcherStealth && ArcherStealthActive())
        scale *= m_moving ? .65f : .25f;
    if (HasEssence(Kind::CorruptedGnome) && m_caveEssenceEffects.braced)
        scale *= .75f;
    return scale * (1.f - (std::clamp)(m_playerStats.Value(Essence::Stat::DetectionInterference) * .02f, 0.f, .5f));
}

PrototypeWorld::CaveMonster *PrototypeWorld::FindEssenceMonster(V origin, V forward, float range, float cone)
{
    CaveMonster *closest = nullptr;
    for (auto &monster : m_caveMonsters)
    {
        if (!monster.active || monster.hp <= 0)
            continue;
        const float distance = Distance(monster.position, origin);
        if (distance > range || Facing(origin, monster.position, forward) < distance * cone ||
            !CaveCombatSight(origin, monster.position))
            continue;
        range = distance;
        closest = &monster;
    }
    return closest;
}

void PrototypeWorld::UseFieldEssenceSkill(V forward)
{
    auto &effect = m_caveEssenceEffects;
    const Kind kind = m_absorbedEssence->kind;
    float cooldown = 20.f;
    V cuePosition = m_player;
    float cueRadius = 1.8f;
    EssenceFx cueShape = EssenceFx::Ring;
    bool cueImpact = false;
    switch (kind)
    {
    case Kind::GoblinArcher:
        effect.activeUntil = m_essenceTime + 12.f;
        cooldown = 30.f;
        break;
    case Kind::GoblinSwordsman:
        if (m_playerStats.WeaponKind() != EquipmentKind::Sword)
        {
            m_systemMessages.Push(L"[정수] 받아치기에는 검이 필요합니다.");
            return;
        }
        effect.activeUntil = m_essenceTime + .6f;
        cooldown = 12.f;
        cueShape = EssenceFx::Slash;
        break;
    case Kind::GiantBladeWolf:
    {
        const auto *monster = FindEssenceMonster(m_player, forward, 18.f, .85f);
        float best = monster ? Distance(m_player, monster->position) : 18.f;
        const CaveExplorer *explorer = nullptr;
        for (const auto &npc : m_caveExplorers)
        {
            const float distance = Distance(m_player, npc.position);
            if (npc.hp > 0 && distance < best && Facing(m_player, npc.position, forward) >= distance * .85f &&
                CaveCombatSight(m_player, npc.position))
            {
                best = distance;
                explorer = &npc;
            }
        }
        if (!monster && !explorer)
        {
            m_systemMessages.Push(L"[정수] 냄새를 기억할 대상을 조준하세요.");
            return;
        }
        effect.scentIsNpc = explorer != nullptr;
        effect.scentId = explorer ? explorer->profile.identity : monster->spawn.id;
        effect.scentGeneration = explorer ? 0 : monster->generation;
        cuePosition = explorer ? explorer->position : monster->position;
        effect.scentCursor = 0;
        effect.nextScent = 0;
        effect.signs = {};
        effect.activeUntil = m_essenceTime + 12.f;
        break;
    }
    case Kind::WallMole:
    {
        effect.activeUntil = m_essenceTime + 6.f;
        effect.signCount = 0;
        for (int i = -2; i <= 2; ++i)
        {
            const float angle = m_facing + static_cast<float>(i) * .65f;
            const V direction{std::sin(angle), 0, std::cos(angle)};
            V end = m_player;
            float travel = 0;
            for (; travel < 12.f; travel += .5f)
            {
                const V next{end.x + direction.x * .5f, end.y, end.z + direction.z * .5f};
                if (!m_caveLayout.ClearWalk({end.x, end.z}, {next.x, next.z}, CharacterDimensions::PlayerRadius))
                    break;
                end = next;
            }
            effect.signs[effect.signCount++] = {end, travel};
        }
        break;
    }
    case Kind::SaberTiger:
        effect.activeUntil = m_essenceTime + 5.f;
        break;
    case Kind::Werewolf:
        effect.activeUntil = m_essenceTime + 6.f;
        cooldown = 24.f;
        break;
    case Kind::Vulkar:
        if (!m_inventory.Stamina().CanMove(m_playerStats.MaxStamina()) ||
            !m_caveLayout.ClearWalk({m_player.x, m_player.z},
                {m_player.x + forward.x * .2f, m_player.z + forward.z * .2f}, CharacterDimensions::PlayerRadius))
        {
            m_systemMessages.Push(L"[정수] 들이받을 공간과 기력이 필요합니다.");
            return;
        }
        m_essenceDashDirection = forward;
        m_essenceDashRemaining = 4.f;
        break;
    case Kind::Skeleton:
        effect.activeUntil = m_essenceTime + 6.f;
        break;
    case Kind::Banshee:
        cueRadius = 4.f;
        cueShape = EssenceFx::Wave;
        for (auto &monster : m_caveMonsters)
        {
            if (!monster.active || monster.hp <= 0 || Distance(m_player, monster.position) > 4.f ||
                !CaveCombatSight(m_player, monster.position))
                continue;
            monster.essenceSilencedUntil = m_essenceTime + 2.f;
            if (monster.essenceCasting)
            {
                monster.essenceCasting = false;
                monster.attackPhase = 0;
            }
        }
        PlayCaveBansheeWail();
        effect.feedbackUntil = m_essenceTime + .5f;
        break;
    case Kind::ChimeraWolf:
    case Kind::StoneGolem:
    {
        const bool stone = kind == Kind::StoneGolem;
        const float range = stone ? 6.f : 2.5f;
        auto *monster = FindEssenceMonster(m_player, forward, range, .65f);
        float closest = monster ? Distance(m_player, monster->position) : range;
        CaveExplorer *explorer = nullptr;
        for (auto &npc : m_caveExplorers)
        {
            const float distance = Distance(m_player, npc.position);
            if (npc.hp > 0 && npc.hostile && distance < closest &&
                Facing(m_player, npc.position, forward) >= distance * .65f && CaveCombatSight(m_player, npc.position))
            {
                closest = distance;
                explorer = &npc;
            }
        }
        if (!monster && !explorer)
        {
            m_systemMessages.Push(L"[정수] 전방에 조준할 적이 없습니다.");
            return;
        }
        cooldown = stone ? 30.f : 25.f;
        const float resistance = explorer ? explorer->stats.magicResistance : monster->stats.magicResistance;
        const float duration = stone ? 4.f * (1.f - (std::clamp)(resistance / 30.f, 0.f, 1.f)) : 1.5f;
        if (duration <= 0)
        {
            m_essenceReadyAt = m_essenceTime + cooldown;
            m_systemMessages.Push(L"[정수] 대상이 진압에 저항했습니다.");
            return;
        }
        if (explorer)
        {
            explorer->essenceDisabledUntil = m_essenceTime + duration;
            explorer->essenceBreaksOnDamage = stone;
            explorer->attackPhase = 0;
            explorer->profile.moving = false;
        }
        else
        {
            monster->essenceDisabledUntil = m_essenceTime + duration;
            monster->essenceBreaksOnDamage = stone;
            monster->moving = monster->essenceCasting = false;
            monster->attackPhase = 0;
        }
        cuePosition = explorer ? explorer->position : monster->position;
        cueImpact = true;
        break;
    }
    case Kind::Deathfiend:
    {
        const V side{forward.z, 0, -forward.x};
        for (size_t i = 0; i < effect.ghouls.size(); ++i)
        {
            const float offset = i == 0 ? -1.1f : 1.1f;
            V point{m_player.x + side.x * offset, m_player.y, m_player.z + side.z * offset};
            if (!m_caveLayout.Walkable(point.x, point.z, .5f))
                point = m_player;
            effect.ghouls[i] = {};
            effect.ghouls[i].position = point;
            effect.ghouls[i].nextStrike = m_essenceTime + .5f;
            effect.ghouls[i].heading = -m_facing;
        }
        effect.summonExpires = m_essenceTime + 20.f;
        cooldown = 60.f;
        break;
    }
    case Kind::CorruptedGnome:
    {
        const V point{m_player.x + forward.x * 3.f, m_player.y, m_player.z + forward.z * 3.f};
        if (!m_caveLayout.ClearWalk({m_player.x, m_player.z}, {point.x, point.z}, .5f))
        {
            m_systemMessages.Push(L"[정수] 허상을 놓을 길이 막혀 있습니다.");
            return;
        }
        effect.decoy = point;
        cuePosition = point;
        effect.activeUntil = m_essenceTime + 4.f;
        break;
    }
    case Kind::Kobold:
    {
        CaveMonster *chosen = nullptr;
        float best = 8.f;
        for (auto &monster : m_caveMonsters)
        {
            const float distance = Distance(m_player, monster.position);
            if (!monster.active || monster.hp <= 0 || !monster.companionTarget || distance > best ||
                !CaveCombatSight(m_player, monster.position))
                continue;
            const auto *ally = FindCaveExplorer(monster.companionTarget);
            if (ally && (ally->guildPartySlot || ally->profile.identity == m_night.identity))
            {
                chosen = &monster;
                best = distance;
            }
        }
        if (!chosen)
        {
            m_systemMessages.Push(L"[정수] 근처에 동료를 공격하는 몬스터가 없습니다.");
            return;
        }
        chosen->essenceTauntedUntil = m_essenceTime + 3.f;
        chosen->companionTarget = 0;
        chosen->attackPhase = 0;
        chosen->essenceCasting = false;
        cuePosition = chosen->position;
        cueImpact = true;
        break;
    }
    case Kind::KoboldShieldbearer:
        if (!m_playerStats.ShieldEquipped() || m_playerStats.Durability(PlayerStatus::OffHandSlot) <= 0)
        {
            m_systemMessages.Push(L"[정수] 엄호에는 사용 가능한 방패가 필요합니다.");
            return;
        }
        effect.activeUntil = m_essenceTime + 4.f;
        break;
    case Kind::Megalith:
        cueRadius = 2.5f;
        cueShape = EssenceFx::Wave;
        for (auto &monster : m_caveMonsters)
        {
            if (!monster.active || monster.hp <= 0 || Distance(m_player, monster.position) > 2.5f ||
                !CaveCombatSight(m_player, monster.position))
                continue;
            DamageCaveMonster(monster, CombatStats::PhysicalDamage(m_playerStats.Combat(), monster.stats), monster.position);
            monster.essenceDisabledUntil = m_essenceTime + 1.f;
            monster.essenceBreaksOnDamage = monster.essenceCasting = false;
            monster.attackPhase = 0;
            cueImpact = true;
        }
        effect.feedbackUntil = m_essenceTime + .5f;
        break;
    case Kind::Sandman:
    {
        const auto inGust = [&](V position) {
            const float distance = Distance(m_player,position);
            return distance <= Essence::SandGustRange &&
                Facing(m_player,position,forward) >= .5f*distance && CaveCombatSight(m_player,position);
        };
        unsigned affected = 0;
        for (auto &monster : m_caveMonsters)
            if (monster.active && monster.hp > 0 && inGust(monster.position))
            {
                monster.essenceBlindedUntil = m_essenceTime + Essence::SandGustDuration;
                ++affected;
            }
        for (auto &npc : m_caveExplorers)
            if (npc.hostile && npc.hp > 0 && inGust(npc.position))
            {
                npc.essenceBlindedUntil = m_essenceTime + Essence::SandGustDuration;
                ++affected;
            }
        cueRadius = Essence::SandGustRange;
        cueShape = EssenceFx::Sand;
        cueImpact = affected > 0;
        m_systemMessages.Push(L"[정수·액티브] 모래바람 · 시야 약화 " + std::to_wstring(affected) + L"명.",
                              SystemMessageKind::Status);
        break;
    }
    default: return;
    }
    m_essenceReadyAt = m_essenceTime + cooldown;
    ShowEssenceEffect(cuePosition,cueRadius,cueShape,cueImpact);
    if (kind != Kind::Sandman)
        m_systemMessages.Push(std::wstring(L"[정수·액티브] ") + m_absorbedEssence->active + L" 발동.", SystemMessageKind::Status);
}

void PrototypeWorld::UpdateFieldEssence(float dt)
{
    if (!m_absorbedEssence || m_cavePlayerHp <= 0 || m_observing)
        return;
    auto &effect = m_caveEssenceEffects;
    switch (m_absorbedEssence->kind)
    {
    case Kind::GoblinSwordsman:
        if (effect.activeUntil > 0 && effect.activeUntil <= m_essenceTime)
        {
            effect.activeUntil = 0;
            m_systemMessages.Push(L"[정수·액티브] 받아치기 종료 · 막아낸 공격 없음.");
        }
        break;
    case Kind::Deathfiend:
        if (m_essenceTime - effect.lastHurt >= 6.f && m_cavePlayerHp < m_playerStats.MaxHp() &&
            m_inventory.Survival().Stage() != PlayerSurvival::Hunger::Starving)
        {
            effect.healing += dt * static_cast<float>(m_playerStats.MaxHp()) * .005f;
            if (effect.healing >= 1.f)
            {
                const auto points = static_cast<int>(effect.healing);
                m_cavePlayerHp = (std::min)(m_playerStats.MaxHp(), m_cavePlayerHp + points);
                effect.healing -= static_cast<float>(points);
                if (effect.feedbackUntil <= m_essenceTime)
                {
                    effect.feedbackUntil = m_essenceTime + 4.f;
                    m_systemMessages.Push(L"[정수·패시브] 육체보존 · 상처가 아뭅니다.", SystemMessageKind::Gain);
                }
            }
        }
        if (effect.summonExpires > m_essenceTime)
            for (auto &summon : effect.ghouls)
            {
                // Search on a bounded tick, then move continuously using the last reachable target.
                if (summon.nextSense <= m_essenceTime)
                {
                    summon.nextSense = m_essenceTime + .25f;
                    const auto *target = FindEssenceMonster(summon.position, {}, 7.f, -1.f);
                    summon.target = target ? static_cast<size_t>(target - m_caveMonsters.data()) : m_caveMonsters.size();
                    summon.targetGeneration = target ? target->generation : 0;
                }
                CaveMonster *target = summon.target < m_caveMonsters.size() ? &m_caveMonsters[summon.target] : nullptr;
                if (target && (target->hp <= 0 || target->generation != summon.targetGeneration || !target->active))
                    target = nullptr;
                const V goal = target ? target->position : m_player;
                const float distance = Distance(summon.position, goal);
                summon.moving = false;
                if (distance < .01f)
                    continue;
                const float dx = (goal.x - summon.position.x) / distance, dz = (goal.z - summon.position.z) / distance;
                summon.heading = std::atan2(-dx, dz);
                if (target && distance <= 1.5f && summon.nextStrike <= m_essenceTime && CaveCombatSight(summon.position, goal))
                {
                    DamageCaveMonster(*target, CombatStats::PhysicalDamage(
                        MonsterStatus::For(CrystalCaveLayout::Monster::Ghoul), target->stats), target->position);
                    summon.nextStrike = m_essenceTime + 1.f;
                }
                else
                {
                    const float stop = target ? 1.4f : 2.f;
                    const float travel = (std::min)(3.5f * (std::min)(dt, .1f), distance - stop);
                    if (travel <= 0) continue;
                    const V next{summon.position.x + dx * travel, summon.position.y, summon.position.z + dz * travel};
                    if (m_caveLayout.ClearWalk({summon.position.x, summon.position.z}, {next.x, next.z}, .5f))
                    {
                        summon.position = next;
                        summon.stride += travel * 5.f;
                        summon.moving = true;
                    }
                }
            }
        break;
    case Kind::GiantBladeWolf:
        if (effect.activeUntil > m_essenceTime && m_essenceTime >= effect.nextScent)
        {
            effect.nextScent = m_essenceTime + .25f;
            const V *position = nullptr;
            if (effect.scentIsNpc)
            {
                const auto *npc = FindCaveExplorer(effect.scentId);
                if (npc && npc->hp > 0) position = &npc->position;
            }
            else
                for (const auto &monster : m_caveMonsters)
                    if (monster.spawn.id == effect.scentId && monster.generation == effect.scentGeneration && monster.hp > 0)
                    { position = &monster.position; break; }
            const size_t last = (effect.scentCursor + effect.signs.size() - 1) % effect.signs.size();
            if (position && (!effect.signs[last].expires || Distance(effect.signs[last].position, *position) >= .35f))
            {
                effect.signs[effect.scentCursor] = {*position, (std::min)(m_essenceTime + 4.f, effect.activeUntil)};
                effect.scentCursor = (effect.scentCursor + 1) % effect.signs.size();
            }
        }
        break;
    case Kind::CorruptedGnome:
    case Kind::Megalith:
        if (m_moving || m_playerKnockbackThisFrame || m_inventory.Stamina().Sleeping())
        {
            effect.stationarySince = -1;
            effect.braced = false;
        }
        else if (effect.stationarySince < 0)
            effect.stationarySince = m_essenceTime;
        else if (!effect.braced && m_essenceTime - effect.stationarySince >=
            (HasEssence(Kind::Megalith) ? 1.5f : 2.f))
        {
            if (HasEssence(Kind::CorruptedGnome))
            {
                // The surrounding cave wall and authored boulders both count as rock cover.
                bool rock = !m_caveLayout.Walkable(m_player.x, m_player.z, 1.5f);
                if (!rock)
                    for (const auto &landmark : m_caveLayout.Landmarks())
                        if (landmark.kind == CrystalCaveLayout::LandmarkKind::Boulder &&
                            std::hypot(landmark.position.x - m_player.x, landmark.position.z - m_player.z) < landmark.radius + 1.25f)
                        { rock = true; break; }
                effect.braced = rock;
                if (!rock) effect.stationarySince = m_essenceTime - 1.5f;
            }
            else
                effect.braced = true;
            if (effect.braced)
                m_systemMessages.Push(std::wstring(L"[정수·패시브] ") + m_absorbedEssence->passive + L" 준비.");
        }
        break;
    default: break;
    }
}

int PrototypeWorld::EssenceMeleeDamage(int damage, bool outerThird, bool unaware, uint32_t monsterId,
                                      uint32_t generation, uint64_t npcId)
{
    using PlayerStatus::EquipmentKind;
    if (m_playerAttackKind == EquipmentKind::Shield || m_playerAttackKind == EquipmentKind::Bow)
        return damage;
    auto &effect = m_caveEssenceEffects;
    float bonus = 1.f;
    if (HasEssence(Kind::GoblinSwordsman) && m_playerAttackKind == EquipmentKind::Sword && outerThird)
        bonus = 1.10f;
    else if (HasEssence(Kind::SaberTiger) && unaware)
        bonus = 1.20f;
    else if (HasEssence(Kind::ChimeraWolf))
    {
        const bool same = effect.comboIsNpc == (npcId != 0) && (npcId ? effect.comboNpc == npcId :
            effect.comboId == monsterId && effect.comboGeneration == generation);
        if (!same) effect.comboHits = 0;
        effect.comboIsNpc = npcId != 0;
        effect.comboNpc = npcId;
        effect.comboId = monsterId;
        effect.comboGeneration = generation;
        if (++effect.comboHits == 3)
        {
            bonus = 1.15f;
            effect.comboHits = 0;
        }
    }
    if (bonus > 1.f && effect.feedbackUntil <= m_essenceTime)
    {
        effect.feedbackUntil = m_essenceTime + .7f;
        m_systemMessages.Push(std::wstring(L"[정수·패시브] ") + m_absorbedEssence->passive + L" 적중.");
    }
    return static_cast<int>(std::lround(static_cast<float>(damage) * bonus));
}

void PrototypeWorld::ApplyFieldEssenceOnHit(CaveMonster &monster)
{
    auto &effect = m_caveEssenceEffects;
    if (HasEssence(Kind::SaberTiger) && effect.activeUntil > m_essenceTime)
    {
        effect.activeUntil = 0;
        ShowEssenceEffect(monster.position,1.45f,EssenceFx::Slash,true);
        if (ApplyEssenceBleed(monster))
            m_systemMessages.Push(L"[정수·액티브] 깊은 상처 · 출혈.");
    }
    if (HasEssence(Kind::Vulkar) && effect.runCharged)
    {
        effect.runCharged = false;
        effect.straightRun = 0;
        monster.knockbackScale = 1.3f;
        m_systemMessages.Push(L"[정수·패시브] 돌진의 관성 · 밀쳐내기 강화.");
    }
}

void PrototypeWorld::OnEssenceKill()
{
    if (m_debugInvulnerable || !HasEssence(Kind::Werewolf) || m_cavePlayerHp <= 0)
        return;
    m_inventory.RecoverStamina(m_playerStats.MaxStamina() * .03);
    m_systemMessages.Push(L"[정수·패시브] 사냥의 숨 · 기력 3% 회복.", SystemMessageKind::Gain);
}

void PrototypeWorld::OnCaveMonsterDamaged(CaveMonster &monster)
{
    if (monster.essenceBreaksOnDamage)
    {
        monster.essenceBreaksOnDamage = false;
        monster.essenceDisabledUntil = 0;
    }
}

int PrototypeWorld::EssenceIncomingDamage(int damage)
{
    auto &effect = m_caveEssenceEffects;
    if (damage <= 0)
        return damage;
    if (HasEssence(Kind::Skeleton) && effect.activeUntil > m_essenceTime)
    {
        effect.activeUntil = 0;
        ShowEssenceEffect(m_player,1.4f,EssenceFx::Ring,true);
        damage = (std::max)(1, static_cast<int>(std::lround(static_cast<float>(damage) * .7f)));
        m_systemMessages.Push(L"[정수·액티브] 뼈 갑옷 · 첫 물리 피해 완화.");
    }
    effect.lastHurt = m_essenceTime;
    effect.healing = 0;
    return damage;
}

bool PrototypeWorld::TryEssenceParry(CaveMonster &attacker)
{
    auto &effect = m_caveEssenceEffects;
    if (!HasEssence(Kind::GoblinSwordsman) || effect.activeUntil <= m_essenceTime ||
        m_playerStats.WeaponKind() != EquipmentKind::Sword || m_inventory.Stamina().Sleeping() ||
        !ShieldDefense::InFront(attacker.position.x - m_player.x, attacker.position.z - m_player.z, m_facing))
        return false;
    effect.activeUntil = 0;
    const int damage = CombatStats::PhysicalDamage(m_playerStats.AttackCombat(EquipmentKind::Sword), attacker.stats);
    if (attacker.actor || attacker.spawn.id)
        DamageCaveMonster(attacker, damage, attacker.position);
    else if (auto *npc = FindCaveExplorer(attacker.companionTarget))
        HitNightNpc(*npc, damage, true);
    m_caveInvulnerability = PlayerHitReaction::Invulnerability;
    ShowEssenceEffect(attacker.position,1.6f,EssenceFx::Slash,true);
    m_systemMessages.Push(L"[정수·액티브] 받아치기 성공.");
    return true;
}

bool PrototypeWorld::TryEssenceCover(CaveExplorer &target, CaveMonster &attacker)
{
    auto &effect = m_caveEssenceEffects;
    if (!HasEssence(Kind::KoboldShieldbearer) || effect.activeUntil <= m_essenceTime ||
        (!target.guildPartySlot && target.profile.identity != m_night.identity) ||
        m_inventory.Stamina().Sleeping() || m_playerSleepBlend > .05f || CavePlayerActionBlocked() ||
        !ActorActive(m_playerEquipmentActor) ||
        !m_playerStats.ShieldEquipped() || m_playerStats.Durability(PlayerStatus::OffHandSlot) <= 0)
        return false;
    const V forward{std::sin(m_facing), 0, std::cos(m_facing)};
    const float distance = Distance(m_player, target.position);
    if (distance > 2.5f || Facing(m_player, target.position, forward) >= -.7f * distance ||
        !ShieldDefense::InFront(attacker.position.x - m_player.x, attacker.position.z - m_player.z, m_facing) ||
        !CaveCombatSight(m_player, attacker.position) || !CaveCombatSight(m_player, target.position))
        return false;
    effect.activeUntil = 0;
    ReceiveMonsterAttack(attacker, false);
    ShowEssenceEffect(target.position,1.6f,EssenceFx::Ring,true);
    m_systemMessages.Push(L"[정수·액티브] 엄호 · " + target.profile.name + L" 앞을 방패로 막았습니다.");
    return true;
}

bool PrototypeWorld::TryCaveBowShot()
{
    if (!m_crystalCave || m_npcPaused || m_caveEssenceEffects.shotCooldown > m_essenceTime)
        return false;
    if (!m_inventory.SpendAttackStamina(m_playerStats.MaxStamina(), PreservePlayerResources()))
    {
        m_systemMessages.Push(L"[기력] 활을 쏠 기력이 부족합니다.");
        return false;
    }
    auto &effect = m_caveEssenceEffects;
    EndEssenceCamouflage();
    if (HasEssence(Kind::GoblinArcher)) effect.activeUntil = 0;
    UpdatePlayerAim();
    const V forward{std::sin(m_facing), 0, std::cos(m_facing)};
    const auto stats = m_playerStats.AttackCombat(EquipmentKind::Bow);
    effect.shotCooldown = m_essenceTime + .85f / m_inventory.Ailments().AttackScale();
    effect.shotUntil = m_essenceTime + .16f;
    effect.shotStart = {m_player.x, m_player.y + 1.4f, m_player.z};
    effect.shotEnd = effect.shotStart;
    for (float distance = .25f; distance <= 18.f; distance += .25f)
    {
        const V next{m_player.x + forward.x * distance, effect.shotStart.y, m_player.z + forward.z * distance};
        if (!m_caveLayout.ClearSight({effect.shotEnd.x, effect.shotEnd.z}, {next.x, next.z}))
            break;
        effect.shotEnd = next;
    }
    float best = Distance(effect.shotStart, effect.shotEnd);
    const auto along = [&](V target, float radius) {
        const float distance = Facing(m_player, target, forward);
        const V point{m_player.x + forward.x * distance, m_player.y, m_player.z + forward.z * distance};
        return distance > 0 && distance <= best && Distance(point, target) <= radius &&
            m_caveLayout.ClearSight({m_player.x,m_player.z},{target.x,target.z}) ? distance : -1.f;
    };
    CaveMonster *monsterHit = nullptr;
    CaveExplorer *npcHit = nullptr;
    for (auto &monster : m_caveMonsters)
        if (monster.active && monster.hp > 0)
        {
            const float distance = along(monster.position, .55f);
            if (distance > 0) { best = distance; monsterHit = &monster; }
        }
    for (auto &npc : m_caveExplorers)
        if (npc.hp > 0 && (npc.hostile || m_playerFriendlyFire))
        {
            const float distance = along(npc.position, .38f);
            if (distance > 0) { best = distance; npcHit = &npc; }
        }
    if (npcHit || monsterHit)
    {
        effect.shotEnd = {m_player.x + forward.x * best, effect.shotStart.y, m_player.z + forward.z * best};
        const auto &defender = npcHit ? npcHit->stats : monsterHit->stats;
        const int damage = CombatStats::PhysicalDamage(stats, defender);
        if (m_playerStats.Wear(PlayerStatus::MainHandSlot, .25f + static_cast<float>(damage) * .02f))
            m_systemMessages.Push(L"[내구도] 활 내구도 0 · 무기 공격력 보너스를 잃었습니다.");
        if (npcHit) HitNightNpc(*npcHit, damage, true);
        else DamageCaveMonster(*monsterHit, damage, effect.shotEnd);
        if (HasEssence(Kind::GoblinArcher))
        {
            bool applied = false;
            if (npcHit && npcHit->hp > 0 && npcHit->essencePoison <= 0)
            {
                npcHit->essencePoison = Essence::PoisonDuration;
                applied = true;
            }
            else if (!npcHit) applied = ApplyEssencePoison(*monsterHit);
            if (applied) m_systemMessages.Push(L"[정수·패시브] 독화살 · 마비독 3초.", SystemMessageKind::Status);
        }
    }
    return true;
}

bool PrototypeWorld::HitEssenceCharge(V before, V after)
{
    const float travel = Distance(before, after);
    if (travel <= .001f)
        return false;
    CaveMonster *hit = nullptr;
    CaveExplorer *explorer = nullptr;
    float best = travel + .75f;
    for (auto &monster : m_caveMonsters)
    {
        if (!monster.active || monster.hp <= 0)
            continue;
        const float along = Facing(before, monster.position, m_essenceDashDirection);
        if (along < 0 || along > best)
            continue;
        const float reached = (std::min)(along, travel);
        const V nearest{before.x + m_essenceDashDirection.x * reached, before.y,
                        before.z + m_essenceDashDirection.z * reached};
        if (Distance(nearest, monster.position) > .75f || !CaveCombatSight(before, monster.position))
            continue;
        best = along;
        hit = &monster;
    }
    for (auto &npc : m_caveExplorers)
    {
        if (!npc.hostile || npc.hp <= 0) continue;
        const float along = Facing(before, npc.position, m_essenceDashDirection);
        if (along < 0 || along > best) continue;
        const float reached = (std::min)(along, travel);
        const V nearest{before.x + m_essenceDashDirection.x * reached, before.y,
                        before.z + m_essenceDashDirection.z * reached};
        if (Distance(nearest, npc.position) > .75f || !CaveCombatSight(before, npc.position)) continue;
        best = along;
        explorer = &npc;
    }
    if (!hit && !explorer)
        return false;
    const float contactDistance = (std::clamp)(best - .75f, 0.f, travel);
    m_player = before;
    MovePlayer(m_essenceDashDirection.x * contactDistance, m_essenceDashDirection.z * contactDistance, false);
    if (explorer)
    {
        HitNightNpc(*explorer, CombatStats::PhysicalDamage(m_playerStats.Combat(), explorer->stats), true);
        if (explorer->hp > 0)
        {
            const V next{explorer->position.x + m_essenceDashDirection.x * .8f, explorer->position.y,
                         explorer->position.z + m_essenceDashDirection.z * .8f};
            if (m_caveLayout.ClearWalk({explorer->position.x, explorer->position.z}, {next.x, next.z}, .32f))
                explorer->position = next;
        }
    }
    else
    {
        DamageCaveMonster(*hit, CombatStats::PhysicalDamage(m_playerStats.Combat(), hit->stats), hit->position);
        if (hit->hp > 0) hit->knockbackScale = 1.5f;
    }
    ShowEssenceEffect(explorer ? explorer->position : hit->position,1.9f,EssenceFx::Wave,true);
    m_systemMessages.Push(L"[정수·액티브] 들이받기 적중.");
    return true;
}

void PrototypeWorld::BuildFieldEssenceEffects()
{
    const auto &effect = m_caveEssenceEffects;
    if (effect.shotUntil > m_essenceTime)
    {
        V a = effect.shotStart, b = effect.shotEnd;
        a.y += .035f;
        b.y += .035f;
        Quad(effect.shotStart, effect.shotEnd, b, a, {1.f, .83f, .44f, .85f}, false);
    }
    if (HasEssence(Kind::Deathfiend) && effect.summonExpires > m_essenceTime)
        for (const auto &summon : effect.ghouls)
        {
            const float afterStrike = summon.nextStrike - m_essenceTime - .7f;
            const auto pose = MonsterAttack::Sample(2, afterStrike > 0 ? 2 : 0, .4f + afterStrike);
            const float stride = summon.moving ? std::sin(summon.stride) * .18f : 0.f;
            const CombatModels::Instance instance{summon.position.x, summon.position.y, summon.position.z, .85f,
                std::cos(summon.heading), std::sin(summon.heading),
                {pose.lean, pose.crouch, pose.twist, stride},
                {pose.leftPitch, pose.rightPitch, pose.leftRoll, pose.rightRoll}, {.8f, 0, 0, 0}, {}};
            if (!m_renderer.QueueCombatMonster(CombatModels::Ghoul, instance))
                Box(summon.position, .55f, .45f, 1.4f, {.55f, .72f, .84f, 1}, summon.heading);
        }
    if (HasEssence(Kind::CorruptedGnome) && effect.activeUntil > m_essenceTime)
    {
        // A translucent body at the exact AI lure point.
        Cylinder(effect.decoy, .30f, 1.25f, {.73f, .67f, .50f, .40f}, 12);
        V head = effect.decoy;
        head.y += 1.25f;
        Cylinder(head, .24f, .42f, {.88f, .82f, .68f, .52f}, 10);
    }
}

void PrototypeWorld::DrawEssenceSign(V position, const wchar_t *label, Color color)
{
    auto p = Project(position);
    const float width = static_cast<float>(m_renderer.Width()), height = static_cast<float>(m_renderer.Height());
    if (width < 320.f || height < 280.f)
        return;
    const float cx = width * .5f, cy = height * .5f;
    const float edge = (std::max)(std::abs(p.x - cx) / (cx - 92.f), std::abs(p.y - cy) / (cy - 122.f));
    if (edge > 1.f)
        p = {cx + (p.x - cx) / edge, cy + (p.y - cy) / edge};
    m_renderer.Polygon({{p.x, p.y - 4.f}, {p.x + 4.f, p.y}, {p.x, p.y + 4.f}, {p.x - 4.f, p.y}}, color);
    if (*label) m_renderer.Text(p.x + 6.f, p.y - 7.f, label, color, 12, 200);
}

void PrototypeWorld::DrawFieldEssenceHud()
{
    const auto &effect = m_caveEssenceEffects;
    if (HasEssence(Kind::WallMole) && effect.activeUntil > m_essenceTime)
        for (size_t i = 0; i < effect.signCount; ++i)
        {
            const auto &sign = effect.signs[i];
            DrawEssenceSign(sign.position, sign.expires >= 12.f ? L"열린 통로" : L"막힌 방향",
                            sign.expires >= 12.f ? StatusColor : TrackingColor);
        }
    if (HasEssence(Kind::GiantBladeWolf))
    {
        for (const auto &sign : effect.signs)
            if (sign.expires > m_essenceTime) DrawEssenceSign(sign.position, L"", TrackingColor);
        constexpr float BleedingScentRange = Essence::TrackDetailRange * 1.5f;
        for (const auto &monster : m_caveMonsters)
            if (monster.hp > 0 && monster.essenceBleedTicks > 0 && Distance(m_player, monster.position) <= BleedingScentRange)
                DrawEssenceSign(monster.position, L"피 냄새", TrackingColor);
        for (const auto &npc : m_caveExplorers)
            if (npc.hp > 0 && npc.essenceBleedTicks > 0 && Distance(m_player, npc.position) <= BleedingScentRange)
                DrawEssenceSign(npc.position, L"피 냄새", TrackingColor);
    }
    if (HasEssence(Kind::WallMole) || HasEssence(Kind::Banshee))
        for (const auto &monster : m_caveMonsters)
        {
            if (!monster.active || monster.hp <= 0) continue;
            if (HasEssence(Kind::WallMole) && monster.moving && Distance(m_player, monster.position) <= 6.f)
                DrawEssenceSign(monster.position, L"진동", StatusColor);
            if (HasEssence(Kind::Banshee) && monster.essenceRevealedUntil > m_essenceTime)
                DrawEssenceSign(monster.position, L"메아리", StatusColor);
        }
    if (HasEssence(Kind::WallMole) || HasEssence(Kind::Kobold))
        for (const auto &npc : m_caveExplorers)
        {
            if (npc.hp <= 0) continue;
            const float distance = Distance(m_player, npc.position);
            if (HasEssence(Kind::WallMole) && npc.profile.moving && distance <= 6.f)
                DrawEssenceSign(npc.position, L"진동", StatusColor);
            if (HasEssence(Kind::Kobold) && npc.guildPartySlot && distance <= 8.f && npc.hp <= npc.stats.MaxHp() / 4)
                DrawEssenceSign(npc.position, npc.profile.name.c_str(), TrackingColor);
        }
}
