#include "stdafx.h"
#include "PrototypeWorld.h"
#include "TownHospitality.h"
#include <algorithm>
#include <cmath>

namespace
{
struct CityLight
{
    Color zenith;
    Color horizon;
    Color ambient;
    float lampStrength;
};

Color BlendColor(Color a, Color b, float t)
{
    return {a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t, 1.f};
}

CityLight CityLightAt(double gameMinutes)
{
    constexpr CityLight night{{.075f, .12f, .24f, 1}, {.16f, .23f, .37f, 1}, {.42f, .53f, .76f, 1}, .48f};
    constexpr CityLight dawn{{.25f, .38f, .61f, 1}, {.68f, .52f, .45f, 1}, {.88f, .78f, .75f, 1}, .28f};
    constexpr CityLight day{{.29f, .53f, .77f, 1}, {.62f, .75f, .86f, 1}, {1.12f, 1.10f, 1.04f, 1}, .12f};
    constexpr CityLight sunset{{.28f, .34f, .56f, 1}, {.82f, .47f, .29f, 1}, {1.02f, .77f, .65f, 1}, .30f};
    struct Phase { float minute; CityLight light; };
    constexpr Phase phases[]{
        {0, night}, {5 * 60, night}, {6 * 60 + 20, dawn}, {8 * 60 + 30, day},
        {16 * 60 + 30, day}, {18 * 60 + 15, sunset}, {20 * 60 + 30, night},
        {TownHospitality::MinutesPerDay, night},
    };
    const float minute = static_cast<float>(std::fmod(gameMinutes, TownHospitality::MinutesPerDay));
    for (size_t i = 1; i < sizeof(phases) / sizeof(phases[0]); ++i)
    {
        const auto &from = phases[i - 1];
        const auto &to = phases[i];
        if (minute > to.minute)
            continue;
        const float progress = (minute - from.minute) / (to.minute - from.minute);
        const float t = progress * progress * (3.f - 2.f * progress);
        return {BlendColor(from.light.zenith, to.light.zenith, t), BlendColor(from.light.horizon, to.light.horizon, t),
                BlendColor(from.light.ambient, to.light.ambient, t),
                from.light.lampStrength + (to.light.lampStrength - from.light.lampStrength) * t};
    }
    return night;
}
}

float PrototypeWorld::Scale() const
{
    return (std::min)(m_renderer.Width() / 460.f, m_renderer.Height() / 340.f) * m_zoom;
}

void PrototypeWorld::RefreshViewBasis()
{
    m_yawCos = std::cos(m_yaw);
    m_yawSin = std::sin(m_yaw);
    m_pitchCos = std::cos(m_pitch);
    m_pitchSin = std::sin(m_pitch);
}

PrototypeWorld::V PrototypeWorld::View(V p) const
{
    const float x = p.x - m_cameraX, z = p.z - m_cameraZ, y = p.y - m_cameraHeight;
    const float right = x * m_yawCos - z * m_yawSin;
    const float forward = x * m_yawSin + z * m_yawCos;
    return {right, forward * m_pitchSin - y * m_pitchCos, forward * m_pitchCos + y * m_pitchSin};
}

Point PrototypeWorld::Project(V p) const
{
    const V v = View(p);
    return {m_renderer.Width() * .5f + v.x * Scale(), m_renderer.Height() * .5f + v.y * Scale()};
}

void PrototypeWorld::DrawBackdrop(Color zenith, Color horizon)
{
    const float w = static_cast<float>(m_renderer.Width()), h = static_cast<float>(m_renderer.Height());

    if (m_crystalCave)
    {
        if (m_caveFloor == CaveFloor::SecondFloor)
        {
            constexpr Color mist[] = {{.14f,.21f,.22f,1},{.21f,.17f,.15f,1},
                                      {.19f,.16f,.24f,1},{.34f,.24f,.15f,1}};
            const auto region = CrystalCaveLayout::SecondFloorRegion({m_cameraX,m_cameraZ});
            const auto color = mist[static_cast<size_t>(region)];
            for (int i = 0; i < 12; ++i)
            {
                const float band = static_cast<float>(i);
                m_renderer.Rect(0, h*band/12.f, w, h/12.f + 1, BlendColor(color,{.07f,.085f,.10f,1},band/18.f));
            }
        }
        else
            m_renderer.Rect(0, 0, w, h, {.003f, .005f, .009f, 1});
        return;
    }

    for (int i = 0; i < 32; ++i)
    {
        const float t = i / 31.f;
        m_renderer.Rect(0, h * i / 32.f, w, h / 32.f + 1, BlendColor(zenith, horizon, t));
    }

    if (m_atmosphere && !m_scaleStudy && !m_layoutStudy)
    {
        m_renderer.Glow({w * .85f, h * .05f}, w * .5f, h * .65f, {.36f, .44f, .59f, .12f});

        for (int i = 0; i < 10; ++i)
        {
            const float x = w * (i * .14f - .1f), y = h * (.12f + .04f * std::sin(i * 1.7f));
            m_renderer.Glow({x, y}, w * .13f, h * .06f, {.30f, .36f, .43f, .12f});
        }
    }
}

