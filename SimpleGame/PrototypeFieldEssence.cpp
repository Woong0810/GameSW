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
    const auto *definition = &Essence::For(kind);
    return m_crystalCave && std::find(m_absorbedEssences.begin(), m_absorbedEssences.end(), definition) != m_absorbedEssences.end();
}

void PrototypeWorld::ResetCaveEssenceEffects(bool keepCooldown)
{
    for (auto &effect : m_caveEssenceEffects)
    {
        const float readyAt = keepCooldown ? effect.readyAt : 0.f;
        effect = {};
        effect.readyAt = readyAt;
        effect.lastHurt = m_essenceTime;
    }
    m_caveBowShot = {};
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

MonsterAttack::Profile PrototypeWorld::CaveMonsterAbilityProfile(const CaveMonster &monster) const
{
    using Essence::MonsterKind;
    switch (MonsterKind(monster.spawn.monster, monster.visual))
    {
    case Kind::Goblin:
        if (monster.sleepTrap >= m_caveTraps.size() || m_caveTraps[monster.sleepTrap].triggered)
            return {2.5f, .75f, .9f};
        return {};
    case Kind::Deathfiend: return {9.f, 1.1f, 1.f};
    case Kind::Sandman: return {Essence::SandGustRange, .7f, 1.f};
    case Kind::StoneGolem: return {6.f, 1.f, 1.f};
    case Kind::Banshee: return {4.f, .8f, .9f};
    case Kind::Megalith: return {2.5f, .85f, 1.f};
    case Kind::ChimeraWolf: return {2.5f, .7f, 1.f};
    case Kind::Vulkar: return {4.f, .8f, 1.f};
    case Kind::BladeWolf: return {2.5f, .6f, .8f};
    case Kind::Ghoul: return {Essence::ClawRange, .65f, .75f};
    case Kind::SaberTiger: return {2.3f, .6f, .8f};
    default: return {};
    }
}

void PrototypeWorld::StartCaveMonsterAbility(CaveMonster &monster)
{
    const auto kind = Essence::MonsterKind(monster.spawn.monster, monster.visual);
    monster.essenceCasting = true;
    float cooldown = 15.f;
    switch (kind)
    {
    case Kind::Deathfiend: cooldown = 60.f; break;
    case Kind::StoneGolem: cooldown = 30.f; break;
    case Kind::Sandman: cooldown = 20.f; break;
    default: break;
    }
    monster.nextMonsterAbility = m_essenceTime + cooldown;
    if (HasEssence(Kind::Banshee)) monster.essenceRevealedUntil = m_essenceTime + 2.f;
}

void PrototypeWorld::ResolveCaveMonsterAbility(CaveMonster &monster, CaveExplorer *target)
{
    const auto kind = Essence::MonsterKind(monster.spawn.monster, monster.visual);
    if (kind == Kind::Deathfiend)
    {
        monster.summonPending = true;
        return;
    }
    if (kind == Kind::Goblin)
    {
        const auto owner = static_cast<size_t>(&monster-m_caveMonsters.data());
        monster.sleepTrap = AddCaveTrap(owner,monster.sleepTrap);
        return;
    }
    if (kind == Kind::Megalith)
    {
        const auto reached = [&](V position) {
            return Distance(monster.position,position) <= 2.5f && CaveCombatSight(monster.position,position);
        };
        for (auto &npc : m_caveExplorers)
            if (npc.hp > 0 && !npc.waitingProtected && npc.hitTime <= 0 && reached(npc.position))
            {
                HitNightNpc(npc,CombatStats::PhysicalDamage(monster.stats,npc.stats),false);
                npc.essenceDisabledUntil = (std::max)(npc.essenceDisabledUntil,m_essenceTime+1.f);
            }
        if (!m_debugInvulnerable && !ArcherHiddenFrom(monster) && m_caveInvulnerability <= 0 && reached(m_player))
        {
            ReceiveMonsterAttack(monster,false);
            m_cavePlayerDisabledUntil = (std::max)(m_cavePlayerDisabledUntil,m_essenceTime+1.f);
        }
        return;
    }
    if (!target && m_debugInvulnerable) return;
    if (kind == Kind::Sandman)
    {
        if (target)
        {
            PushCaveSandTarget(target->position, monster.position, .6f);
            target->attackPhase = 0;
            target->route.clear();
            target->routeAfter = 0;
        }
        else
        {
            PushCaveSandTarget(m_player, monster.position, .6f);
            CancelPlayerAttack();
            WakePlayer(L"모래바람에 잠에서 깼습니다.");
        }
        m_systemMessages.Push(L"[샌드맨] 모래바람 · 밀쳐내기.", SystemMessageKind::Status);
        return;
    }
    if (kind == Kind::Banshee)
    {
        if (!target)
        {
            m_cavePlayerSilencedUntil = m_essenceTime + 2.f;
            EndEssenceCamouflage();
            m_systemMessages.Push(L"[벤시] 메아리 · 2초간 정수를 발동할 수 없습니다.", SystemMessageKind::Status);
        }
        return;
    }
    if (kind != Kind::StoneGolem && kind != Kind::ChimeraWolf)
    {
        V &position = target ? target->position : m_player;
        const bool charge = kind == Kind::Vulkar || kind == Kind::BladeWolf;
        if (charge)
        {
            const float dx = position.x - monster.position.x, dz = position.z - monster.position.z;
            const float distance = std::hypot(dx, dz);
            const float advance = (std::max)(0.f, distance - 1.4f);
            const V end{monster.position.x + dx * advance / (std::max)(distance,.001f), monster.position.y,
                        monster.position.z + dz * advance / (std::max)(distance,.001f)};
            if (!m_caveLayout.ClearWalk({monster.position.x,monster.position.z},{end.x,end.z},1.25f)) return;
            monster.position = end;
            monster.route.clear();
        }
        if (target)
        {
            HitNightNpc(*target, CombatStats::PhysicalDamage(monster.stats, target->stats), false);
            if (target->hp > 0 && (kind == Kind::Ghoul || kind == Kind::SaberTiger))
            {
                target->essenceBleedTicks = Essence::BleedTicks;
                target->essenceBleedTick = 1.f;
            }
        }
        else ReceiveMonsterAttack(monster);
        if (kind == Kind::Vulkar)
            PushCaveSandTarget(position, monster.position, .6f);
        return;
    }
    const bool stone = kind == Kind::StoneGolem;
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

void PrototypeWorld::UpdateCaveMonsterSummons()
{
    constexpr size_t maxSummons = 12;
    size_t slots = 0;
    for (auto &summon : m_caveMonsters)
    {
        if (!summon.summonedBy) continue;
        ++slots;
        if (summon.hp <= 0) continue;
        const bool ownerPresent = std::any_of(m_caveMonsters.begin(), m_caveMonsters.end(), [&](const auto &owner) {
            return owner.spawn.id == summon.summonedBy && owner.hp > 0 && owner.active;
        });
        if (ownerPresent && m_essenceTime < summon.summonUntil) continue;
        summon.hp = 0;
        summon.active = false;
        summon.attackPhase = 0;
        if (summon.actor) m_sceneGraph.SetEnabled(summon.actor, false);
    }

    const size_t casterCount = m_caveMonsters.size();
    for (size_t index = 0; index < casterCount; ++index)
    {
        auto &caster = m_caveMonsters[index];
        if (!caster.summonPending) continue;
        caster.summonPending = false;
        if (caster.hp <= 0) continue;
        const auto owner = caster.spawn.id;
        const auto target = caster.companionTarget;
        const auto origin = caster.position;
        const auto heading = caster.heading;
        const auto prey = caster.target;
        unsigned spawned = 0;
        for (int i = 0; i < 8 && spawned < 2; ++i)
        {
            const float angle = heading + static_cast<float>(i) * .785398f;
            const V position{origin.x + 3.f*std::cos(angle),origin.y,origin.z + 3.f*std::sin(angle)};
            if (!m_caveLayout.ClearWalk({origin.x,origin.z},{position.x,position.z},1.25f) ||
                Distance(position,m_player) < 1.8f ||
                std::any_of(m_caveMonsters.begin(),m_caveMonsters.end(),[&](const auto &other) {
                    return other.hp > 0 && Distance(position,other.position) < 1.8f;
                })) continue;
            const auto reusable = std::find_if(m_caveMonsters.begin(),m_caveMonsters.end(),[](const auto &other) {
                return other.summonedBy && other.hp <= 0;
            });
            const size_t slot = static_cast<size_t>(reusable-m_caveMonsters.begin());
            if (slot == m_caveMonsters.size() && slots >= maxSummons) break;
            const auto id = m_nextSummonedMonsterId++;
            auto ghoul = MakeCaveMonster({id,{position.x,position.z},
                CrystalCaveLayout::Monster::Ghoul,9,id},LabyrinthModels::Monster::Count,m_caveFloor == CaveFloor::SecondFloor);
            ghoul.summonedBy = owner;
            ghoul.summonUntil = m_essenceTime + 20.f;
            ghoul.groupBegin = slot;
            ghoul.groupEnd = slot+1;
            ghoul.active = true;
            ghoul.state = CaveMonster::State::Chase;
            ghoul.memory = 5.f;
            ghoul.target = prey;
            ghoul.companionTarget = target;
            if (slot == m_caveMonsters.size())
            {
                m_caveMonsters.push_back(std::move(ghoul));
                ++slots;
            }
            else
            {
                if (reusable->actor) m_sceneGraph.Remove(reusable->actor);
                for (auto &npc : m_caveExplorers)
                {
                    if (npc.preyTarget == slot) npc.preyTarget = static_cast<size_t>(-1);
                    if (npc.attackTarget == slot)
                    {
                        npc.attackTarget = static_cast<size_t>(-1);
                        npc.attackPhase = 0;
                    }
                }
                *reusable = std::move(ghoul);
            }
            ++spawned;
        }
        if (spawned)
            m_systemMessages.Push(L"[데스핀드] 망자의 부름 · 구울 " + std::to_wstring(spawned) + L"마리 소환.",
                                  SystemMessageKind::Status);
    }
}

bool PrototypeWorld::CaveCombatSight(V from, V to) const
{
    return m_caveLayout.ClearSight({from.x, from.z}, {to.x, to.z});
}

bool PrototypeWorld::ArcherStealthActive() const
{
    return HasEssence(Kind::GoblinArcher) && EssenceEffects(Kind::GoblinArcher).activeUntil > m_essenceTime;
}

bool PrototypeWorld::ArcherHiddenFrom(const CaveMonster &monster) const
{
    return ArcherStealthActive() && Distance(m_player,monster.position) > CaveAttackProfile(monster).range;
}

bool PrototypeWorld::CaveArcherConcealed(const CaveMonster &monster) const
{
    return monster.essenceHiddenUntil > m_essenceTime && Distance(m_player,monster.position) > CaveAttackProfile(monster).range;
}

int PrototypeWorld::MitigateCaveMonsterDamage(CaveMonster &monster, int damage, V source, bool melee)
{
    if (damage <= 0 || monster.hp <= 0) return damage;
    if (monster.corrosionUntil > m_essenceTime)
        damage += (std::min)(8, static_cast<int>((std::max)(0.f,monster.stats.physicalResistance)));
    const auto kind = Essence::MonsterKind(monster.spawn.monster, monster.visual);
    if (kind == Kind::Skeleton && monster.essenceDefenseUntil > m_essenceTime)
    {
        monster.essenceDefenseUntil = 0;
        m_systemMessages.Push(L"[스켈레톤] 뼈 갑옷 · 피해를 줄였습니다.");
        return (std::max)(1, static_cast<int>(std::lround(damage * .7f)));
    }
    if (!melee || monster.nextMonsterAbility > m_essenceTime || monster.attackPhase ||
        monster.essenceDisabledUntil > m_essenceTime || monster.essenceSilencedUntil > m_essenceTime)
        return damage;
    if (kind == Kind::CorruptedGnome && monster.hp > damage && monster.hp-damage <= monster.stats.MaxHp()/2)
    {
        const V original = monster.position;
        for (float side : {1.f,-1.f})
        {
            const V step{original.x + side*2.75f*std::cos(monster.heading),original.y,
                         original.z + side*2.75f*std::sin(monster.heading)};
            if (!m_caveLayout.ClearWalk({original.x,original.z},{step.x,step.z},1.25f) ||
                Distance(step,source) < 1.4f) continue;
            monster.afterimage = original;
            monster.afterimageUntil = m_essenceTime + 4.f;
            monster.nextMonsterAbility = m_essenceTime + 20.f;
            monster.position = step;
            m_systemMessages.Push(L"[타락한 노움] 돌가루 허상 · 옆으로 빠져나갔습니다.");
            break;
        }
    }
    const bool front = MonsterAttack::InRange(source.x-monster.position.x,source.z-monster.position.z,
                                              monster.heading,{4.f,0,0});
    if (front && kind == Kind::KoboldShieldbearer)
    {
        monster.nextMonsterAbility = m_essenceTime + 4.f;
        m_systemMessages.Push(L"[코볼트 방패병] 방패로 정면 공격을 막았습니다.");
        return (std::max)(1, damage/2);
    }
    if (front && kind == Kind::GoblinSwordsman)
    {
        // The sword counter has a short tell and still uses the usual range and line checks.
        monster.nextMonsterAbility = m_essenceTime + 15.f;
        monster.attackPhase = 1;
        monster.attackTime = .6f;
        monster.heading = std::atan2(monster.position.x-source.x,source.z-monster.position.z);
        monster.moving = false;
        m_systemMessages.Push(L"[고블린 검사] 받아치기 · 물러나세요.");
        return (std::max)(1, damage/2);
    }
    return damage;
}

float PrototypeWorld::EssenceSightScale(bool playerTarget) const
{
    if (!playerTarget)
        return 1.f;
    float scale = EssenceStealthActive() ? Essence::StillSightScale : 1.f;
    if (HasEssence(Kind::CorruptedGnome) && EssenceEffects(Kind::CorruptedGnome).braced)
        scale *= .75f;
    return scale * (1.f - (std::clamp)(m_playerStats.Value(Essence::Stat::DetectionInterference) * .02f, 0.f, .5f));
}

void PrototypeWorld::PushCaveSandTarget(V &position, V source, float radius) const
{
    const float dx = position.x-source.x, dz = position.z-source.z, length = std::hypot(dx,dz);
    if (length < .001f) return;
    constexpr float step = .25f;
    for (float moved = 0; moved < Essence::SandGustPush; moved += step)
    {
        const V next{position.x+dx/length*step,position.y,position.z+dz/length*step};
        if (!m_caveLayout.ClearWalk({position.x,position.z},{next.x,next.z},radius) ||
            (&position == &m_player && !CanStand(next))) break;
        position = next;
    }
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

bool PrototypeWorld::UseFieldEssenceSkill(Kind kind, V forward, std::wstring &result)
{
    auto &effect = EssenceEffects(kind);
    float cooldown = 20.f;
    V cuePosition = m_player;
    float cueRadius = 1.8f;
    EssenceFx cueShape = EssenceFx::Ring;
    bool cueImpact = false;
    switch (kind)
    {
    case Kind::GoblinArcher:
        effect.activeUntil = m_essenceTime + 12.f;
        m_caveScents.clear();
        m_caveNoiseRadius = 0;
        cooldown = 30.f;
        break;
    case Kind::GoblinSwordsman:
        if (m_playerStats.WeaponKind() != EquipmentKind::Sword)
        {
            m_systemMessages.Push(L"[정수] 받아치기에는 검이 필요합니다.");
            return false;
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
            return false;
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
            return false;
        }
        m_essenceDashDirection = forward;
        m_essenceDashRemaining = 4.f;
        m_essenceDashKind = kind;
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
            return false;
        }
        cooldown = stone ? 30.f : 25.f;
        const float resistance = explorer ? explorer->stats.magicResistance : monster->stats.magicResistance;
        const float duration = stone ? 4.f * (1.f - (std::clamp)(resistance / 30.f, 0.f, 1.f)) : 1.5f;
        if (duration <= 0)
        {
            effect.readyAt = m_essenceTime + cooldown;
            result = L"대상이 진압에 저항함";
            return true;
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
            return false;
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
            return false;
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
            return false;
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
                PushCaveSandTarget(monster.position,m_player,1.25f);
                monster.attackPhase = 0;
                monster.essenceCasting = monster.moving = false;
                monster.route.clear();
                monster.nextDirectCheck = monster.routeTimer = 0;
                monster.hitTime = .25f;
                ++affected;
            }
        for (auto &npc : m_caveExplorers)
            if (npc.hostile && npc.hp > 0 && inGust(npc.position))
            {
                PushCaveSandTarget(npc.position,m_player,.6f);
                npc.attackPhase = 0;
                npc.route.clear();
                npc.routeAfter = 0;
                npc.hitTime = .25f;
                ++affected;
            }
        cueRadius = Essence::SandGustRange;
        cueShape = EssenceFx::Sand;
        cueImpact = affected > 0;
        result = L"밀쳐낸 적 " + std::to_wstring(affected) + L"명";
        break;
    }
    default: return false;
    }
    effect.readyAt = m_essenceTime + cooldown;
    ShowEssenceEffect(kind,cuePosition,cueRadius,cueShape,cueImpact);
    return true;
}

void PrototypeWorld::UpdateFieldEssence(float dt)
{
    if (m_cavePlayerHp <= 0 || m_observing)
        return;
    for (const auto *essence : m_absorbedEssences)
        if (essence)
            UpdateFieldEssence(essence->kind, dt);
}

void PrototypeWorld::UpdateFieldEssence(Kind kind, float dt)
{
    auto &effect = EssenceEffects(kind);
    switch (kind)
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
                        MonsterStatus::AlliedGhoul, target->stats), target->position);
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
            (kind == Kind::Megalith ? 1.5f : 2.f))
        {
            if (kind == Kind::CorruptedGnome)
            {
                // The surrounding cave wall and authored boulders both count as rock cover.
                bool rock = !m_caveLayout.Walkable(m_player.x, m_player.z, 1.5f);
                if (!rock)
                    for (const auto &landmark : m_caveLayout.LandmarksIn(
                        {m_player.x-5.f,m_player.z-5.f},{m_player.x+5.f,m_player.z+5.f}))
                        if (landmark.kind == CrystalCaveLayout::LandmarkKind::Boulder &&
                            std::hypot(landmark.position.x - m_player.x, landmark.position.z - m_player.z) < landmark.radius + 1.25f)
                        { rock = true; break; }
                effect.braced = rock;
                if (!rock) effect.stationarySince = m_essenceTime - 1.5f;
            }
            else
                effect.braced = true;
            if (effect.braced)
                m_systemMessages.Push(std::wstring(L"[정수·패시브] ") + Essence::For(kind).passive + L" 준비.");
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
    float bonus = 1.f;
    const auto applyBonus = [&](Kind kind, float multiplier) {
        bonus *= multiplier;
        auto &effect = EssenceEffects(kind);
        if (effect.feedbackUntil <= m_essenceTime)
        {
            effect.feedbackUntil = m_essenceTime + .7f;
            m_systemMessages.Push(std::wstring(L"[정수·패시브] ") + Essence::For(kind).passive + L" 적중.");
        }
    };
    if (HasEssence(Kind::GoblinSwordsman) && m_playerAttackKind == EquipmentKind::Sword && outerThird)
        applyBonus(Kind::GoblinSwordsman, 1.10f);
    if (HasEssence(Kind::SaberTiger) && unaware)
        applyBonus(Kind::SaberTiger, 1.20f);
    if (HasEssence(Kind::ChimeraWolf))
    {
        auto &effect = EssenceEffects(Kind::ChimeraWolf);
        const bool same = effect.comboIsNpc == (npcId != 0) && (npcId ? effect.comboNpc == npcId :
            effect.comboId == monsterId && effect.comboGeneration == generation);
        if (!same) effect.comboHits = 0;
        effect.comboIsNpc = npcId != 0;
        effect.comboNpc = npcId;
        effect.comboId = monsterId;
        effect.comboGeneration = generation;
        if (++effect.comboHits == 3)
        {
            applyBonus(Kind::ChimeraWolf, 1.15f);
            effect.comboHits = 0;
        }
    }
    return static_cast<int>(std::lround(static_cast<float>(damage) * bonus));
}

