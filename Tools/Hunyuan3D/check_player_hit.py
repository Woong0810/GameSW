"""Read-only reference math and integration checks for player hits; no game build/run."""
from pathlib import Path
import json
import math
import re
import struct
import xml.etree.ElementTree as ET

import numpy as np
from scipy.spatial.transform import Rotation

from check_box_player import box_corners
from check_player_attack import sample


def main():
    root = Path(__file__).resolve().parents[2]
    source = root / 'SimpleGame'
    header = (source / 'PlayerHitReaction.h').read_text()
    value = lambda name: float(re.search(name + r' = ([.\d]+)f', header)[1])
    duration, distance, step = map(value, ('KnockbackDuration', 'KnockbackDistance', 'KnockbackStep'))
    progress = lambda remaining: (1 - max(0., min(duration, remaining)) / duration)
    ease = lambda remaining: progress(remaining) * (2 - progress(remaining))

    # Integrated travel must not depend on FPS, actor scale or hit direction.
    for actor_scale in (.5, 1., 1.3):
        for yaw in (0., .5, 1.57, -2.4):
            away = np.array([math.sin(yaw), math.cos(yaw)])
            for dt in (1/30, 1/60, 1/144, 1.5):
                position, remaining = np.zeros(2), duration
                while remaining > 0:
                    before, remaining = remaining, max(0., remaining - dt)
                    position += away * distance * actor_scale * (ease(remaining) - ease(before))
                assert np.allclose(position, away * distance * actor_scale, atol=1e-9)

    # A footprint near a wall/corner cannot be pushed through it even on a 1.5s tick.
    radius = .55  # CaveGround's existing Walkable default.
    for away in (np.array([1., 0.]), np.array([.6, .8])):
        for dt in (1/30, 1/60, 1/144, 1.5):
            position, remaining = np.zeros(2), duration
            clear = lambda p: p[0] + radius <= .67 and p[1] + radius <= .72
            while remaining > 0:
                before, remaining = remaining, max(0., remaining - dt)
                travel = distance * (ease(remaining) - ease(before))
                count = max(1, math.ceil(travel / step))
                for _ in range(count):
                    delta, previous = away * travel / count, position.copy()
                    if clear(position + delta):
                        position += delta
                    else:
                        for axis in (0, 1):
                            candidate = position.copy()
                            candidate[axis] += delta[axis]
                            if clear(candidate):
                                position = candidate
                    assert clear(position)
                    if np.linalg.norm(position - previous) < .00001:
                        remaining = 0.
                        break
            assert np.linalg.norm(position) <= distance + 1e-9

    parts, corners, ids = box_corners(root)
    ink = parts[np.all(np.isclose(parts[:, 6:9], [.20, .17, .14]), axis=1)]
    assert len(ink) == 12 and np.all(ink[:, 9] == 5)
    # Markings are outside the skin on all four visible surfaces, not buried or coplanar.
    assert sum(ink[:, 2] > .075) == 4
    assert sum(ink[:, 0] > .305) == 3
    assert sum(ink[:, 1] > .645) == 2
    assert sum(ink[:, 5] < -.065) == 3

    pivot = np.array([0., .58, 0.])
    for clip in ('walk', 'run', 'attack'):
        raw = (source / f'Assets/Characters/player.{clip}').read_bytes()
        _, b, count, length, _ = struct.unpack_from('<4sIIff', raw)
        keys = np.frombuffer(raw, '<f4', offset=20+16*b).reshape(count, b, 7)
        for elapsed in np.linspace(0, length, 17):
            base = sample(keys, elapsed, length)
            for yaw in (0., .7, 2.4):
                for direction in (np.array([1., 0.]), np.array([0., -1.]), np.array([.6, .8])):
                    c, s = math.cos(yaw), math.sin(yaw)
                    local = np.array([direction[0]*c+direction[1]*s, -direction[0]*s+direction[1]*c])
                    amount = value('LeanAngle') * (.5 if clip == 'attack' else 1.)
                    rotation = Rotation.from_rotvec([0, 0, -local[0]*amount]).as_matrix() @ \
                        Rotation.from_rotvec([local[1]*amount, 0, 0]).as_matrix()
                    bend = np.eye(4)
                    bend[:3, :3], bend[:3, 3] = rotation, pivot-rotation@pivot
                    assert np.allclose(bend @ np.append(pivot, 1), np.append(pivot, 1))
                    assert np.isclose(np.linalg.det(rotation), 1.)
                    posed = base.copy()
                    posed[0] = bend @ base[0]
                    if clip != 'attack':
                        posed[5:9] = bend @ base[5:9]
                    else:
                        assert np.array_equal(posed[5:9], base[5:9])
                    assert np.array_equal(posed[[1, 2, 3, 4, 9, 10]], base[[1, 2, 3, 4, 9, 10]])
                    body = np.einsum('nij,nj->ni', posed[ids], corners)
                    assert np.isfinite(body).all() and body[:, 1].min() >= -.0001
                    if elapsed == 0 and clip == 'attack':
                        top = bend @ np.array([0, .90, 0, 1.])
                        world_lean = np.array([(top[0])*c-top[2]*s, top[0]*s+top[2]*c])
                        assert world_lean @ direction > 0  # Away from the attacker for any facing.

    hit = (source / 'PrototypePlayerHit.cpp').read_text(encoding='utf-8')
    world = (source / 'PrototypeWorld.cpp').read_text(encoding='utf-8')
    cave = (source / 'PrototypeCrystalCave.cpp').read_text(encoding='utf-8')
    scene = (source / 'PrototypeScene.cpp').read_text(encoding='utf-8')
    model = (source / 'PrototypePlayerModel.cpp').read_text(encoding='utf-8')
    equipment = (source / 'PrototypeEquipment.cpp').read_text(encoding='utf-8')
    start = hit.split('void PrototypeWorld::StartPlayerHitResponse')[1].split('void PrototypeWorld::UpdatePlayerHitResponse')[0]
    assert start.index('if (m_cavePlayerHp <= 0)') < start.index('CancelPlayerAttack();')
    assert 'm_playerAttackTime =' not in start and 'm_playerAttackId' not in start
    assert 'MovePlayer(' in hit and 'PlayerHitReaction::KnockbackStep' in hit
    assert 'PlayerAttackTransformCurrent()' in hit and 'if (rebaseAttack)' in hit
    assert 'BuildPlayerAttackPath();' in hit and 'm_playerKnockbackTime = 0;' in hit
    path = world.split('void PrototypeWorld::BuildPlayerAttackPath()')[1].split('void PrototypeWorld::CancelPlayerAttack()')[0]
    assert 'clipWall(PlayerAttack::ExpandReach(point, origin))' in path
    assert 'm_playerAttackId' not in path and 'm_playerAttackTime =' not in path
    assert world.index('UpdatePlayerHitResponse(dt);') < world.index('UpdatePlayerAttackSweep(previousAttackTime);')
    assert 'm_playerKnockbackThisFrame)' in world
    shield = (source / 'PrototypeShield.cpp').read_text(encoding='utf-8')
    assert 'ReceiveMonsterAttack(monster);' in cave and 'StartPlayerHitResponse(monster, damage);' in shield
    assert 'ClearPlayerHitResponse();' in cave
    assert 'm_caveInvulnerability = invulnerability;' in cave
    assert 'PlayerHitReaction::Invulnerability' in hit and 'm_caveInvulnerability - dt' not in cave
    assert 'm_cavePlayerHp > 0)\n            CycleCaveTestRegion();' in cave
    assert 'DrawPlayerHitHud();' in scene and 'PlayerHitReaction::Flash(m_playerHitTime)' in scene
    assert 'PlayerHitReaction::Pose(' in model and 'PlayerHitReaction::Pose(' in equipment
    assert 'if (!attacking)' in header and 'pose[bone] = Multiply(bend, pose[bone]);' in header
    ns = {'p': 'http://schemas.microsoft.com/developer/msbuild/2003'}
    project = ET.parse(source / 'SimpleGame.vcxproj')
    assert project.find(".//p:ClCompile[@Include='PrototypePlayerHit.cpp']", ns) is not None
    assert project.find(".//p:ClInclude[@Include='PlayerHitReaction.h']", ns) is not None
    ET.parse(source / 'SimpleGame.vcxproj.filters')
    print(json.dumps(dict(knockback_metres=distance, knockback_seconds=duration,
                          recoil_seconds=value('RecoilDuration'), immunity_seconds=value('Invulnerability'),
                          tattoo_faces=4, tattoo_marks=len(ink), frames_and_scale=True,
                          synthetic_wall_collision=True, attack_continuation_wiring=True,
                          pose_reference_and_floor=True, reset_and_death_wiring=True), indent=2))


if __name__ == '__main__':
    main()