void PrototypeWorld::DrawPlayerAttackTrail()
{
    if (m_playerAttackTime <= 0 || !m_playerAttackPathReady || m_observing || !ActorActive(m_playerActor))
        return;

    const float elapsed = PlayerAttack::Elapsed(m_playerAttackTime);
    const float from = (std::max)(PlayerAttack::StrikeBegin, elapsed - PlayerAttack::TrailLifetime);
    const float to = (std::min)(PlayerAttack::StrikeEnd, elapsed);
    if (to <= from)
        return;

    const float scale = Scale(), halfWidth = m_renderer.Width() * .5f, halfHeight = m_renderer.Height() * .5f;
    const auto view = [&](PlayerAttack::Vec p) { return View({p.x, p.y, p.z}); };
    const auto triangle = [&](PlayerAttack::Vec a, PlayerAttack::Vec b, PlayerAttack::Vec c, Color color) {
        const V A = view(a), B = view(b), C = view(c);
        m_renderer.DepthTriangle({halfWidth + A.x * scale, halfHeight + A.y * scale},
                                 {halfWidth + B.x * scale, halfHeight + B.y * scale},
                                 {halfWidth + C.x * scale, halfHeight + C.y * scale},
                                 -A.z / 1200.f, -B.z / 1200.f, -C.z / 1200.f, color);
    };
    const auto line = [&](PlayerAttack::Vec a, PlayerAttack::Vec b, Color color) {
        const V A = view(a), B = view(b);
        const Point p{halfWidth + A.x * scale, halfHeight + A.y * scale};
        const Point q{halfWidth + B.x * scale, halfHeight + B.y * scale};
        const float dx = q.x - p.x, dy = q.y - p.y, length = std::hypot(dx, dy);
        if (length < .0001f)
            return;
        const float x = -dy / length * .8f, y = dx / length * .8f;
        const float da = -A.z / 1200.f, db = -B.z / 1200.f;
        m_renderer.DepthTriangle({p.x + x, p.y + y}, {q.x + x, q.y + y}, {q.x - x, q.y - y}, da, db, db, color);
        m_renderer.DepthTriangle({p.x + x, p.y + y}, {q.x - x, q.y - y}, {p.x - x, p.y - y}, da, db, da, color);
    };

    // Expanded 3D cutting-edge ribbon. Only the small close-front assist has
    // a floor debug shape; old afterimages never cause damage.
    // One transparent batch, depth tested against the opaque world and actors.
    m_renderer.SetDepthWrite(false);
    if (m_showHud && m_playerAttackTo > m_playerAttackFrom)
    {
        const PlayerAttack::Vec origin{m_player.x, m_player.y + .055f, m_player.z};
        const Color fill{1.f, .23f, .08f, .12f}, border{1.f, .23f, .08f, .7f};
        for (size_t i = 0; i < PlayerAttack::CloseSteps; ++i)
        {
            triangle(origin, m_playerAttackCloseEdges[i], m_playerAttackCloseEdges[i + 1], fill);
            line(m_playerAttackCloseEdges[i], m_playerAttackCloseEdges[i + 1], border);
        }
        line(origin, m_playerAttackCloseEdges.front(), border);
        line(origin, m_playerAttackCloseEdges.back(), border);
    }
    for (size_t i = 0; i < PlayerAttack::SweepSteps; ++i)
    {
        PlayerAttack::Blade a{}, b{};
        if (!PlayerAttack::Strip(m_playerAttackPath, i, from, to, a, b))
            continue;
        const float stripEnd = (std::min)(PlayerAttack::SliceTime(i + 1), to);
        const float fade = (std::clamp)(1.f - (elapsed - stripEnd) / PlayerAttack::TrailLifetime, 0.f, 1.f);
        const Color fill{.78f, .88f, 1.f, .42f * fade * fade};
        for (size_t j = 0; j + 1 < PlayerAttack::EdgePoints; ++j)
        {
            triangle(a[j], b[j], b[j + 1], fill);
            triangle(a[j], b[j + 1], a[j + 1], fill);
        }

        // Red outlines show only THIS update's damaging strips. Older blue
        // ribbon is visual history. HUD hidden => clean VFX without debug edges.
        PlayerAttack::Blade hitA{}, hitB{};
        if (m_showHud && PlayerAttack::Strip(m_playerAttackPath, i, m_playerAttackFrom, m_playerAttackTo, hitA, hitB))
        {
            const Color border{1.f, .23f, .08f, .85f};
            line(hitA.front(), hitB.front(), border);
            line(hitA.back(), hitB.back(), border);
            for (size_t j = 0; j + 1 < PlayerAttack::EdgePoints; ++j)
            {
                line(hitA[j], hitA[j + 1], border);
                line(hitB[j], hitB[j + 1], border);
            }
        }
    }
    m_renderer.SetDepthWrite(true);
}

void PrototypeWorld::DrawCaveMonsterAttackRanges()
{
    if (!m_crystalCave || !m_showHud)
        return;

    // Fixed nearest-eight list; no frame allocations or full-population LOS checks.
    std::array<CaveMonster *, MonsterAttack::RangeCapacity> nearby{};
    size_t count = 0;
    const auto distanceSquared = [&](const CaveMonster *monster) {
        const float dx = monster->position.x - m_player.x, dz = monster->position.z - m_player.z;
        return dx * dx + dz * dz;
    };
    for (auto &monster : m_caveMonsters)
    {
        if (monster.hp <= 0 || !monster.active || monster.state == CaveMonster::State::Hidden ||
            distanceSquared(&monster) > 24.f * 24.f)
            continue;
        const Point centre = Project(monster.position);
        const float margin = Scale() * MonsterAttack::Profiles[static_cast<int>(monster.spawn.monster)].range;
        if (centre.x < -margin || centre.x > m_renderer.Width() + margin ||
            centre.y < -margin || centre.y > m_renderer.Height() + margin)
            continue;
        size_t slot = 0;
        while (slot < count && distanceSquared(nearby[slot]) <= distanceSquared(&monster))
            ++slot;
        if (slot >= nearby.size())
            continue;
        if (count < nearby.size())
            ++count;
        for (size_t i = count - 1; i > slot; --i)
            nearby[i] = nearby[i - 1];
        nearby[slot] = &monster;
    }
    if (!count)
        return;

    const float scale = Scale(), halfWidth = m_renderer.Width() * .5f, halfHeight = m_renderer.Height() * .5f;
    const auto triangle = [&](V a, V b, V c, Color color) {
        const V A = View(a), B = View(b), C = View(c);
        m_renderer.DepthTriangle({halfWidth + A.x * scale, halfHeight + A.y * scale},
                                 {halfWidth + B.x * scale, halfHeight + B.y * scale},
                                 {halfWidth + C.x * scale, halfHeight + C.y * scale},
                                 -A.z / 1200.f, -B.z / 1200.f, -C.z / 1200.f, color);
    };
    const auto line = [&](V a, V b, Color color) {
        const V A = View(a), B = View(b);
        const Point p{halfWidth + A.x * scale, halfHeight + A.y * scale};
        const Point q{halfWidth + B.x * scale, halfHeight + B.y * scale};
        const float dx = q.x - p.x, dy = q.y - p.y, length = std::hypot(dx, dy);
        if (length < .0001f)
            return;
        const float nx = -dy / length * .75f, ny = dx / length * .75f;
        const float da = -A.z / 1200.f, db = -B.z / 1200.f;
        m_renderer.DepthTriangle({p.x + nx, p.y + ny}, {q.x + nx, q.y + ny},
                                 {q.x - nx, q.y - ny}, da, db, db, color);
        m_renderer.DepthTriangle({p.x + nx, p.y + ny}, {q.x - nx, q.y - ny},
                                 {p.x - nx, p.y - ny}, da, db, da, color);
    };

    const float halfAngle = std::acos(MonsterAttack::ForwardCos);
    m_renderer.SetDepthWrite(false);
    for (size_t n = 0; n < count; ++n)
    {
        auto &monster = *nearby[n];
        const auto &attack = MonsterAttack::Profiles[static_cast<int>(monster.spawn.monster)];
        if (m_caveAiTime >= monster.nextAttackRangeRefresh || monster.displayedAttackPhase != monster.attackPhase)
        {
            monster.nextAttackRangeRefresh = m_caveAiTime + MonsterAttack::RangeRefresh;
            monster.displayedAttackPhase = monster.attackPhase;
            monster.attackRangeOrigin = {monster.position.x, monster.position.y + .065f, monster.position.z};
            for (size_t i = 0; i <= MonsterAttack::RangeSegments; ++i)
            {
                const float angle = monster.heading - halfAngle +
                                    i * (2.f * halfAngle / MonsterAttack::RangeSegments);
                const float dx = -std::sin(angle), dz = std::cos(angle);
                const auto clear = [&](float radius) {
                    return m_caveLayout.ClearSight({monster.position.x, monster.position.z},
                                                  {monster.position.x + dx * radius, monster.position.z + dz * radius});
                };
                float radius = attack.range;
                if (!clear(radius))
                {
                    float low = 0, high = radius;
                    for (int step = 0; step < 8; ++step)
                    {
                        const float mid = (low + high) * .5f;
                        if (clear(mid))
                            low = mid;
                        else
                            high = mid;
                    }
                    radius = low;
                }
                monster.attackRangeEdges[i] = {monster.position.x + dx * radius, monster.attackRangeOrigin.y,
                                              monster.position.z + dz * radius};
            }
        }

        const bool windup = monster.attackPhase == 1;
        const bool impact = monster.attackPhase == 2 && attack.recovery - monster.attackTime < MonsterAttack::StrikeFlash;
        const Color border = impact ? Color{1, .14f, .08f, .95f}
                             : windup ? Color{1, .65f, .12f, .85f}
                             : monster.attackPhase == 2 ? Color{.6f, .65f, .7f, .4f}
                                                        : Color{1, .65f, .12f, .3f};
        Color fill = border;
        fill.a = impact ? .24f : .12f;
        for (size_t i = 0; i < MonsterAttack::RangeSegments; ++i)
        {
            if (windup || impact)
                triangle(monster.attackRangeOrigin, monster.attackRangeEdges[i], monster.attackRangeEdges[i + 1], fill);
            line(monster.attackRangeEdges[i], monster.attackRangeEdges[i + 1], border);
        }
        line(monster.attackRangeOrigin, monster.attackRangeEdges.front(), border);
        line(monster.attackRangeOrigin, monster.attackRangeEdges.back(), border);
    }
    m_renderer.SetDepthWrite(true);
}

