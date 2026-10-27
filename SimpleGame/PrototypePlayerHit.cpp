#include "stdafx.h"
#include "PrototypeWorld.h"
#include "UiAssets.h"
#include <algorithm>
#include <cmath>
#include <random>

void PrototypeWorld::ApplyPlayerAilments(const CaveMonster &monster)
{
    using Kind = PlayerAilments::Kind;
    using Stat = PlayerStatus::Stat;
    const auto type = monster.spawn.monster;
    if (m_cavePlayerHp <= 0 || (type != CrystalCaveLayout::Monster::Goblin && type != CrystalCaveLayout::Monster::BladeWolf))
        return;
    const PlayerAilments::Resistance resistance{m_playerStats.Value(Stat::PhysicalResistance),
        m_playerStats.Value(Stat::NaturalRecovery), m_playerStats.Value(Stat::PoisonResistance)};
    static std::mt19937 random(std::random_device{}());
    std::uniform_real_distribution<float> roll(0.f, 1.f);
    for (const auto kind : {Kind::Bleeding, Kind::ParalyticPoison})
    {
        if (kind == Kind::ParalyticPoison && type != CrystalCaveLayout::Monster::Goblin) continue;
        const bool wasActive = m_inventory.Ailments().Active(kind);
        if (m_inventory.InflictAilment(kind, resistance, roll(random)) && !wasActive)
            m_systemMessages.Push(kind == Kind::Bleeding ? L"[출혈] 지속 피해 · 붕대로 지혈하세요." :
                L"[마비독] 이동·공격 속도 감소 · 약초로 치료하세요.", SystemMessageKind::Status);
    }
}

void PrototypeWorld::UpdatePlayerAilments(float dt)
{
    const int before = m_cavePlayerHp;
    m_inventory.AdvanceAilments(dt, m_crystalCave && !m_observing && !m_npcPaused && ActorActive(m_playerActor),
        m_cavePlayerHp, m_playerStats.MaxHp());
    if (m_cavePlayerHp < before)
    {
        m_playerLastDamage = before - m_cavePlayerHp;
        m_playerDamageNumberTime = PlayerHitReaction::NumberDuration;
        m_playerDamagePosition = {m_player.x, m_player.y + CharacterDimensions::PlayerHeight + .3f, m_player.z};
    }
    if (before > 0 && m_cavePlayerHp <= 0)
    {
        CancelPlayerAttack();
        m_inventoryOpen = m_caveMapOpen = false;
        m_playerWalkBlend = m_playerRunBlend = 0;
        m_systemMessages.Push(L"[사망] 출혈로 쓰러졌습니다. R로 도시 복귀.", SystemMessageKind::Status);
    }
}

void PrototypeWorld::StartPlayerHitResponse(const CaveMonster &monster, int damage)
{
    const float dx = m_player.x - monster.position.x, dz = m_player.z - monster.position.z;
    const float length = std::hypot(dx, dz);
    m_playerHitDirection = {length > .001f ? dx / length : -std::sin(monster.heading), 0,
                            length > .001f ? dz / length : std::cos(monster.heading)};
    m_playerHitTime = PlayerHitReaction::RecoilDuration;
    m_playerKnockbackTime = PlayerHitReaction::KnockbackDuration;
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
        m_systemMessages.Push(L"사망했습니다. R로 도시로 복귀하세요.", SystemMessageKind::Status);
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
        const float width = (std::min)(280.f, w - 72.f);
        const float maximum = static_cast<float>(m_playerStats.MaxHp());
        const float current = (std::clamp)(m_cavePlayerHp / maximum, 0.f, 1.f);
        const float recent = m_playerDamageNumberTime > 0 ?
            (std::clamp)((m_cavePlayerHp + m_playerLastDamage) / maximum, current, 1.f) : current;
        UiAssets::Draw(m_renderer,UiAssets::Asset::ui_hud_status_panel,24,88,(std::min)(520.f,w-48.f),176);
        UiAssets::Bar(m_renderer,UiAssets::Asset::ui_bar_fill_hp,36,97,width,14,current,1,{1,1,1,1},recent);
        const float satiety = static_cast<float>(m_inventory.Survival().Satiety());
        const bool hungry = satiety <= 30;
        m_renderer.Text(36 + width + 10, 91, L"HP " + std::to_wstring(m_cavePlayerHp) + L"/" +
            std::to_wstring(m_playerStats.MaxHp()), {.9f,.8f,.8f,1}, 13, 160);
        const auto &stamina = m_inventory.Stamina();
        const int staminaMaximum = m_playerStats.MaxStamina();
        const bool exhausted = !stamina.CanMove(staminaMaximum);
        UiAssets::Bar(m_renderer,UiAssets::Asset::ui_bar_fill_stamina,36,119,width,14,
                      static_cast<float>(stamina.Ratio(staminaMaximum)),1,exhausted ? Color{1,.65f,.55f,1} : Color{1,1,1,1});
        m_renderer.Text(36 + width + 10,113,L"기력 " + std::to_wstring(static_cast<int>(stamina.Current(staminaMaximum))) +
            L"/" + std::to_wstring(staminaMaximum) + (exhausted ? L" · 탈진" : L""),{.75f,.85f,.95f,1},13,180);
        UiAssets::Bar(m_renderer,UiAssets::Asset::ui_bar_fill_satiety,36,141,width,14,satiety/100.f,
                      1,hungry ? Color{1,.84f,.7f,1} : Color{1,1,1,1});
        m_renderer.Text(36 + width + 10, 135, L"포만감 " + std::to_wstring(static_cast<int>(std::ceil(satiety))) +
            L"/100", {.9f,.8f,.55f,1}, 13, 180);
        DrawUiStatusIcons(HudStatusX,HudStatusY,HudStatusSize);
        UiAssets::Draw(m_renderer,UiAssets::GoodIcon(TownGoods::Id::MagicTorch,m_inventory.TorchLit()),
                       36,234,20,20);
        m_renderer.Text(62, 239, std::wstring(L"횃불 ") + (m_inventory.TorchLit() ? L"켬" : L"끔 · Tab에서 켜기") +
            L" · 잔여 " + std::to_wstring(static_cast<int>(std::ceil(m_inventory.TorchFuelMinutes()))) + L"게임 분",
            {.85f,.76f,.49f,1}, 13, 650);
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
        m_renderer.Text(left + 20, h * .36f + 48, L"R · 도시로 복귀", {.9f, .86f, .8f, 1}, 16, width - 40);
    }
}
