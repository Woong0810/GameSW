#include "stdafx.h"
#include "PrototypeWorld.h"
#include <algorithm>
#include <cmath>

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
        m_renderer.Rect(36, 97, width, 10, {.08f, .06f, .06f, .95f});
        m_renderer.Rect(36, 97, width * recent, 10, {.68f, .43f, .16f, .9f});
        m_renderer.Rect(36, 97, width * current, 10, {.68f, .15f, .12f, 1});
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