void PrototypeWorld::DrawCaveHitEffects()
{
    if (!m_crystalCave)
        return;
    bool drawing = false;
    const float scale = Scale(), halfWidth = m_renderer.Width() * .5f, halfHeight = m_renderer.Height() * .5f;
    for (const auto &effect : m_caveHitEffects)
    {
        if (effect.remaining <= 0)
            continue;
        const V centre = View(effect.position);
        const float x = halfWidth + centre.x * scale, y = halfHeight + centre.y * scale;
        if (x < -40 || x > m_renderer.Width() + 40 || y < -40 || y > m_renderer.Height() + 40)
            continue;
        if (!drawing)
        {
            m_renderer.SetDepthWrite(false);
            drawing = true;
        }
        const float age = HitFeedback::EffectDuration - effect.remaining;
        const float fade = effect.remaining / HitFeedback::EffectDuration;
        if (age < HitFeedback::FlashDuration)
        {
            const float flash = 1 - age / HitFeedback::FlashDuration;
            const float r = scale * (.12f + .22f * flash), depth = -centre.z / 1200.f;
            const Color color{1.f, .92f, .64f, .9f * flash};
            m_renderer.DepthTriangle({x, y - r}, {x + r, y}, {x, y + r}, depth, depth, depth, color);
            m_renderer.DepthTriangle({x, y - r}, {x, y + r}, {x - r, y}, depth, depth, depth, color);
        }
        for (size_t i = 0; i < HitFeedback::SparkCount; ++i)
        {
            const float random =
                (Hash(static_cast<int>(effect.seed ^ (static_cast<uint32_t>(i) * 7919u))) & 65535u) / 65535.f;
            const float angle = i * 6.2831853f / HitFeedback::SparkCount + random * .5f;
            const float speed = 1.2f + random * 1.4f;
            const V velocity{effect.direction.x * .6f + std::cos(angle) * speed,
                             .9f + random * 1.4f,
                             effect.direction.z * .6f + std::sin(angle) * speed};
            const auto particleView = [&](float time) {
                return View({effect.position.x + velocity.x * time,
                             effect.position.y + velocity.y * time - 3.f * time * time,
                             effect.position.z + velocity.z * time});
            };
            const V a = particleView((std::max)(0.f, age - .025f)), b = particleView(age);
            const Point p{halfWidth + a.x * scale, halfHeight + a.y * scale};
            const Point q{halfWidth + b.x * scale, halfHeight + b.y * scale};
            const float dx = q.x - p.x, dy = q.y - p.y, length = std::hypot(dx, dy);
            const float width = (std::max)(.65f, scale * .025f) * fade;
            const float nx = length > .001f ? -dy / length * width : width;
            const float ny = length > .001f ? dx / length * width : 0;
            const Point end = length > .001f ? q : Point{q.x, q.y - width * 2};
            const Color color{1.f, .65f + random * .25f, .24f + random * .28f, .8f * fade * fade};
            const float da = -a.z / 1200.f, db = -b.z / 1200.f;
            m_renderer.DepthTriangle({p.x + nx, p.y + ny}, {end.x + nx, end.y + ny},
                                     {end.x - nx, end.y - ny}, da, db, db, color);
            m_renderer.DepthTriangle({p.x + nx, p.y + ny}, {end.x - nx, end.y - ny},
                                     {p.x - nx, p.y - ny}, da, db, da, color);
        }
    }
    if (drawing)
        m_renderer.SetDepthWrite(true); // Submit all visible effects as one batch.
}

