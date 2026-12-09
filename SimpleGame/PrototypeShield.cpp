#include "stdafx.h"
#include "PrototypeWorld.h"
#include "UiAssets.h"
#include <algorithm>
#include <cmath>
#include <utility>

void PrototypeWorld::ReceiveMonsterAttack(CaveMonster &monster, bool parryable, bool inflictsAilments)
{
    if (m_debugInvulnerable) return;
    using namespace PlayerStatus;
    if (parryable && TryEssenceParry(monster)) return;
    const auto playerStats = m_playerStats.Combat();
    int damage = CombatStats::PhysicalDamage(monster.stats, playerStats);
    float knockback = 1.f;
    const auto *shield = m_playerStats.Equipped(OffHandSlot);
    const bool guarded = !m_inventory.Stamina().Sleeping() && m_playerSleepBlend <= .05f && ActorActive(m_playerEquipmentActor) && m_playerStats.ShieldEquipped() &&
        m_playerStats.Durability(OffHandSlot) > 0 &&
        ShieldDefense::InFront(monster.position.x - m_player.x, monster.position.z - m_player.z, m_facing);

    if (guarded)
    {
        // Compare the unmitigated impact with the material, THEN apply personal resistance.
        const auto result = ShieldDefense::Resolve(monster.stats.AttackPower(), shield->material);
        damage = result.damage == 0 ? 0 : (std::max)(1, static_cast<int>(std::lround(
            result.damage - (std::max)(0.f, playerStats.physicalResistance))));
        knockback = result.knockback;
        m_shieldResponseTime = ShieldDefense::ResponseDuration;
        const bool trained = HasEssence(Essence::Kind::KoboldShieldbearer);
        const bool depleted = m_playerStats.Wear(OffHandSlot, result.wear * (trained ? .8f : 1.f));
        auto &guard = EssenceEffects(Essence::Kind::KoboldShieldbearer);
        if (trained && result.wear > 0 && guard.feedbackUntil <= m_essenceTime)
        {
            guard.feedbackUntil = m_essenceTime + 2.f;
            m_systemMessages.Push(L"[정수·패시브] 방패 숙련 · 내구도 소모 감소.");
        }
        m_systemMessages.Push(result.prevented > 0 ?
            L"[방패] " + std::to_wstring(result.prevented) + L" 피해 차단." :
            L"[방패] 소재 한계를 넘는 공격 · 피해를 줄이지 못했습니다.");
        if (depleted)
            m_systemMessages.Push(L"[내구도] 방패 내구도 0 · 장비는 유지되지만 방어 기능을 잃었습니다.",
                                  SystemMessageKind::Status);
    }

    if (damage>0 && m_cavePlayerWard>0)
    {
        m_cavePlayerWard=0;
        damage=(damage+1)/2;
        m_systemMessages.Push(L"[신성 보호막] 공격 피해를 줄였습니다.");
    }
    damage = (std::min)(m_cavePlayerHp, EssenceIncomingDamage(damage));
    if (damage > 0)
    {
        m_cavePlayerHp -= damage;
        StartPlayerHitResponse(monster, damage);
        m_playerKnockbackScale = knockback;
        if (inflictsAilments) ApplyPlayerAilments(monster);
        m_systemMessages.Push(L"피격: " + std::to_wstring(damage) + L" 피해.", SystemMessageKind::Loss);
        if (m_cavePlayerHp > 0 && !m_night.rest && m_inventory.Stamina().Sleeping())
            WakePlayer(L"몬스터의 공격을 받고 잠에서 깼습니다.");
    }
    else
        m_caveInvulnerability = PlayerHitReaction::Invulnerability;
    // Same one-contact immunity for blocks/hits; no extra wear during immunity.
}

