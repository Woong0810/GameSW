"""Read-only Attack package, joint/socket, timing and deployment checks.

Uses existing numpy/scipy runtime; never builds or runs the game.
"""
import json
from pathlib import Path
import re
import struct
import xml.etree.ElementTree as ET

import numpy as np
from scipy.spatial.transform import Rotation

from player_rig import BONES


def matrices(keys):
    result = np.tile(np.eye(4), (len(keys), 1, 1))
    result[:, :3, :3] = Rotation.from_quat(keys[:, 3:]).as_matrix()
    result[:, :3, 3] = keys[:, :3]
    return result


def sample(keys, elapsed, duration):
    frame = np.clip(elapsed/duration, 0, 1)*(len(keys)-1)
    i = min(int(frame), len(keys)-2)
    t = frame-i
    a, b = keys[i:i+2]
    out = a*(1-t)+b*t
    sign = np.where(np.sum(a[:, 3:]*b[:, 3:], axis=1) < 0, -1, 1)
    out[:, 3:] = a[:, 3:]*(1-t)+b[:, 3:]*sign[:, None]*t
    out[:, 3:] /= np.linalg.norm(out[:, 3:], axis=1)[:, None]
    return matrices(out)


def right_handed(pose):
    """Runtime retarget of legacy left-hand PAN1; asset metadata stays intact."""
    reflection = np.diag([-1., 1, 1, 1])
    opposite = [0, 3, 4, 1, 2, 7, 8, 5, 6, 10, 9]
    return reflection @ pose[opposite] @ reflection