void PrototypeWorld::DrawCaveDeathDust()
{
    if (!m_crystalCave)
        return;
    bool drawing = false;
    const float scale = Scale(), halfWidth = m_renderer.Width() * .5f, halfHeight = m_renderer.Height() * .5f;
    for (const auto &effect : m_caveDeathDust)
    {
        if (effect.remaining <= 0 || !effect.captured)
            continue;
        const V centre = View(effect.position);
        const float x = halfWidth + centre.x * scale, y = halfHeight + centre.y * scale;
        const float margin = scale * 4.f + 8.f; // Body height, drift and grain size included.
        if (x < -margin || x > m_renderer.Width() + margin || y < -margin || y > m_renderer.Height() + margin)
            continue;
        const float elapsed = HitFeedback::DeathDustDuration - effect.remaining;
        for (size_t i = 0; i < effect.origins.size(); ++i)
        {
            const auto random = [&](uint32_t salt) {
                return (Hash(static_cast<int>(effect.seed ^ (static_cast<uint32_t>(i) * 7919u) ^ salt)) & 65535u) / 65535.f;
            };
            const float birth = HitFeedback::DeathDustDelay + random(61u) * HitFeedback::DeathDustEmission;
            const float age = elapsed - birth;
            if (age < 0)
                continue;
            const float fade = (std::clamp)(1.f - age / (HitFeedback::DeathDustDuration - birth), 0.f, 1.f);
            const float angle = random(71u) * 6.2831853f, speed = .25f + random(83u) * .35f;
            const float drift = (1.f - std::exp(-2.5f * age)) / 2.5f;
            const auto &origin = effect.origins[i];
            const V p = View({origin.x + (std::cos(angle) * speed + effect.direction.x * .22f) * drift,
                              origin.y + (.35f + random(97u) * .45f) * age - .22f * age * age,
                              origin.z + (std::sin(angle) * speed + effect.direction.z * .22f) * drift});
            const float px = halfWidth + p.x * scale, py = halfHeight + p.y * scale;
            const float r = (std::max)(.45f, scale * (.012f + random(101u) * .016f)) * (.55f + fade * .45f);
            const float alpha = .88f * fade * fade * (std::clamp)(age / .025f, 0.f, 1.f);
            if (alpha <= .001f || px < -r || px > m_renderer.Width() + r ||
                py < -r || py > m_renderer.Height() + r)
                continue;
            if (!drawing)
            {
                m_renderer.SetDepthWrite(false);
                drawing = true;
            }
            const float depth = -p.z / 1200.f;
            const Color white{1.f, 1.f, 1.f, alpha};
            m_renderer.DepthTriangle({px - r, py - r}, {px + r, py - r}, {px + r, py + r}, depth, depth, depth, white);
            m_renderer.DepthTriangle({px - r, py - r}, {px + r, py + r}, {px - r, py + r}, depth, depth, depth, white);
        }
    }
    if (drawing)
        m_renderer.SetDepthWrite(true); // All visible grains in one depth-tested transparent batch.
}

void PrototypeWorld::DrawSceneTransition()
{
    const float w = static_cast<float>(m_renderer.Width()), h = static_cast<float>(m_renderer.Height());
    const float u = (std::min)(w / 1280.f, h / 800.f);
    const float elapsed = m_sceneTransitionTime;
    const float reveal = PlayerSleep::Ease((elapsed - SceneReveal) / (SceneTransitionEnd - SceneReveal));
    const float cover = PlayerSleep::Ease(elapsed / SceneFadeOut) * (1.f - reveal);
    const bool floorChange = m_sceneTransition == SceneTransition::CaveFloorChange;
    const bool portal = floorChange || m_sceneTransition == SceneTransition::CaveReturn;
    m_renderer.Rect(0, 0, w, h, {0, 0, .01f, cover});
    if (portal && elapsed >= SceneReveal)
        m_renderer.Rect(0, 0, w, h, {.48f, .81f, 1.f, .42f * (1.f - PlayerSleep::Ease((elapsed - SceneReveal) / .45f))});

    const float titleOpacity = PlayerSleep::Ease((cover - .3f) / .7f);
    if (titleOpacity <= 0)
        return;
    const float x = w * .5f - 140.f * u, y = h * .5f - 35.f * u;
    const Color titleColor = portal ? Color{.78f, .93f, 1.f, titleOpacity} : Color{.97f, .88f, .67f, titleOpacity};
    m_renderer.Rect(x, y + 36.f * u, 280.f * u, u, titleColor);
    m_renderer.Text(x, y, floorChange ? L"포털을 통과합니다" : portal ? L"미궁이 닫힙니다" : L"여관에서 휴식 중",
                    titleColor, 25.f * u, 280.f * u);
    m_renderer.Text(x, y + 45.f * u,
        floorChange ? std::wstring(L"미궁 층 이동") : portal ? std::wstring(L"7구역 라비기온 · 차원광장") :
            TownHospitality::DateTime(m_lodgingWakeMinute) + L" 기상",
        {.88f, .9f, .92f, titleOpacity}, 17.f * u, 280.f * u);
}