void PrototypeWorld::EquipInventoryItem(bool remove)
{
    using namespace PlayerStatus;
    if ((!m_inventoryOpen && m_townService == TownService::None) || m_exchangeOpen ||
        (m_crystalCave && m_cavePlayerHp <= 0))
        return;
    const auto *owned = m_playerStats.FindEquipment(m_selectedEquipment);
    const auto *item = owned ? GearDefinition(owned->id) : nullptr;
    if (!item)
    {
        m_systemMessages.Push(L"소지 장비를 먼저 선택하세요.");
        return;
    }
    const int slot = item->kind == EquipmentKind::Shield ? OffHandSlot : MainHandSlot;
    if (remove && m_playerStats.EquippedInstance(slot) != m_selectedEquipment)
    {
        m_systemMessages.Push(L"선택한 장비는 현재 착용 중이 아닙니다.");
        return;
    }
    auto nextStats = m_playerStats;
    if (!nextStats.EquipInstance(slot, remove ? 0 : m_selectedEquipment))
    {
        m_systemMessages.Push(L"방패는 단독 또는 메이스·망치와만 사용합니다. 반대 손의 장비를 먼저 해제하세요.");
        return;
    }
    if (CarryLoad::Current(m_inventory, nextStats).deciliters > CarryLoad::Capacity(m_inventory, nextStats).deciliters)
    {
        m_systemMessages.Push(L"벗은 장비를 보관할 수납 공간이 부족합니다.", SystemMessageKind::Status);
        return;
    }
    m_playerStats = std::move(nextStats);
    CancelPlayerAttack();
    m_shieldResponseTime = 0;
    m_systemMessages.Push(std::wstring(item->name) + (remove ? L" 착용 해제 · 소지품에 보관" : L" 착용 · 기존 내구도 유지"));
}

void PrototypeWorld::DrawShieldDefenseRange()
{
    if (!m_crystalCave || !m_showHud || m_observing || m_inventory.Stamina().Sleeping() || m_playerSleepBlend > .05f || !ActorActive(m_playerActor) ||
        !ActorActive(m_playerEquipmentActor) || !m_playerStats.ShieldEquipped() || m_cavePlayerHp <= 0)
        return;
    const bool usable = m_playerStats.Durability(PlayerStatus::OffHandSlot) > 0;
    const Color fill = usable ? Color{.2f, .7f, .9f, .16f} : Color{.45f, .45f, .45f, .08f};
    const float angle = std::acos(ShieldDefense::ForwardCos);
    const V centre{m_player.x, m_player.y + .065f, m_player.z};
    const auto edge = [&](int i) {
        const float a = m_facing - angle + 2 * angle * i / 16;
        return V{centre.x + 2.5f * std::sin(a), centre.y, centre.z + 2.5f * std::cos(a)};
    };
    m_renderer.SetDepthWrite(false);
    for (int i = 0; i < 16; ++i)
    {
        const V a = View(centre), b = View(edge(i)), c = View(edge(i + 1));
        const auto point = [&](V v) { return Point{m_renderer.Width() * .5f + v.x * Scale(),
                                                 m_renderer.Height() * .5f + v.y * Scale()}; };
        m_renderer.DepthTriangle(point(a), point(b), point(c), -a.z / 1200.f, -b.z / 1200.f, -c.z / 1200.f, fill);
    }
    m_renderer.SetDepthWrite(true);
}

void PrototypeWorld::DrawShieldHud()
{
    if (!m_crystalCave || !m_showHud || m_inventoryOpen || m_caveMapOpen)
        return;
    const auto *shield = m_playerStats.Equipped(PlayerStatus::OffHandSlot);
    if (m_playerStats.ShieldEquipped())
    {
        const float y = CaveHud::ShieldY+CaveHudOffset();
        UiAssets::Bar(m_renderer,UiAssets::Asset::ui_bar_fill_durability,36,y,140,12,
                      m_playerStats.Durability(PlayerStatus::OffHandSlot)/shield->maxDurability);
        m_renderer.Text(188, y-3, std::wstring(shield->name) + L" · 내구도 " +
                        std::to_wstring(static_cast<int>(std::ceil(m_playerStats.Durability(PlayerStatus::OffHandSlot)))) +
                        (m_inventory.Stamina().Sleeping() || m_playerSleepBlend > .05f ? L" · 수면/기상 중 방어 불가" :
                         m_playerStats.Durability(PlayerStatus::OffHandSlot) > 0 ? L" · 전방 자동 방어" : L" · 방어 불가"),
                        {.56f, .82f, .92f, 1}, 12, (std::min)(340.f,static_cast<float>(m_renderer.Width())-214.f));
    }
}
