"""Read-only hit feedback reference math and source wiring checks.

Does not compile C++, build or run the game, or validate rendered appearance.
Uses the existing numpy runtime and attack geometry reference helpers.
"""
from pathlib import Path
import math
import re
import xml.etree.ElementTree as ET

import numpy as np

from check_axe_sweep import in_triangle, point_triangle


def closest_triangle(p, a, b, c):
    normal = np.cross(b-a, c-a)
    n2 = normal@normal
    if n2 > 1e-10:
        projected = p-normal*((p-a)@normal/n2)
        if in_triangle(projected, a, b, c, normal):
            return projected
    candidates = []
    for start, end in ((a, b), (b, c), (c, a)):
        edge = end-start
        length = edge@edge
        t = np.clip((p-start)@edge/length, 0, 1) if length > 1e-10 else 0
        candidates.append(start+edge*t)
    return min(candidates, key=lambda q: (q-p)@(q-p))


def main():
    root = Path(__file__).resolve().parents[2]
    source = root/'SimpleGame'
    header = (source/'HitFeedback.h').read_text()
    value = lambda name: float(re.search(rf'{name} = ([.\d]+)f', header)[1])
    recoil_time, flash_time, effect_time = [value(n) for n in
                                           ('RecoilDuration', 'FlashDuration', 'EffectDuration')]
    capacity = int(re.search(r'EffectCapacity = (\d+)', header)[1])
    sparks = int(re.search(r'SparkCount = (\d+)', header)[1])
    assert (recoil_time, flash_time, effect_time, capacity, sparks) == (.24, .07, .28, 32, 6)
    advance = lambda remaining, dt: max(0, remaining-max(0, dt))
    recoil = lambda remaining: (math.sin(math.pi*(recoil_time-np.clip(remaining, 0, recoil_time))/recoil_time)
                                if remaining > 0 else 0)
    flash = lambda remaining: (np.clip(1-(recoil_time-remaining)/flash_time, 0, 1)
                               if remaining > 0 else 0)
    assert abs(recoil(recoil_time)) < 1e-8 and abs(recoil(recoil_time/2)-1) < 1e-8
    assert recoil(0) == 0 and flash(recoil_time) == 1
    assert abs(flash(recoil_time-flash_time)) < 1e-8 and flash(0) == 0
    assert advance(recoil_time, -1) == recoil_time and advance(effect_time, 1.5) == 0
    assert 'remaining / .10f' in header
    # Visual lean anchors ground vertices relative to the body. Physical
    # knockback is a separate collision-checked position update.
    ground = np.array([2., 0., 3.])
    for remaining in np.linspace(0, recoil_time, 31):
        above = max(0, ground[1])
        result = ground+np.array([above*.18*recoil(remaining), -above*.05*recoil(remaining), 0])
        assert np.array_equal(result, ground)
    for fps in (30, 60, 144):
        remaining = effect_time
        for _ in range(math.ceil(effect_time*fps)+1):
            remaining = advance(remaining, 1/fps)
        assert remaining == 0
    pool = [None]*capacity
    cursor = 0
    for hit in range(1000):
        pool[cursor] = hit
        cursor = (cursor+1) % capacity
    assert len(pool) == 32 and min(pool) == 968 and max(pool) == 999
    assert capacity*(sparks*2+2) == 448  # Maximum triangles including flash diamonds.

    a, b, c = np.array([0., 0, 0]), np.array([1., 0, 0]), np.array([0., 0, 1])
    for p, expected in (([.2, 2, .2], [.2, 0, .2]), ([2, 1, 0], [1, 0, 0]),
                        ([.6, 0, .6], [.5, 0, .5])):
        assert np.allclose(closest_triangle(np.array(p), a, b, c), expected)
    assert np.array_equal(closest_triangle(np.array([1., 2, 3]), a, a, a), a)
    rng = np.random.default_rng(20261009)
    for _ in range(100):
        p, a, b, c = rng.normal(size=(4, 3))
        q = closest_triangle(p, a, b, c)
        assert np.isfinite(q).all()
        assert abs((q-p)@(q-p)-point_triangle(p, a, b, c)) < 1e-7
        assert point_triangle(q, a, b, c) < 1e-7

    world = (source/'PrototypeWorld.cpp').read_text()
    cave = (source/'PrototypeCrystalCave.cpp').read_text()
    scene = (source/'PrototypeScene.cpp').read_text()
    declarations = (source/'PrototypeWorld.h').read_text()
    attack = (source/'PlayerAttack.h').read_text()
    assert 'int m_cavePlayerDamage = 20;' in declarations
    hp = 60
    hp_sequence = [hp]
    for _ in range(3):
        hp -= min(hp, 20)
        hp_sequence.append(hp)
    assert hp_sequence == [60, 40, 20, 0]
    assert world.index('UpdateCaveHitFeedback(dt);') < world.index('UpdateCaveMonsters(dt);')
    assert 'ClearCaveHitFeedback();' in (source/'PrototypeActors.cpp').read_text()
    assert cave.count('ClearCaveHitFeedback();') >= 2
    assert 'std::array<CaveHitEffect, HitFeedback::EffectCapacity>' in declarations
    assert 'm_caveHitCursor = (m_caveHitCursor + 1) % m_caveHitEffects.size();' in cave
    combat = cave.split('void PrototypeWorld::UpdateCaveCombat(float dt)')[1].split(
        'void PrototypeWorld::UpdateCaveMonsters(float dt)')[0]
    assert combat.index('monster.hp -= receivedDamage;') < combat.index('StartCaveHitFeedback(monster, contact);')
    assert 'monster.lastPlayerAttack = m_playerAttackId;' in combat
    assert 'if (monster.hp <= 0)\n            continue;' in combat
    assert 'ObserveCaveDeath(m_caveMonsters[i], victim);' in combat
    assert 'monster.hp > 0 && active && monsterStep > 0' in cave
    assert 'monster.hp > 0 && monster.active && distanceSquared' in cave
    assert 'color.a *= HitFeedback::DeathOpacity(monster.hitTime);' in cave
    assert 'aboveGround * .18f * recoil' in cave and 'aboveGround * .05f * recoil' in cave
    assert 'PlayerAttack::HitsCapsule(a, b, low, high, reach, &point)' in cave
    assert 'Vec *contact = nullptr' in attack and '*contact = ClosestTrianglePoint(' in attack
    effects = scene.split('void PrototypeWorld::DrawCaveHitEffects()')[1].split('void PrototypeWorld::Render()')[0]
    assert 'm_sceneGraph.Create' not in effects and 'HitFeedback::SparkCount' in effects
    assert 'SetDepthWrite(false)' in effects and 'SetDepthWrite(true)' in effects
    assert scene.index('DrawCaveHitEffects();') < scene.index('m_renderer.SetDepthEnabled(false);')
    for name in ('SimpleGame.vcxproj', 'SimpleGame.vcxproj.filters'):
        xml = ET.parse(source/name)
        assert any(e.attrib.get('Include') == 'HitFeedback.h' for e in xml.iter())
    print('PASS: reference reaction/expiry/contact/pool math; damage 20 -> HP 60/40/20/0.')
    print('PASS: static death/AI/once-per-swing/reset/depth/project wiring.')
    print('Not a C++ build or rendered game test; user runtime verification remains required.')


if __name__ == '__main__':
    main()
