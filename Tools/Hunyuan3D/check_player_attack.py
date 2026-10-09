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


def main():
    root = Path(__file__).resolve().parents[2]
    settings = json.loads(Path(__file__).with_name('player_attack.json').read_text())
    header = (root/'SimpleGame/PlayerAttack.h').read_text()
    duration = float(re.search(r'Duration = ([.\d]+)f', header)[1])
    impact = float(re.search(r'ImpactTime = ([.\d]+)f', header)[1])
    assert duration == settings['duration'] and impact == settings['impact_time']
    raw = (root/'SimpleGame/Assets/Characters/player.attack').read_bytes()
    magic, b, count, d, unused_distance = struct.unpack_from('<4sIIff', raw)
    mesh = (root/'SimpleGame/Assets/Characters/player.mesh').read_bytes()
    _, n, _, _, bones = struct.unpack_from('<4sIIII', mesh)
    assert magic == b'PAN1' and b == bones == len(BONES)
    assert abs(d-duration) < 1e-6 and unused_distance == 1.
    assert len(raw) == 20+16*b+count*b*28
    assert raw[20:20+16*b] == mesh[20:20+16*b]
    keys = np.frombuffer(raw, '<f4', offset=20+16*b).reshape(count, b, 7)
    assert np.isfinite(keys).all()
    assert np.allclose(np.linalg.norm(keys[:, :, 3:], axis=2), 1, atol=1e-5)
    assert np.allclose(matrices(keys[0]), np.tile(np.eye(4), (b,1,1)), atol=1e-5)
    assert np.allclose(matrices(keys[-1]), matrices(keys[0]), atol=1e-5)
    assert np.allclose(sample(keys, duration*2, duration), matrices(keys[-1]))
    vertices = np.frombuffer(mesh, '<f4', offset=20+16*b, count=n*17).reshape(n,17)
    ids, weights = vertices[:,9:13].astype(int), vertices[:,13:17]
    points = np.column_stack((vertices[:,:3], np.ones(n)))
    equipment = (root/'SimpleGame/Assets/Equipment/axe.mesh').read_bytes()
    _, ne, _, _, hand, _, *socket = struct.unpack_from('<4sIIIIi10f', equipment)
    axe = np.frombuffer(equipment, '<f4', offset=64, count=ne*9).reshape(ne,9)
    rotation = Rotation.from_quat(socket[6:]).as_matrix()
    grip = np.array(socket[3:6])
    gap = 0.
    floor = 1.
    axe_floor = 10.
    blade_path = []
    blade = axe[axe[:,1] > axe[:,1].max()-.35, :3].mean(axis=0)
    for time in np.linspace(0, duration, 271):
        pose = sample(keys, time, duration)
        assert np.allclose(np.linalg.det(pose[:,:3,:3]), 1, atol=1e-5)
        for j, (_, parent, pivot) in enumerate(BONES):
            if parent < 0:
                continue
            p = np.append(pivot, 1)
            gap = max(gap, float(np.linalg.norm((pose[parent]@p-pose[j]@p)[:3])))
        body = sum(np.einsum('nij,nj->ni', pose[ids[:,i]], points)*weights[:,i,None]
                   for i in range(4))[:,:3]
        floor = min(floor, float(body[:,1].min())*2.1)
        transform = pose[hand,:3,:3]@rotation
        hand_position = (pose[hand]@np.append(grip,1))[:3]*2.1
        equipped = axe[:,:3]@transform.T+hand_position
        axe_floor = min(axe_floor, float(equipped[:,1].min()))
        blade_path.append(transform@blade+hand_position)
        # The weapon origin and skinned palm use exactly the same bone matrix.
        assert np.allclose(equipped[0]-transform@axe[0,:3], hand_position, atol=1e-6)
    assert gap < .0015, gap
    assert floor > -.0001, floor
    assert axe_floor > -.02, ('axe intersects floor', axe_floor)
    # An impact is emitted once even if a tick skips the whole strike/recovery.
    for ticks in ([1/60]*100, [.1]*20, [.37, .04, .8], [1.5]):
        remaining, hits = duration, 0
        for dt in ticks:
            after = max(0., remaining-dt)
            hits += remaining > duration-impact and after <= duration-impact
            remaining = after
        assert hits == 1, ticks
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
    assert world.count('PlayerAttack::CrossedImpact(') == 1
    assert 'previousAttackTime > 0' in world and 'm_playerAttackHeading = m_facing;' in world
    assert 'StartPlayerAttack();' in cave and 'if (m_playerAttackImpact && m_cavePlayerHp > 0)' in cave
    assert 'm_caveAttackTime' not in cave and 'm_caveAttackHit' not in cave
    for function in ('DrawPlayerModel', 'DrawPlayerEquipment'):
        assert re.search(function + r'\(.*?PlayerAttack::Elapsed\(m_playerAttackTime\)', scene, re.S)
    assert 'PlayerAttack::InRange(dx, dz, m_playerAttackHeading)' in cave
    assert 'std::acos(PlayerAttack::ForwardCosine)' in scene and 'PlayerAttack::Range' in scene
    assert 'DrawPlayerAttackRange();' in scene and 'm_playerAttackRangeCached = true;' in scene
    assert 'm_caveLayout.ClearSight(' in scene

    # The blade travels sideways AND down between windup and follow-through.
    endpoints = []
    for time in (.28, .48):
        pose = sample(keys, time, duration)
        endpoints.append(pose[hand,:3,:3]@rotation@blade+(pose[hand]@np.append(grip,1))[:3]*2.1)
    diagonal = endpoints[1]-endpoints[0]
    assert abs(diagonal[0]) > .5 and diagonal[1] < -.5, diagonal

    radius = float(re.search(r'Range = ([.\d]+)f', header)[1])
    cosine = float(re.search(r'ForwardCosine = ([.\d]+)f', header)[1])
    half = np.arccos(cosine)
    for heading in (0, .4, 1.57, 3.14, -2.4):
        for relative, distance, expected in ((0, 2, True), (0, 3.01, False),
                                              (half-.001, 2, True), (half+.001, 2, False),
                                              (np.pi, 1, False)):
            dx, dz = distance*np.sin(heading+relative), distance*np.cos(heading+relative)
            inside = np.hypot(dx,dz) <= radius and dx*np.sin(heading)+dz*np.cos(heading) >= distance*cosine
            assert inside == expected
    print(json.dumps(dict(samples=count, duration=duration, impact=impact,
                          max_joint_gap_metres=gap*2.1, lowest_body=floor,
                          lowest_axe=axe_floor, blade_travel_metres=float(np.ptp(blade_path,axis=0).max()),
                          diagonal_blade_delta=diagonal.tolist(), shared_hit_sector=True,
                          one_shot_endpoint=True, impact_once=True, deployment=True), indent=2))


if __name__ == '__main__':
    main()
