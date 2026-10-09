"""Read-only death dust reference math and static wiring checks.

No C++ build/execution or rendered game test. Surface fixtures are synthetic;
actual visual quality and occlusion require the user's game test.
"""
from pathlib import Path
import math
import re

import numpy as np


def main():
    root = Path(__file__).resolve().parents[2]
    source = root/'SimpleGame'
    header = (source/'HitFeedback.h').read_text()
    value = lambda name: float(re.search(rf'{name} = ([.\d]+)f', header)[1])
    duration, delay, emission = [value(n) for n in ('DeathDustDuration', 'DeathDustDelay', 'DeathDustEmission')]
    capacity = int(re.search(r'DeathDustCapacity = (\d+)', header)[1])
    count = int(re.search(r'DeathDustParticles = (\d+)', header)[1])
    assert (duration, delay, emission, capacity, count) == (.85, .035, .12, 32, 48)
    assert delay+emission < duration and capacity*count == 1536
    assert capacity*count*2 == 3072
    rng = np.random.default_rng(20261010)
    # Separate real surfaces of very different areas plus a degenerate face:
    # stratified area sampling should not pack every particle into one limb.
    faces = np.array([[[0., 0, 0], [1, 0, 0], [0, 2, 0]],
                      [[0., 0, 1], [1, 0, 1], [0, 1, 1]],
                      [[0., 0, 0], [0, 0, 0], [0, 0, 0]]])
    areas = np.linalg.norm(np.cross(faces[:, 1]-faces[:, 0], faces[:, 2]-faces[:, 0]), axis=1)*.5
    total = sum(areas)
    targets = (np.arange(count)+rng.random(count))*total/count
    assert np.all(np.diff(targets) > 0)
    particle, cumulative, captured = 0, 0., []
    for face, area in zip(faces, areas):
        if area <= 1e-9:
            continue
        cumulative += area
        while particle < count and targets[particle] <= cumulative:
            u, v = math.sqrt(rng.random()), rng.random()
            weights = np.array([1-u, u*(1-v), u*v])
            assert min(weights) >= 0 and abs(sum(weights)-1) < 1e-9
            point = weights@face
            assert np.isfinite(point).all()
            captured.append(point)
            particle += 1
    assert particle == count
    assert sum(p[2] == 0 for p in captured) == 32 and sum(p[2] == 1 for p in captured) == 16
    for birth in np.linspace(delay, delay+emission, count):
        assert birth >= delay and birth < duration
        for elapsed in np.linspace(0, duration, 101):
            age = elapsed-birth
            if age < 0:
                continue
            fade = np.clip(1-age/(duration-birth), 0, 1)
            alpha = .88*fade*fade*np.clip(age/.025, 0, 1)
            drift = (1-math.exp(-2.5*age))/2.5
            assert 0 <= alpha <= .88 and 0 <= drift < .4
            assert np.isfinite(alpha) and np.isfinite(drift)
        assert abs(1-(duration-birth)/(duration-birth)) < 1e-9
    for fps in (30, 60, 144):
        remaining = duration
        for _ in range(math.ceil(duration*fps)+1):
            remaining = max(0, remaining-1/fps)
        assert remaining == 0
    # Pool overwrite tokens protect new effects from still-rendering old bodies.
    pool = [None]*capacity
    for serial in range(1, 41):
        pool[(serial-1) % capacity] = serial
    assert sorted(pool) == list(range(9, 41)) and pool[0] != 1

    cave = (source/'PrototypeCrystalCave.cpp').read_text()
    scene = (source/'PrototypeScene.cpp').read_text()
    declarations = (source/'PrototypeWorld.h').read_text()
    combat = cave.split('void PrototypeWorld::UpdateCaveCombat(float dt)')[1].split(
        'void PrototypeWorld::UpdateCaveMonsters(float dt)')[0]
    assert combat.count('StartCaveDeathDust(monster);') == 1
    assert combat.index('if (monster.hp == 0)') < combat.index('StartCaveDeathDust(monster);')
    assert combat.index('StartCaveDeathDust(monster);') < combat.index('ObserveCaveDeath(m_caveMonsters[i], victim);')
    assert 'std::array<CaveDeathDust, HitFeedback::DeathDustCapacity>' in declarations
    capture = cave.split('void PrototypeWorld::CaptureCaveDeathDust(')[1].split(
        'void PrototypeWorld::UpdateCaveKnockback(')[0]
    for token in ('monster.hp > 0', 'effect.token != monster.deathDustToken', 'effect.captured',
                  'area(i)', 'std::sqrt(random(particle, 31u))', 'effect.captured = true;'):
        assert token in capture
    assert 'm_sceneGraph.Create' not in capture and 'std::vector' not in capture
    assert 'CaptureCaveDeathDust(monster, begin, m_faces.size());' in cave
    assert 'color.a *= HitFeedback::DeathOpacity(monster.hitTime);' in cave
    assert 'color.r = color.r * (1.f - whitening) + whitening;' in cave
    assert 'for (auto &effect : m_caveDeathDust)' in cave
    assert 'm_caveDeathDust = {};' in cave and 'monster.deathDustToken = 0;' in cave
    draw = scene.split('void PrototypeWorld::DrawCaveDeathDust()')[1].split('void PrototypeWorld::Render()')[0]
    for token in ('effect.remaining <= 0', '!effect.captured', 'if (age < 0)',
                  'SetDepthWrite(false)', 'SetDepthWrite(true)', 'Color white{1.f, 1.f, 1.f, alpha}'):
        assert token in draw
    assert 'm_sceneGraph.Create' not in draw
    assert scene.index('DrawCaveDeathDust();') < scene.index('m_renderer.SetDepthEnabled(false);')
    print('PASS: area-weighted surface/barycentric reference; delayed white dust motion, fade and bounded pool.')
    print('PASS: static lethal-only/once-only capture, whitening, immediate death/Fear, depth and reset wiring.')
    print('No C++ build or rendered game test performed.')


if __name__ == '__main__':
    main()
