#include "stdafx.h"
#include "PrototypeWorld.h"
#include <algorithm>
#include <cmath>

void PrototypeWorld::ReceiveMonsterAttack(const CaveMonster &monster)
{
    using namespace PlayerStatus;
    const auto playerStats = m_playerStats.Combat();
    int damage = CombatStats::PhysicalDamage(monster.stats, playerStats);
    float knockback = 1.f;
    const auto *shield = m_playerStats.Equipped(OffHandSlot);
    const bool guarded = ActorActive(m_playerEquipmentActor) && m_playerStats.ShieldEquipped() &&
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
        const bool depleted = m_playerStats.Wear(OffHandSlot, result.wear);
        m_systemMessages.Push(result.prevented > 0 ?
            L"[방패] " + std::to_wstring(result.prevented) + L" 피해 차단." :
            L"[방패] 소재 한계를 넘는 공격 · 피해를 줄이지 못했습니다.");
        if (depleted)
            m_systemMessages.Push(L"[내구도] 방패 내구도 0 · 장비는 유지되지만 방어 기능을 잃었습니다.",
                                  SystemMessageKind::Status);
    }

    damage = (std::min)(m_cavePlayerHp, damage);
    if (damage > 0)
    {
        m_cavePlayerHp -= damage;
        StartPlayerHitResponse(monster, damage);
        m_playerKnockbackScale = knockback;
        m_systemMessages.Push(L"피격: " + std::to_wstring(damage) + L" 피해.", SystemMessageKind::Loss);
    }
    else
        m_caveInvulnerability = PlayerHitReaction::Invulnerability;
    // Same one-contact immunity for blocks/hits; no extra wear during immunity.
}

void PrototypeWorld::CycleTestEquipment(bool material)
{
    using namespace PlayerStatus;
    if (m_exchangeOpen || (m_crystalCave && m_cavePlayerHp <= 0))
        return;
    const auto *shield = m_playerStats.Equipped(OffHandSlot);
    if (material && !m_playerStats.ShieldEquipped())
    {
        m_systemMessages.Push(L"[테스트 장비] 먼저 방패 조합을 선택하세요.");
        return;
    }
    CancelPlayerAttack();
    m_shieldResponseTime = 0;
    if (material)
    {
        const size_t next = (static_cast<size_t>(shield->material) + 1) % TestShields.size();
        m_playerStats.Equip(OffHandSlot, &TestShields[next]);
    }
    else
    {
        const auto kind = m_playerStats.WeaponKind();
        const size_t selectedMaterial = shield ? static_cast<size_t>(shield->material)
                                              : static_cast<size_t>(ShieldDefense::Material::Steel);
        // Explicit test loadouts; general Equip() still rejects illegal combinations.
        m_playerStats.Equip(MainHandSlot, nullptr);
        m_playerStats.Equip(OffHandSlot, nullptr);
        if (kind == EquipmentKind::Hammer)
            m_playerStats.Equip(MainHandSlot, &TestSword);
        else if (kind == EquipmentKind::Sword)
            m_playerStats.Equip(MainHandSlot, &TestSpear);
        else if (kind == EquipmentKind::Spear)
            m_playerStats.Equip(MainHandSlot, &StartingAxe);
        else
        {
            m_playerStats.Equip(OffHandSlot, &TestShields[selectedMaterial]);
            if (kind == EquipmentKind::None)
                m_playerStats.Equip(MainHandSlot, &TestMace);
            else if (kind == EquipmentKind::Mace)
                m_playerStats.Equip(MainHandSlot, &TestHammer);
        }
    }
    const auto *main = m_playerStats.Equipped(MainHandSlot);
    shield = m_playerStats.Equipped(OffHandSlot);
    m_systemMessages.Push(std::wstring(L"[테스트 장비] ") + (main ? main->name : L"주무기 없음") +
                         L" / " + (shield ? shield->name : L"방패 없음") + L" · 기존 내구도 유지.");
}

void PrototypeWorld::DrawShieldDefenseRange()
{
    if (!m_crystalCave || !m_showHud || m_observing || !ActorActive(m_playerActor) ||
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
        m_renderer.Text(36, 140, std::wstring(shield->name) + L" · 내구도 " +
                        std::to_wstring(static_cast<int>(std::ceil(m_playerStats.Durability(PlayerStatus::OffHandSlot)))) +
                        (m_playerStats.Durability(PlayerStatus::OffHandSlot) > 0 ? L" · 전방 자동 방어" : L" · 방어 불가"),
                        {.56f, .82f, .92f, 1}, 14, 650);
}