void PrototypeWorld::Render()
{
    const bool blackScreen = InSceneTransition() && m_sceneTransitionTime >= SceneFadeOut && m_sceneTransitionTime < SceneReveal;
    if (blackScreen || (m_crystalCave && m_caveMapOpen) || m_cityMapOpen)
    {
        m_renderer.Begin(m_time, false, {});
        m_renderer.EndScene();
        if (blackScreen)
            DrawSceneTransition();
        else if (m_cityMapOpen)
            DrawCityMap();
        else
            DrawCaveMap();
        m_renderer.Flush(false);
        return;
    }
    if (m_districtWorld)
        UpdateDistrictChunks();
    SyncActors();
    RefreshViewBasis();
    const float w = static_cast<float>(m_renderer.Width()), h = static_cast<float>(m_renderer.Height());
    const Point plaza = Project({0, 2, 220}), palace = Project({0, 20, -40});
    const CityLight lighting = m_districtWorld ? CityLightAt(m_gameMinutes) :
        CityLight{{.12f, .17f, .24f, 1}, {.20f, .26f, .32f, 1}, {1, 1, 1, 1}, .24f};

    // Cool overcast fill, with restrained warm accents anchored to city landmarks.
    std::array<ScreenLight, 3> lights = {{{w * .7f, h * .12f, w * 1.3f, .16f, .64f, .78f, 1.05f},
                                          {plaza.x, plaza.y, 35 * Scale(), .28f, 1.35f, .78f, .32f},
                                          {palace.x, palace.y, 24 * Scale(), .18f, 1.20f, .72f, .34f}}};

    if (m_scaleStudy)
        lights = {{{w * .5f, h * .1f, w * 1.5f, .20f, .9f, .95f, 1.f}, {0, 0, 1, 0, 1, 1, 1}, {0, 0, 1, 0, 1, 1, 1}}};

    if (m_streetStudy)
    {
        const Point a = Project({-8.6f, 2.8f, -20.5f}), b = Project({8.6f, 2.8f, 20.5f});
        lights[1] = {a.x, a.y, 7 * Scale(), .24f, 1.2f, .75f, .34f};
        lights[2] = {b.x, b.y, 7 * Scale(), .24f, 1.2f, .75f, .34f};
    }

    if (m_marketStudy || m_streetStudy)
    {
        // Keep the same two local light slots as the market grows. Choose nearby
        // lamps on the CPU instead of adding a fragment-shader loop per fixture.
        std::array<float, 2> distance = {1.e30f, 1.e30f};
        std::array<V, 2> nearest{};

        for (size_t lampIndex = 0; lampIndex < m_marketLamps.size(); ++lampIndex)
        {
            if (!ActorActive(m_lampActors[lampIndex]))
                continue;

            const V lamp = m_marketLamps[lampIndex];
            const float dx = lamp.x - m_cameraX, dz = lamp.z - m_cameraZ, d = dx * dx + dz * dz;

            if (d < distance[0])
            {
                distance[1] = distance[0];
                nearest[1] = nearest[0];
                distance[0] = d;
                nearest[0] = lamp;
            }
            else if (d < distance[1])
            {
                distance[1] = d;
                nearest[1] = lamp;
            }
        }

        for (size_t i = 0; i < 2; ++i)
        {
            const Point p = Project(nearest[i]);
            const float strength = lighting.lampStrength * (std::clamp)(1.f - distance[i] / (32.f * 32.f), 0.f, 1.f);
            lights[i + 1] = {p.x, p.y, 8 * Scale(), strength, 1.2f, .75f, .34f};
        }
    }

    // Cave surface colors contain local crystal illumination; never add city daylight.
    m_renderer.Begin(m_time, m_atmosphere && !m_layoutStudy && !m_crystalCave, lights, lighting.ambient);
    DrawBackdrop(lighting.zenith, lighting.horizon);
    if (m_crystalCave) DrawLabyrinthSky();
    m_renderer.SetDepthEnabled(true);
    const float scale = Scale();
    const size_t cityFaces = m_faces.size();
    const bool torchLight = m_crystalCave && !m_observing && m_cavePlayerHp > 0 &&
        ActorActive(m_playerActor) && m_inventory.TorchLit();

    if (m_crystalCave)
    {
        BuildCaveMonsters();
        BuildCaveLoot();
        BuildCaveTraps();
        BuildCaveEssences();
    }
    if (!m_layoutStudy && ActorActive(m_playerActor))
        BuildPlayer();
    if (m_districtWorld && m_cityExecution) BuildCityGuards();
    const auto submit = [&](const ProjectedFace &face) {
        if (face.torchLit)
        {
            m_renderer.DepthTriangle(face.points[0], face.points[1], face.points[2], face.depth[0], face.depth[1],
                                     face.depth[2], face.litColors[0], face.litColors[1], face.litColors[2]);
            return;
        }
        m_renderer.DepthTriangle(face.points[0], face.points[1], face.points[2], face.depth[0], face.depth[1],
                                 face.depth[2], face.color);
    };
    m_transparentFaces.clear(); // Retain capacity across frames.
    size_t group = 0, instance = 0, chunkOrder = 0, groundDistrict = 0;

    for (size_t i = 0; i < m_faces.size(); ++i)
    {
        if (m_districtWorld && groundDistrict < m_cityDistricts.size() &&
            i == m_cityDistricts[groundDistrict].groundFaceBegin)
        {
            const auto &district = m_cityDistricts[groundDistrict++];
            Point low{w,h}, high{0,0};
            for (float x : {district.minimum.x,district.maximum.x})
                for (float z : {district.minimum.z,district.maximum.z})
                {
                    const Point p = Project({x,0,z});
                    low.x = (std::min)(low.x,p.x);
                    low.y = (std::min)(low.y,p.y);
                    high.x = (std::max)(high.x,p.x);
                    high.y = (std::max)(high.y,p.y);
                }
            if (high.x <= 0 || low.x >= w || high.y <= 0 || low.y >= h)
            {
                i = district.groundFaceEnd-1;
                continue;
            }
        }
        if (!m_faces[i].visible)
            continue;

        if (m_districtWorld)
        {
            while (chunkOrder < m_loadedChunkOrder.size() && i >= m_worldChunks[m_loadedChunkOrder[chunkOrder]].faceEnd)
                ++chunkOrder;

            if (chunkOrder < m_loadedChunkOrder.size())
            {
                const auto &chunk = m_worldChunks[m_loadedChunkOrder[chunkOrder]];

                if (i == chunk.faceBegin && !chunk.active)
                {
                    i = chunk.faceEnd - 1;
                    continue;
                }
            }
        }

        while (group < m_fadeBuildings.size() && i >= m_fadeBuildings[group].end)
            ++group;

        while (instance < m_buildingInstances.size() && i >= m_buildingInstances[instance].faceEnd)
            ++instance;

        if (instance < m_buildingInstances.size() && i == m_buildingInstances[instance].faceBegin &&
            !m_buildingInstances[instance].active)
        {
            i = m_buildingInstances[instance].faceEnd - 1;
            continue;
        }

        float opacity = 1.f;

        if (group < m_fadeBuildings.size() && i >= m_fadeBuildings[group].begin)
        {
            const auto &building = m_fadeBuildings[group];

            if (i == building.begin)
            {
                V low, high;
                BuildingViewBounds(building, low, high);

                if (high.x * scale + w * .5f < 0 || low.x * scale + w * .5f > w || high.y * scale + h * .5f < 0 ||
                    low.y * scale + h * .5f > h)
                {
                    i = building.end - 1; // Cull the whole building before projecting its detail.
                    continue;
                }
            }

            opacity = building.opacity;
        }

        if (instance < m_buildingInstances.size() && i == m_buildingInstances[instance].faceBegin &&
            (DrawRafdoniaBuilding(m_buildingInstances[instance].placement, opacity) ||
             m_renderer.QueueBuildingInstance(m_buildingInstances[instance].placement, opacity)))
        {
            // Cull happened above. Skip only shared model faces; unique signs and porches
            // still use this building's opacity in the CPU pass. Fading buildings queue nothing.
            i = m_buildingInstances[instance].meshFaceEnd - 1;
            continue;
        }

        ProjectedFace projected{};
        projected.color = m_faces[i].color;
        projected.color.a *= opacity;

        for (size_t vertex = 0; vertex < 3; ++vertex)
        {
            const V v = View(m_faces[i].vertices[vertex]);
            projected.points[vertex] = {w * .5f + v.x * scale, h * .5f + v.y * scale};
            projected.depth[vertex] = -v.z / 1200.f;
            projected.sortDepth += v.z;
        }

        const auto &p = projected.points;

        if ((std::max)({p[0].x, p[1].x, p[2].x}) < 0 || (std::min)({p[0].x, p[1].x, p[2].x}) > w ||
            (std::max)({p[0].y, p[1].y, p[2].y}) < 0 || (std::min)({p[0].y, p[1].y, p[2].y}) > h)
            continue;

        if (torchLight)
        {
            // Interpolate the torch contribution in the existing draw batch.
            const auto &v = m_faces[i].vertices;
            std::array<float, 3> falloff{};
            for (size_t vertex = 0; vertex < v.size(); ++vertex)
            {
                const float dx = v[vertex].x - m_player.x, dz = v[vertex].z - m_player.z;
                falloff[vertex] = (std::max)(0.f, 1.f - (dx * dx + dz * dz) /
                    (TownGoods::TorchRadius * TownGoods::TorchRadius));
            }
            if (falloff[0] > 0 || falloff[1] > 0 || falloff[2] > 0)
            {
                projected.torchLit = true;
                const V a{v[1].x-v[0].x, v[1].y-v[0].y, v[1].z-v[0].z};
                const V b{v[2].x-v[0].x, v[2].y-v[0].y, v[2].z-v[0].z};
                const V n{a.y*b.z-a.z*b.y, a.z*b.x-a.x*b.z, a.x*b.y-a.y*b.x};
                const float normalLength = (std::max)(.001f, std::sqrt(n.x*n.x+n.y*n.y+n.z*n.z));
                const float shade = .62f + .38f * std::abs(n.y) / normalLength;
                const auto lift = [](float channel, float gain) {
                    return channel + gain * (std::max)(0.f, 1.f - channel);
                };
                for (size_t vertex = 0; vertex < v.size(); ++vertex)
                {
                    const float gain = falloff[vertex] * falloff[vertex] * shade;
                    projected.litColors[vertex] = {lift(projected.color.r, .43f * gain),
                        lift(projected.color.g, .39f * gain), lift(projected.color.b, .33f * gain), projected.color.a};
                }
            }
        }

        if (m_faces[i].caveFloor)
        {
            for (size_t vertex = 0; vertex < p.size(); ++vertex)
            {
                const auto world = m_faces[i].vertices[vertex];
                const float blend = static_cast<float>(m_faces[i].caveFloorMix[vertex]) / 255.f;
                m_renderer.QueueLabyrinthFloor(p[vertex], projected.depth[vertex],
                    projected.torchLit ? projected.litColors[vertex] : projected.color, {world.x,world.z},
                    m_caveFloor == CaveFloor::SecondFloor ? blend*16.f : blend);
            }
        }
        else if (projected.color.a < .999f)
            m_transparentFaces.push_back(projected);
        else
            submit(projected);
    }

    if (m_crystalCave)
        m_renderer.DrawLabyrinthFloor(m_caveFloor == CaveFloor::SecondFloor);
    if (m_districtWorld)
        DrawNpcs();
    if (m_crystalCave)
        DrawCaveExplorers();
    m_renderer.DrawBuildingInstances(
        {m_cameraX, m_cameraHeight, m_cameraZ, m_yawCos, m_yawSin, m_pitchCos, m_pitchSin, scale});
    if (m_crystalCave)
        m_renderer.DrawCombatMonsters(
            {m_cameraX, m_cameraHeight, m_cameraZ, m_yawCos, m_yawSin, m_pitchCos, m_pitchSin, scale});

    const float playerOpacity = EssencePlayerOpacity();
    const auto drawPlayerModel = [&] {
        if (m_layoutStudy || !ActorActive(m_playerActor))
            return;
        const auto &transform = m_sceneGraph.Find(m_playerActor)->WorldTransform();
        Color tint = {1, 1, 1, 1};
        if (m_crystalCave)
        {
            const float light = (std::max)(m_caveLayout.Illumination(m_player.x, m_player.z), TorchIllumination(m_player.x, m_player.z));
            const float ambient = 1 - m_caveLayout.Darkness(m_player.x, m_player.z);
            const float brightness = (.055f * ambient + .85f * light) * 3.96f;
            tint = {brightness * .82f, brightness * .95f, brightness * 1.08f, playerOpacity};
        }
        const float height = CharacterDimensions::PlayerHeight * transform.scale;
        const float hitRecoil = PlayerHitReaction::Recoil(m_playerHitTime);
        const float hitSide = m_playerHitDirection.x * std::cos(transform.yaw) +
                              m_playerHitDirection.z * std::sin(transform.yaw);
        const float hitForward = -m_playerHitDirection.x * std::sin(transform.yaw) +
                                 m_playerHitDirection.z * std::cos(transform.yaw);
        const float flash = PlayerHitReaction::Flash(m_playerHitTime);
        Color bodyTint = {tint.r * (1.f + flash * .3f), tint.g * (1.f - flash * .65f),
                          tint.b * (1.f - flash * .7f), tint.a};
        if (m_crystalCave && m_playerSleepBlend > 0)
        {
            const float silhouette = .25f * m_playerSleepBlend;
            bodyTint.r = (std::max)(bodyTint.r, silhouette);
            bodyTint.g = (std::max)(bodyTint.g, silhouette);
            bodyTint.b = (std::max)(bodyTint.b, silhouette);
        }
        if (m_crystalCave && m_cavePlayerHp <= 0)
            bodyTint = {bodyTint.r * .65f, bodyTint.g * .65f, bodyTint.b * .65f, bodyTint.a};
        const bool shieldEquipped = ActorActive(m_playerEquipmentActor) && m_playerStats.ShieldEquipped();
        const bool bowMotion = m_crystalCave && m_playerStats.WeaponKind() == PlayerStatus::EquipmentKind::Bow &&
            m_caveBowShot.motionUntil > m_essenceTime && m_renderer.BowMotionReady() && m_playerAttackTime <= 0.f;
        m_renderer.DrawPlayerModel(
            {m_cameraX, m_cameraHeight, m_cameraZ, m_yawCos, m_yawSin, m_pitchCos, m_pitchSin, scale},
            transform.position.x, transform.position.y, transform.position.z, height, transform.yaw+(bowMotion ? .803783f : 0.f), bodyTint,
            m_stride, m_playerWalkBlend, m_playerRunBlend, bowMotion ? 10.f/30.f-(m_caveBowShot.motionUntil-m_essenceTime) : PlayerAttack::Elapsed(m_playerAttackTime),
            hitRecoil, hitSide, hitForward, shieldEquipped, m_shieldResponseTime, bowMotion ? PlayerStatus::EquipmentKind::Bow : m_playerAttackKind, m_playerMoveAngle,
            m_crystalCave ? m_playerSleepBlend : 0);

        if (ActorActive(m_playerEquipmentActor))
        {
            const auto &equipment = m_sceneGraph.Find(m_playerEquipmentActor)->WorldTransform();
            Color weaponTint = tint;
            if (m_playerStats.Durability(PlayerStatus::MainHandSlot) <= 0)
                weaponTint = {tint.r * .55f, tint.g * .55f, tint.b * .55f, tint.a};
            m_renderer.DrawPlayerEquipment(
                {m_cameraX, m_cameraHeight, m_cameraZ, m_yawCos, m_yawSin, m_pitchCos, m_pitchSin, scale},
                equipment.position.x, equipment.position.y, equipment.position.z, equipment.scale,
                equipment.yaw, weaponTint, m_stride, m_playerWalkBlend, m_playerRunBlend,
                PlayerAttack::Elapsed(m_playerAttackTime), hitRecoil, hitSide, hitForward,
                m_playerStats.WeaponKind(), shieldEquipped, m_shieldResponseTime, m_playerAttackKind, m_playerMoveAngle,
                m_crystalCave ? m_playerSleepBlend : 0);

            if (shieldEquipped)
            {
                const auto material = m_playerStats.Equipped(PlayerStatus::OffHandSlot)->material;
                const float boost = 1.f + .25f * std::sin(3.14159265359f *
                    m_shieldResponseTime / ShieldDefense::ResponseDuration);
                Color shieldTint = material == ShieldDefense::Material::Iron ? Color{.75f, .82f, .9f, 1} : Color{.9f, .95f, 1.f, 1};
                const float usable = m_playerStats.Durability(PlayerStatus::OffHandSlot) > 0 ? boost : .4f;
                shieldTint = {shieldTint.r * tint.r * usable, shieldTint.g * tint.g * usable,
                              shieldTint.b * tint.b * usable, tint.a};
                m_renderer.DrawPlayerEquipment(
                    {m_cameraX, m_cameraHeight, m_cameraZ, m_yawCos, m_yawSin, m_pitchCos, m_pitchSin, scale},
                    equipment.position.x, equipment.position.y, equipment.position.z, equipment.scale,
                    equipment.yaw, shieldTint, m_stride, m_playerWalkBlend, m_playerRunBlend,
                    PlayerAttack::Elapsed(m_playerAttackTime), hitRecoil, hitSide, hitForward,
                    PlayerStatus::EquipmentKind::Shield, true, m_shieldResponseTime, m_playerAttackKind, m_playerMoveAngle,
                    m_crystalCave ? m_playerSleepBlend : 0, material);
            }
        }
    };

    const auto drawPlayer = [&] {
        if (playerOpacity < 1.f)
        {
            // Resolve the closest body/equipment surface before applying opacity once.
            m_renderer.SetColorWrite(false);
            m_renderer.SetDepthWrite(true);
            drawPlayerModel();
            m_renderer.SetDepthWrite(false);
            m_renderer.SetColorWrite(true);
            m_renderer.SetDepthEqual(true);
            drawPlayerModel();
            m_renderer.SetDepthEqual(false);
        }
        else
            drawPlayerModel();
    };
    if (playerOpacity >= 1.f)
        drawPlayer();
    if (!m_transparentFaces.empty() || playerOpacity < 1.f)
    {
        // Depth-test translucent geometry against the opaque scene, blending far-to-near.
        std::stable_sort(m_transparentFaces.begin(), m_transparentFaces.end(),
                         [](const ProjectedFace &a, const ProjectedFace &b) { return a.sortDepth < b.sortDepth; });
        m_renderer.SetDepthWrite(false);

        const float playerDepth = 3.f * View({m_player.x, m_player.y + 1.f, m_player.z}).z;
        bool drawTranslucentPlayer = playerOpacity < 1.f;
        for (const auto &face : m_transparentFaces)
        {
            if (drawTranslucentPlayer && face.sortDepth >= playerDepth)
            {
                drawPlayer();
                drawTranslucentPlayer = false;
            }
            submit(face);
        }
        if (drawTranslucentPlayer)
            drawPlayer();
        m_renderer.SetDepthWrite(true);
    }
    if (m_crystalCave && m_renderer.HasTransparentCombatMonsters())
    {
        m_renderer.SetDepthWrite(false);
        m_renderer.DrawCombatMonsters(
            {m_cameraX, m_cameraHeight, m_cameraZ, m_yawCos, m_yawSin, m_pitchCos, m_pitchSin, scale}, true);
        m_renderer.SetDepthWrite(true);
    }

    DrawCaveMonsterAttackRanges();
    DrawShieldDefenseRange();
    DrawPlayerAttackTrail();
    DrawCaveHitEffects();
    DrawCaveDeathDust();

    m_faces.resize(cityFaces); // Keep static geometry; animated actors are rebuilt each frame.
    m_renderer.SetDepthEnabled(false);

    // Sparse animated mist softens the island's edge without covering the central avenue.
    if (m_atmosphere && !m_scaleStudy && !m_layoutStudy)
        for (int i = 0; i < 12; ++i)
        {
            const float angle = i * 6.2831853f / 12 + m_time * .003f;
            const Point p = Project({325 * std::cos(angle), -12, 285 * std::sin(angle)});
            m_renderer.Glow(p, 32 * scale, 12 * scale, {.32f, .40f, .46f, .14f});
        }

    m_renderer.EndScene();

    // Dim the world, not the survival HUD. Keep the sleep blackout while the cave fades out.
    if (m_crystalCave && m_playerSleepBlend > 0)
        m_renderer.Rect(0, 0, w, h, {0, 0, .015f, PlayerSleep::Darkness * PlayerSleep::Ease(m_playerSleepBlend)});

    if (InSceneTransition())
    {
        DrawSceneTransition();
        m_renderer.Flush(false);
        return;
    }

    if (m_townMealTime > 0)
    {
        DrawTownService();
        m_renderer.Flush(false);
        return;
    }

    // Do not rasterize obscured world labels behind a modal inventory (bounded text-cache budget).
    if (m_inventoryOpen || m_townService != TownService::None)
    {
        DrawInventoryStatus();
        if (m_townService != TownService::None || m_exchangeOpen)
            DrawTownService();
        DrawSystemMessages();
        DrawInventoryTooltip();
        m_renderer.Flush(false);
        return;
    }

    // A small locator remains visible through tall buildings without changing their rendering.
    const Point player =
        Project({m_player.x, m_player.y + CharacterDimensions::PlayerHeight + .3f, m_player.z});

    if (!m_layoutStudy && m_showHud && m_playerSleepBlend < .05f && player.x > 40 && player.x < w - 40 && player.y > 25 && player.y < h - 100)
    {
        m_renderer.Rect(player.x - 35, player.y - 23, 70, 22, {.05f, .07f, .09f, .88f});
        m_renderer.Text(player.x - 29, player.y - 21,m_inventory.Stamina().Sleeping() ? L"수면 Zzz" : L"바바리안", {.94f, .81f, .50f, 1}, 12, 62);
        m_renderer.Polygon({{player.x - 4, player.y - 1}, {player.x + 4, player.y - 1}, {player.x, player.y + 4}},
                           {.94f, .81f, .50f, 1});
    }

    if (m_showHud && m_playerAttackTime > 0 && !m_observing)
    {
        const float elapsed = PlayerAttack::Elapsed(m_playerAttackTime);
        const wchar_t *phase = elapsed < PlayerAttack::StrikeBegin ? L"공격 준비"
                              : elapsed < PlayerAttack::StrikeEnd ? L"궤적 HIT"
                                                                         : L"공격 회복";
        m_renderer.Text(player.x - 35, player.y - 44, phase, {1.f, .8f, .4f, 1.f}, 12, 90);
    }

    if (m_scaleStudy && m_labels && !m_districtWorld && !m_crystalCave)
        DrawStudyMeasures();

    if (m_labels && m_playerSleepBlend < .05f && !m_scaleStudy && !m_layoutStudy)
        for (const auto &landmark : m_landmarks)
        {
            if (!ActorActive(landmark.actor))
                continue;

            const Point p = Project(landmark.position);

            if (p.x < 0 || p.x > w - 174 || p.y < 85 || p.y > h - 100)
                continue;

            m_renderer.Rect(p.x - 6, p.y - 5, 174, 27, {.08f, .12f, .15f, .86f});
            m_renderer.Text(p.x, p.y, std::wstring(landmark.name), {.94f, .85f, .64f, 1}, 14, 164);
        }

    DrawHud();
    DrawGuildPartyHud();
    DrawInteractionHud();
    DrawTransportHud();
    DrawEconomyHud();
    DrawSystemMessages();
    DrawPlayerHitHud();
    DrawShieldHud();
    if (m_crystalCave && m_showHud && !m_caveMapOpen)
    {
        const float offset = CaveHudOffset();
        if (!DrawUiStatusTooltip(HudStatusX,HudStatusY+offset,HudStatusSize) && m_pointerValid &&
            InventoryUi::Rect{36,CaveHud::StaminaY+offset,(std::min)(280.f,w-72.f),14}.Contains(
                static_cast<float>(m_pointerX),static_cast<float>(m_pointerY)))
            DrawStaminaTooltip();
    }
    m_renderer.Flush(false);
}