void PrototypeWorld::ApplyFieldEssenceOnHit(CaveMonster &monster)
{
    auto &tiger = EssenceEffects(Kind::SaberTiger);
    if (HasEssence(Kind::SaberTiger) && tiger.activeUntil > m_essenceTime)
    {
        tiger.activeUntil = 0;
        ShowEssenceEffect(Kind::SaberTiger,monster.position,1.45f,EssenceFx::Slash,true);
        if (ApplyEssenceBleed(monster))
            m_systemMessages.Push(L"[정수·액티브] 깊은 상처 · 출혈.");
    }
    auto &vulkar = EssenceEffects(Kind::Vulkar);
    if (HasEssence(Kind::Vulkar) && vulkar.runCharged)
    {
        vulkar.runCharged = false;
        vulkar.straightRun = 0;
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
    monster.essenceLastHit = m_essenceTime;
    monster.essenceHiddenUntil = 0;
    if (monster.essenceBreaksOnDamage)
    {
        monster.essenceBreaksOnDamage = false;
        monster.essenceDisabledUntil = 0;
    }
}

int PrototypeWorld::EssenceIncomingDamage(int damage)
{
    if (damage <= 0)
        return damage;
    auto &armor = EssenceEffects(Kind::Skeleton);
    if (HasEssence(Kind::Skeleton) && armor.activeUntil > m_essenceTime)
    {
        armor.activeUntil = 0;
        ShowEssenceEffect(Kind::Skeleton,m_player,1.4f,EssenceFx::Ring,true);
        damage = (std::max)(1, static_cast<int>(std::lround(static_cast<float>(damage) * .7f)));
        m_systemMessages.Push(L"[정수·액티브] 뼈 갑옷 · 첫 물리 피해 완화.");
    }
    auto &recovery = EssenceEffects(Kind::Deathfiend);
    recovery.lastHurt = m_essenceTime;
    recovery.healing = 0;
    return damage;
}

bool PrototypeWorld::TryEssenceParry(CaveMonster &attacker)
{
    auto &effect = EssenceEffects(Kind::GoblinSwordsman);
    if (!HasEssence(Kind::GoblinSwordsman) || effect.activeUntil <= m_essenceTime ||
        m_playerStats.WeaponKind() != EquipmentKind::Sword || m_inventory.Stamina().Sleeping() ||
        !ShieldDefense::InFront(attacker.position.x - m_player.x, attacker.position.z - m_player.z, m_facing))
        return false;
    effect.activeUntil = 0;
    const int damage = CombatStats::PhysicalDamage(m_playerStats.AttackCombat(EquipmentKind::Sword), attacker.stats);
    if (attacker.actor || attacker.spawn.id)
        DamageCaveMonster(attacker, damage, attacker.position);
    else if (attacker.explorerSummoner)
    {
        if (auto *owner=FindCaveExplorer(attacker.explorerSummoner)) HitExplorerSummon(*owner,damage);
    }
    else if (auto *npc = FindCaveExplorer(attacker.companionTarget))
        HitNightNpc(*npc, damage, true, &m_player);
    m_caveInvulnerability = PlayerHitReaction::Invulnerability;
    ShowEssenceEffect(Kind::GoblinSwordsman,attacker.position,1.6f,EssenceFx::Slash,true);
    m_systemMessages.Push(L"[정수·액티브] 받아치기 성공.");
    return true;
}

bool PrototypeWorld::TryEssenceCover(CaveExplorer &target, CaveMonster &attacker)
{
    auto &effect = EssenceEffects(Kind::KoboldShieldbearer);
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
    ShowEssenceEffect(Kind::KoboldShieldbearer,target.position,1.6f,EssenceFx::Ring,true);
    m_systemMessages.Push(L"[정수·액티브] 엄호 · " + target.profile.name + L" 앞을 방패로 막았습니다.");
    return true;
}

bool PrototypeWorld::TryCaveBowShot()
{
    if (!m_crystalCave || m_npcPaused || m_caveBowShot.readyAt > m_essenceTime)
        return false;
    if (!m_inventory.SpendAttackStamina(m_playerStats.MaxStamina(), PreservePlayerResources()))
    {
        m_systemMessages.Push(L"[기력] 활을 쏠 기력이 부족합니다.");
        return false;
    }
    auto &shot = m_caveBowShot;
    EndEssenceCamouflage();
    EssenceEffects(Kind::GoblinArcher).activeUntil = 0;
    UpdatePlayerAim();
    const V forward{std::sin(m_facing), 0, std::cos(m_facing)};
    const auto stats = m_playerStats.AttackCombat(EquipmentKind::Bow);
    shot.readyAt = m_essenceTime + .85f / m_inventory.Ailments().AttackScale();
    shot.visibleUntil = m_essenceTime + .16f;
    shot.motionUntil = m_essenceTime + 10.f/30.f;
    shot.start = {m_player.x, m_player.y + 1.4f, m_player.z};
    shot.end = shot.start;
    for (float distance = .25f; distance <= 18.f; distance += .25f)
    {
        const V next{m_player.x + forward.x * distance, shot.start.y, m_player.z + forward.z * distance};
        if (!m_caveLayout.ClearSight({shot.end.x, shot.end.z}, {next.x, next.z}))
            break;
        shot.end = next;
    }
    float best = Distance(shot.start, shot.end);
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
        shot.end = {m_player.x + forward.x * best, shot.start.y, m_player.z + forward.z * best};
        const auto &defender = npcHit ? npcHit->stats : monsterHit->stats;
        const int damage = CombatStats::PhysicalDamage(stats, defender);
        if (m_playerStats.Wear(PlayerStatus::MainHandSlot, .25f + static_cast<float>(damage) * .02f))
            m_systemMessages.Push(L"[내구도] 활 내구도 0 · 무기 공격력 보너스를 잃었습니다.");
        if (npcHit) HitNightNpc(*npcHit, damage, true, &m_player);
        else DamageCaveMonster(*monsterHit, damage, shot.end);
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
    ShowEssenceEffect(Kind::Vulkar,explorer ? explorer->position : hit->position,1.9f,EssenceFx::Wave,true);
    m_systemMessages.Push(L"[정수·액티브] 들이받기 적중.");
    return true;
}

bool PrototypeWorld::BuildCombatProp(CombatModels::Id id, V origin, float yaw, float scale, float alpha)
{
    const auto &mesh = m_renderer.CombatMesh(id);
    const float c = std::cos(yaw), s = std::sin(yaw);
    const auto at = [&](const auto &vertex) -> V {
        const auto &p = vertex.position;
        return {origin.x+(p[0]*c+p[2]*s)*scale,origin.y+p[1]*scale,origin.z+(p[2]*c-p[0]*s)*scale};
    };
    for (size_t i=0; i+2<mesh.size(); i+=3)
    {
        const auto &color = mesh[i].color;
        Tri(at(mesh[i]),at(mesh[i+1]),at(mesh[i+2]),{color[0],color[1],color[2],color[3]*alpha},false);
    }
    return !mesh.empty();
}

void PrototypeWorld::BuildArrowFlight(CombatModels::Id id, V start, V end, float progress, float scale)
{
    if (std::hypot(end.x-start.x,end.z-start.z)<.1f) return;
    const float t = (std::clamp)(progress,0.f,1.f);
    const V arrow{start.x+(end.x-start.x)*t,start.y+(end.y-start.y)*t,start.z+(end.z-start.z)*t};
    BuildCombatProp(id,arrow,std::atan2(end.x-start.x,end.z-start.z),scale);
}

void PrototypeWorld::BuildFieldEssenceEffects()
{
    BuildExplorerSkillAssets();
    for (const auto &monster : m_caveMonsters)
        if (monster.active && monster.arrowUntil > m_essenceTime)
        {
            const V start{monster.position.x,monster.position.y+.94f,monster.position.z};
            const V end{monster.arrowEnd.x,monster.arrowEnd.y+1.14f,monster.arrowEnd.z};
            BuildArrowFlight(CombatModels::CommonArrow,start,end,1.f-(monster.arrowUntil-m_essenceTime)/.22f,.66f);
        }
    const auto &shot = m_caveBowShot;
    if (shot.visibleUntil > m_essenceTime)
    {
        const float progress = 1.f-(shot.visibleUntil-m_essenceTime)/.16f;
        BuildArrowFlight(CombatModels::CommonArrow,shot.start,shot.end,progress,1.f);
        if (HasEssence(Kind::GoblinArcher))
            BuildArrowFlight(CombatModels::PoisonArrowFx,shot.start,shot.end,progress,1.f);
        V a = shot.start, b = shot.end;
        a.y += .035f;
        b.y += .035f;
        Quad(shot.start, shot.end, b, a, {1.f, .83f, .44f, .85f}, false);
    }
    const auto &summons = EssenceEffects(Kind::Deathfiend);
    if (HasEssence(Kind::Deathfiend) && summons.summonExpires > m_essenceTime)
        for (const auto &summon : summons.ghouls)
        {
            const float opening = summons.summonExpires - m_essenceTime - 19.3f;
            if (opening > 0.f)
                BuildCombatProp(CombatModels::GhoulSummonFx,summon.position,-summon.heading,1.f,opening/.7f);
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
    const auto &decoy = EssenceEffects(Kind::CorruptedGnome);
    if (HasEssence(Kind::CorruptedGnome) && decoy.activeUntil > m_essenceTime)
    {
        if (BuildCombatProp(CombatModels::GnomeDecoy,decoy.decoy,m_facing,1.f,.58f+.09f*std::sin(m_essenceTime*8.f)))
            return;
        // A translucent body at the exact AI lure point.
        Cylinder(decoy.decoy, .30f, 1.25f, {.73f, .67f, .50f, .40f}, 12);
        V head = decoy.decoy;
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
    const auto &effect = EssenceEffects(Kind::WallMole);
    if (HasEssence(Kind::WallMole) && effect.activeUntil > m_essenceTime)
        for (size_t i = 0; i < effect.signCount; ++i)
        {
            const auto &sign = effect.signs[i];
            DrawEssenceSign(sign.position, sign.expires >= 12.f ? L"열린 통로" : L"막힌 방향",
                            sign.expires >= 12.f ? StatusColor : TrackingColor);
        }
    if (HasEssence(Kind::GiantBladeWolf))
    {
        for (const auto &sign : EssenceEffects(Kind::GiantBladeWolf).signs)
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
