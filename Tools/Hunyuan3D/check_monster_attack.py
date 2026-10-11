"""Read-only reference math and C++ wiring checks for box monster attacks.

Never compiles C++ or builds/runs the game. Pose/range appearance requires
the user's runtime test. Mirrors shared header data, not a C++ execution test.
"""
from pathlib import Path
import math
import re
import xml.etree.ElementTree as ET

import numpy as np


def rows(text, start):
    block = text.split(start)[1].split(';')[0]
    return np.array([[float(v) for v in re.findall(r'-?(?:\d+\.?\d*|\.\d+)', row)]
                     for row in re.findall(r'\{([^{}]+)\}', block)])


def main():
    root = Path(__file__).resolve().parents[2]
    source = root/'SimpleGame'
    header = (source/'MonsterAttack.h').read_text()
    profiles = rows(header, 'Profiles[] =')
    ready, strike = rows(header, 'ready[] ='), rows(header, 'strike[] =')
    assert np.allclose(profiles, [[1.35, .65, .95], [1.45, .55, 1.1],
                                  [1.4, .4, .7], [1.6, .5, .9]])
    assert np.allclose(profiles[:, 0], np.array([2.7, 2.9, 2.8, 3.2])*.5)
    assert ready.shape == strike.shape == (4, 8)
    cosine = float(re.search(r'ForwardCos = ([.\d]+)f', header)[1])
    half_angle = math.acos(cosine)
    assert abs(math.degrees(half_angle)*2-132.843643) < 1e-5
    smooth = lambda t: (lambda q: q*q*(3-2*q))(np.clip(t, 0, 1))

    def pose(kind, phase, remaining):
        _, windup, recovery = profiles[kind]
        if phase == 0:
            return np.zeros(8)
        if phase == 1:
            t = np.clip(1-remaining/windup, 0, 1)
            if t < .82:
                return ready[kind]*smooth(t/.82)
            return ready[kind]+(strike[kind]-ready[kind])*smooth((t-.82)/.18)
        return strike[kind]*(1-smooth((recovery-remaining)/(recovery*.55)))

    for kind, (radius, windup, recovery) in enumerate(profiles):
        # A stationary target at the old stop distance must now be approached
        # until inside attack range. Mirrors the Chase movement branch only.
        stop = max(.1, radius-.2)
        assert 0 < stop < radius < 2
        for fps in (30, 60, 144):
            distance = 2.
            for _ in range(fps*2):
                if distance <= stop:
                    break
                distance -= min(distance, 2.6/fps)
            assert 0 < distance <= stop and distance < radius
        assert np.allclose(pose(kind, 1, windup), 0)
        assert np.allclose(pose(kind, 1, 0), pose(kind, 2, recovery))
        assert np.allclose(pose(kind, 2, 0), 0)
        assert np.allclose(pose(kind, 1, windup*.18), ready[kind])
        samples = [pose(kind, 1, v) for v in np.linspace(windup, 0, 101)]
        samples += [pose(kind, 2, v) for v in np.linspace(recovery, 0, 101)]
        assert np.isfinite(samples).all()
        assert np.max(np.linalg.norm(np.diff(samples, axis=0), axis=1)) < .25
        assert np.max(np.array(samples)[:, 1]) <= .16  # Crouch never inverts height.

        # Shared forward convention is local +Z rotated by ActorTransform::yaw.
        for heading in (0., .5, 1.57, -2.8):
            def inside(angle, distance):
                dx, dz = -math.sin(heading+angle)*distance, math.cos(heading+angle)*distance
                return distance <= radius and -dx*math.sin(heading)+dz*math.cos(heading) >= distance*cosine
            assert inside(0, radius-.001) and not inside(0, radius+.001)
            assert inside(half_angle-.001, 1) and not inside(half_angle+.001, 1)
            assert not inside(math.pi, 1)
        # Existing one-shot transition: no extra hit throughout red display/recovery.
        for fps in (30, 60, 144):
            phase, remaining, hits = 1, windup, 0
            for _ in range(math.ceil((windup+recovery)*fps)+3):
                if phase == 0:
                    break
                remaining -= min(1/fps, .1)
                if remaining <= 0:
                    if phase == 1:
                        hits += 1
                        phase, remaining = 2, recovery
                    else:
                        phase = 0
            assert hits == 1 and phase == 0

    # Part rotation is rigid, not rubber-arm scaling. Pivot stays fixed.
    pivot, vertex = np.array([.38, .884, 0]), np.array([.38, .42, .1])
    for p in ready.tolist()+strike.tolist():
        pitch, roll = p[4], p[6]
        cp, sp, cr, sr = math.cos(pitch), math.sin(pitch), math.cos(roll), math.sin(roll)
        x, y, z = vertex-pivot
        py, pz = y*cp-z*sp, y*sp+z*cp
        moved = pivot+np.array([x*cr-py*sr, x*sr+py*cr, pz])
        assert abs(np.linalg.norm(moved-pivot)-np.linalg.norm(vertex-pivot)) < 1e-9
    assert not np.allclose(ready[0], ready[1]) and not np.allclose(strike[2], strike[3])
    assert ready[3, 7] == 1 and strike[3, 7] == 0  # Wolf jaw opens, then closes.

    cave = (source/'PrototypeCrystalCave.cpp').read_text()
    scene = (source/'PrototypeScene.cpp').read_text()
    declarations = (source/'PrototypeWorld.h').read_text()
    combat = cave.split('void PrototypeWorld::UpdateCaveCombat(float dt)')[1].split(
        'void PrototypeWorld::UpdateCaveMonsters(float dt)')[0]
    assert 'const auto &attack = MonsterAttack::Profiles[type];' in combat
    assert 'MonsterAttack::InRange(dx, dz, monster.heading, attack)' in combat
    assert 'visible(monster.position, m_player) && m_caveInvulnerability <= 0' in combat
    assert 'monster.attackTime = attack.windup;' in combat and 'monster.attackTime = attack.recovery;' in combat
    shield = (source / 'PrototypeShield.cpp').read_text(encoding='utf-8')
    assert combat.count('ReceiveMonsterAttack(monster);') == 1
    assert shield.count('CombatStats::PhysicalDamage(monster.stats, playerStats)') == 1
    assert 'monster.hp > 0 ? monster.attackPhase : 0' in cave
    assert 'rotatePart(armBegin' in cave and 'rotatePart(headBegin' in cave
    assert 'monster.moving && monster.attackPhase == 0' in cave
    assert 'profile.range - .2f' in header
    assert 'MonsterAttack::ApproachStop(MonsterAttack::Profiles[' in cave
    assert 'm_cavePlayerDamage' not in declarations
    ranges = scene.split('void PrototypeWorld::DrawCaveMonsterAttackRanges()')[1].split(
        'void PrototypeWorld::DrawCaveHitEffects()')[0]
    for token in ('!m_showHud', 'monster.hp <= 0', 'State::Hidden', 'MonsterAttack::Profiles',
                  'MonsterAttack::ForwardCos', 'MonsterAttack::RangeRefresh', 'MonsterAttack::StrikeFlash',
                  'm_caveLayout.ClearSight', 'SetDepthWrite(false)', 'SetDepthWrite(true)'):
        assert token in ranges
    assert 'std::array<CaveMonster *, MonsterAttack::RangeCapacity>' in ranges
    assert 'monster.displayedAttackPhase != monster.attackPhase' in ranges
    assert 'monster.displayedAttackPhase = -1;' in cave
    assert 'DrawCaveMonsterAttackRanges();' in scene
    for name in ('SimpleGame.vcxproj', 'SimpleGame.vcxproj.filters'):
        assert any(e.attrib.get('Include') == 'MonsterAttack.h' for e in ET.parse(source/name).iter())
    print('PASS: four profiles, continuous poses, rigid arm rotation, wolf jaw, range/direction boundaries.')
    print('PASS: reference once-per-attack timing at 30/60/144 FPS; static wall/HUD/cache/reset/project wiring.')
    print('No game build/run or rendered appearance verification performed.')


if __name__ == '__main__':
    main()