void PrototypeWorld::RegisterFadeBuilding(size_t begin)
{
    if (begin >= m_faces.size())
        return;

    FadeBuilding building{begin, m_faces.size(), m_faces[begin].vertices[0], m_faces[begin].vertices[0]};

    for (size_t i = begin; i < building.end; ++i)
        for (const V p : m_faces[i].vertices)
        {
            building.minimum.x = (std::min)(building.minimum.x, p.x);
            building.minimum.y = (std::min)(building.minimum.y, p.y);
            building.minimum.z = (std::min)(building.minimum.z, p.z);
            building.maximum.x = (std::max)(building.maximum.x, p.x);
            building.maximum.y = (std::max)(building.maximum.y, p.y);
            building.maximum.z = (std::max)(building.maximum.z, p.z);
        }

    m_fadeBuildings.push_back(building);
}

void PrototypeWorld::BuildingViewBounds(const FadeBuilding &building, V &minimum, V &maximum) const
{
    minimum = maximum = View(building.minimum);

    for (int corner = 1; corner < 8; ++corner)
    {
        const V v = View({corner & 1 ? building.maximum.x : building.minimum.x,
                          corner & 2 ? building.maximum.y : building.minimum.y,
                          corner & 4 ? building.maximum.z : building.minimum.z});
        minimum.x = (std::min)(minimum.x, v.x);
        maximum.x = (std::max)(maximum.x, v.x);
        minimum.y = (std::min)(minimum.y, v.y);
        maximum.y = (std::max)(maximum.y, v.y);
        minimum.z = (std::min)(minimum.z, v.z);
        maximum.z = (std::max)(maximum.z, v.z);
    }
}