def main():
    root = Path(__file__).resolve().parents[2]
    settings = json.loads(Path(__file__).with_name('player_attack.json').read_text())
    header = (root/'SimpleGame/PlayerAttack.h').read_text()
    duration = float(re.search(r'Duration = ([.\d]+)f', header)[1])
    impact = float(re.search(r'ImpactTime = ([.\d]+)f', header)[1])
    assert duration == settings['duration'] and impact == settings['impact_time']
    raw = (root/'SimpleGame/Assets/Characters/player.attack').read_bytes()
    magic, b, count, d, unused_distance = struct.unpack_from('<4sIIff', raw)
    walk = (root/'SimpleGame/Assets/Characters/player.walk').read_bytes()
    assert magic == b'PAN1' and b == len(BONES)
    assert abs(d-duration) < 1e-6 and unused_distance == 1.
    assert len(raw) == 20+16*b+count*b*28
    assert raw[20:20+16*b] == walk[20:20+16*b]
    keys = np.frombuffer(raw, '<f4', offset=20+16*b).reshape(count, b, 7)
    assert np.isfinite(keys).all()
    assert np.allclose(np.linalg.norm(keys[:, :, 3:], axis=2), 1, atol=1e-5)
    assert np.allclose(matrices(keys[0]), np.tile(np.eye(4), (b,1,1)), atol=1e-5)
    assert np.allclose(matrices(keys[-1]), matrices(keys[0]), atol=1e-5)
    assert np.allclose(sample(keys, duration*2, duration), matrices(keys[-1]))
    from check_box_player import box_corners
    _, points, ids = box_corners(root)
    equipment = (root/'SimpleGame/Assets/Equipment/axe.mesh').read_bytes()
    _, ne, _, _, hand, _, *socket = struct.unpack_from('<4sIIIIi10f', equipment)
    axe = np.frombuffer(equipment, '<f4', offset=64, count=ne*9).reshape(ne,9)
    rotation = Rotation.from_quat(socket[6:]).as_matrix()
    grip = np.array(socket[3:6])
    gap = 0.
    floor = 1.
    axe_floor = 10.
    blade_path = []
    right_floor = 10.
    blade = axe[axe[:,1] > axe[:,1].max()-.35, :3].mean(axis=0)
    for time in np.linspace(0, duration, 271):
        pose = sample(keys, time, duration)
        assert np.allclose(np.linalg.det(pose[:,:3,:3]), 1, atol=1e-5)
        for j, (_, parent, pivot) in enumerate(BONES):
            if parent < 0:
                continue
            p = np.append(pivot, 1)
            gap = max(gap, float(np.linalg.norm((pose[parent]@p-pose[j]@p)[:3])))
        body = np.einsum('nij,nj->ni', pose[ids], points)[:, :3]
        floor = min(floor, float(body[:,1].min())*2.1)
        transform = pose[hand,:3,:3]@rotation
        hand_position = (pose[hand]@np.append(grip,1))[:3]*2.1
        equipped = axe[:,:3]@transform.T+hand_position
        axe_floor = min(axe_floor, float(equipped[:,1].min()))
        blade_path.append(transform@blade+hand_position)
        runtime = right_handed(pose)
        right_grip = grip.copy()
        right_grip[0] *= -1
        right_position = (runtime[8] @ np.append(right_grip, 1))[:3] * 2.1
        right_marker = runtime[8, :3, :3] @ rotation @ np.array([.5, 1, 0]) + right_position
        original_marker = transform @ np.array([.5, 1, 0]) + hand_position
        assert np.allclose(right_marker, original_marker * [-1, 1, 1], atol=1e-6)
        runtime_body = np.einsum('nij,nj->ni', runtime[ids], points)[:, :3] * 2.1
        right_floor = min(right_floor, float(runtime_body[:, 1].min()))
        # The weapon origin and skinned palm use exactly the same bone matrix.
        assert np.allclose(equipped[0]-transform@axe[0,:3], hand_position, atol=1e-6)
    assert gap < .0015, gap
    assert floor > -.0001, floor
    assert axe_floor > -.02, ('axe intersects floor', axe_floor)
    assert right_floor > -.0001, right_floor
    project = ET.parse(root/'SimpleGame/SimpleGame.vcxproj')
    ns = {'p':'http://schemas.microsoft.com/developer/msbuild/2003'}
    target = project.find("p:Target[@Name='CopyPrototypeResources']", ns)
    assert any(item.attrib['Include'].endswith('player.attack')
               for item in target.findall('.//p:PrototypePlayer', ns))
    assert target.find("p:Copy[@SourceFiles='@(PrototypePlayer)']", ns) is not None
    ET.parse(root/'SimpleGame/SimpleGame.vcxproj.filters')
    world = (root/'SimpleGame/PrototypeWorld.cpp').read_text(encoding='utf-8')
    cave = (root/'SimpleGame/PrototypeCrystalCave.cpp').read_text(encoding='utf-8')
    scene = (root/'SimpleGame/PrototypeScene.cpp').read_text(encoding='utf-8')
    assert world.count('UpdatePlayerAttackSweep(previousAttackTime);') == 1
    assert 'previousAttackTime > 0' in world and 'm_playerAttackEquipmentTransform =' in world
    assert 'CavePlayerAttackHits(monster, contact)' in cave
    inputs = (root/'SimpleGame/SimpleGame.cpp').read_text(encoding='utf-8')
    assert 'world->StartPlayerAttack();' in inputs and '!world->EconomyClick(x, y)' in inputs
    shield_pose = (root/'SimpleGame/PlayerShieldPose.h').read_text(encoding='utf-8')
    assert 'pose = RightHandedAttack(pose);' in shield_pose
    assert 'm_caveAttackTime' not in cave and 'm_caveAttackHit' not in cave
    for function in ('DrawPlayerModel', 'DrawPlayerEquipment'):
        assert re.search(function + r'\(.*?PlayerAttack::Elapsed\(m_playerAttackTime\)', scene, re.S)
    assert 'DrawPlayerAttackTrail();' in scene and 'PlayerAttack::Strip(' in scene
    assert 'm_caveLayout.ClearSight(' in world

    # The blade travels sideways AND down between windup and follow-through.
    endpoints = []
    for time in (.28, .48):
        pose = sample(keys, time, duration)
        endpoints.append(pose[hand,:3,:3]@rotation@blade+(pose[hand]@np.append(grip,1))[:3]*2.1)
    diagonal = endpoints[1]-endpoints[0]
    assert abs(diagonal[0]) > .5 and diagonal[1] < -.5, diagonal

    print(json.dumps(dict(samples=count, duration=duration, impact=impact,
                          max_joint_gap_metres=gap*2.1, lowest_body=floor,
                          lowest_axe=axe_floor, blade_travel_metres=float(np.ptp(blade_path,axis=0).max()),
                          runtime_right_hand=True, right_handed_body_floor=right_floor,
                          diagonal_blade_delta=diagonal.tolist(), shared_blade_path=True,
                          runtime_right_diagonal_delta=(diagonal * [-1, 1, 1]).tolist(),
                          one_shot_endpoint=True, deployment=True), indent=2))


if __name__ == '__main__':
    main()