bool PrototypeWorld::BuildingOccludesPlayer(const FadeBuilding &building) const
{
    if (!m_scaleStudy || building.begin >= building.end || building.end > m_faces.size())
        return false;

    // Broad phase uses conservative bounds only; the final test still uses actual
    // triangles so empty space beside a gable does not falsely hide the building.
    V low, high;
    BuildingViewBounds(building, low, high);
    std::array<V, 9> samples{};
    size_t count = 0;

    for (float height : {.25f, .55f, .90f})
        for (float side : {-.28f, 0.f, .28f})
        {
            const V p = View(
                {m_player.x + side * m_yawCos, m_player.y + StudyPlayerHeight * height, m_player.z - side * m_yawSin});

            if (p.x >= low.x && p.x <= high.x && p.y >= low.y && p.y <= high.y && p.z + .03f < high.z)
                samples[count++] = p;
        }

    if (count == 0)
        return false;

    for (size_t i = building.begin; i < building.end; ++i)
    {
        const auto &face = m_faces[i];
        const V a = View(face.vertices[0]), b = View(face.vertices[1]), c = View(face.vertices[2]);
        const float area = (b.y - c.y) * (a.x - c.x) + (c.x - b.x) * (a.y - c.y);

        if (std::abs(area) < .00001f)
            continue;

        const float inverseArea = 1.f / area;

        for (size_t sample = 0; sample < count; ++sample)
        {
            const V p = samples[sample];
            const float u = ((b.y - c.y) * (p.x - c.x) + (c.x - b.x) * (p.y - c.y)) * inverseArea;
            const float v = ((c.y - a.y) * (p.x - c.x) + (a.x - c.x) * (p.y - c.y)) * inverseArea;
            const float t = 1 - u - v;

            if (u >= 0 && v >= 0 && t >= 0 && u * a.z + v * b.z + t * c.z > p.z + .03f)
                return true;
        }
    }

    return false;
}

void PrototypeWorld::UpdateBuildingFade(float dt)
{
    if (!m_scaleStudy)
        return;

    RefreshViewBasis();
    size_t chunkOrder = 0;

    for (size_t i = 0; i < m_fadeBuildings.size(); ++i)
    {
        auto &building = m_fadeBuildings[i];

        if (!m_faces[building.begin].visible)
            continue;

        if (m_districtWorld)
        {
            while (chunkOrder < m_loadedChunkOrder.size() &&
                   building.begin >= m_worldChunks[m_loadedChunkOrder[chunkOrder]].faceEnd)
                ++chunkOrder;

            if (chunkOrder < m_loadedChunkOrder.size() &&
                building.begin >= m_worldChunks[m_loadedChunkOrder[chunkOrder]].faceBegin &&
                !m_worldChunks[m_loadedChunkOrder[chunkOrder]].active)
            {
                i = m_worldChunks[m_loadedChunkOrder[chunkOrder]].fadeEnd - 1;
                continue;
            }
        }

        if (BuildingOccludesPlayer(building))
            building.hold = .12f;
        else
            building.hold = (std::max)(0.f, building.hold - dt);
        const bool hidden = building.hold > 0;
        const float target = hidden ? OccludedBuildingOpacity : 1.f;
        const float speed = (1.f - OccludedBuildingOpacity) / (hidden ? .20f : .32f);
        building.opacity += (std::clamp)(target - building.opacity, -speed * dt, speed * dt);
    }
}
