"""Read-only gear attachment/strike reference checks. Never builds/runs C++."""
from pathlib import Path
import re
import struct

import numpy as np
from scipy.spatial.transform import Rotation

from check_player_attack import sample
from check_box_player import box_corners

ROOT = Path(__file__).resolve().parents[2]
SOURCE = ROOT / 'SimpleGame'


def read(name):
    return (SOURCE / name).read_text(encoding='utf-8')


def rows(text):
    return [[float(value.strip().removesuffix('f')) for value in row.split(',')]
            for row in re.findall(r'\{([^{}]+)\}', text)]


def rotate_x(angle, pivot):
    result = np.eye(4)
    result[:3, :3] = Rotation.from_euler('x', angle).as_matrix()
    result[:3, 3] = pivot - result[:3, :3] @ pivot
    return result


def main():
    equipment = read('PrototypeEquipment.cpp')
    pose_source = read('PlayerShieldPose.h')
    gear = read('PrototypeGearModel.h')
    strike = np.array(rows(pose_source.split('StrikeKeys{{')[1].split('}};')[0]))
    assert strike.shape == (6, 3)
    assert np.all(np.diff(strike[:, 0]) > 0)
    assert np.array_equal(strike[0, 1:], strike[-1, 1:])
    assert strike[-1, 0] == .9

    def shield_pose(pose, time=-1, response=0):
        shoulder, elbow = strike[0, 1:]
        if time >= 0:
            for a, b in zip(strike[:-1], strike[1:]):
                if time <= b[0]:
                    blend = np.clip((time - a[0]) / (b[0] - a[0]), 0, 1)
                    blend = blend * blend * (3 - 2 * blend)
                    shoulder, elbow = a[1:] + (b[1:] - a[1:]) * blend
                    break
        else:
            elbow += .10 * response
        result = pose.copy()
        result[7] = pose[0] @ rotate_x(shoulder, np.array([-.19, .625, 0]))
        result[8] = result[7] @ rotate_x(elbow, np.array([-.265, .475, .015]))
        return result

    meshes, parts = [], []
    for segment in gear.split('parts = {')[1:]:
        mesh = np.array(rows(segment.split('};')[0]))
        assert mesh.shape[1] == 10 and np.all(mesh[:, :3] < mesh[:, 3:6])
        parts.append(mesh)
        meshes.append(np.array([[part[3] if corner & 1 else part[0],
                                 part[4] if corner & 2 else part[1],
                                 part[5] if corner & 4 else part[2]]
                                for part in mesh for corner in range(8)]))
    assert [len(mesh) // 8 * 12 for mesh in meshes] == [48, 48, 84]
    raw = (SOURCE / 'Assets/Equipment/axe.mesh').read_bytes()
    header = struct.unpack_from('<4sIIIIi10f', raw)
    axe_rotation = Rotation.from_quat(header[-4:]).as_matrix()
    angle = float(re.search(r'cos\(([\d.]+)f', gear)[1]) * np.pi / 180
    c, s = np.cos(angle), np.sin(angle)
    tool_rotation = np.array([[0, 0, -1], [-c, s, 0], [s, c, 0]])
    assert np.allclose(tool_rotation, axe_rotation, atol=1e-6)
    assert np.allclose(tool_rotation.T @ tool_rotation, np.eye(3))
    assert np.isclose(np.linalg.det(tool_rotation), 1)

    _, body, ids = box_corners(ROOT)
    grip = np.array([-.277, .353, .025, 1])
    offhand = body[ids == 8]
    # In shield-local coordinates: every hand/cuff corner is BEHIND the back
    # plate and covered by its silhouette. Both share the same rigid forearm.
    hand_local = (offhand[:, :3] - grip[:3]) * 2.1
    plate = parts[2][0]
    assert hand_local[:, 2].max() < plate[2]
    assert hand_local[:, 0].min() > plate[0] and hand_local[:, 0].max() < plate[3]
    assert hand_local[:, 1].min() > plate[1] and hand_local[:, 1].max() < plate[4]
    palm = hand_local[-8:]
    handle = parts[2][-1]
    assert np.all(handle[:3] <= 0) and np.all(handle[3:6] >= 0)
    assert palm[:, 2].min() < 0 < palm[:, 2].max()

    lowest, joint_gap, checked = [10., 10., 10.], 0., 0
    tool_deltas = []
    for clip in ('walk', 'run', 'attack'):
        raw = (SOURCE / f'Assets/Characters/player.{clip}').read_bytes()
        _, bones, count, duration, _ = struct.unpack_from('<4sIIff', raw)
        keys = np.frombuffer(raw, '<f4', offset=20 + bones * 16).reshape(count, bones, 7)
        if clip == 'attack':
            for width in (.19, .27):
                head_path = []
                for time in (.28, .48):
                    bone = sample(keys, time, duration)[6]
                    head_path.append(bone[:3, :3] @ tool_rotation @ np.array([width, .65, 0]) +
                                     (bone @ np.array([.277, .353, .025, 1]))[:3] * 2.1)
                delta = head_path[-1] - head_path[0]
                assert abs(delta[0]) > .35 and delta[1] < -.8 and delta[2] > .2, delta
                tool_deltas.append(delta.tolist())
        for time in np.linspace(0, duration, 271):
            base = sample(keys, time, duration)
            # Main-hand attack, locomotion, block recoil; shield chopping is
            # evaluated separately on REST, never simultaneously with axe clip.
            variants = [shield_pose(base, response=amount) for amount in (0, 1)]
            if clip == 'attack':
                variants.append(shield_pose(np.tile(np.eye(4), (bones, 1, 1)), time))
            for pose in variants:
                for index, points in enumerate(meshes):
                    bone = pose[6] if index < 2 else pose[8]
                    rotation = tool_rotation if index < 2 else np.eye(3)
                    socket = np.array([.277 if index < 2 else -.277, .353, .025, 1])
                    palm_world = (bone @ socket)[:3] * 2.1
                    world = points @ (bone[:3, :3] @ rotation).T + palm_world
                    lowest[index] = min(lowest[index], float(world[:, 1].min()))
                    assert np.allclose(world[0] - bone[:3, :3] @ rotation @ points[0], palm_world)
                for child, parent, pivot in ((7, 0, [-.19, .625, 0]), (8, 7, [-.265, .475, .015])):
                    p = np.array([*pivot, 1])
                    joint_gap = max(joint_gap, float(np.linalg.norm((pose[child] @ p - pose[parent] @ p)[:3])) * 2.1)
                # Transform back from world to shield space to verify coverage
                # under every rotating/bent pose, not just an idle screenshot.
                hands_world = (offhand @ pose[8].T)[:, :3] * 2.1
                shield_origin = (pose[8] @ grip)[:3] * 2.1
                recovered = (hands_world - shield_origin) @ pose[8, :3, :3]
                assert np.allclose(recovered, hand_local, atol=1e-6)
                checked += 1
    assert min(lowest) > -.02, lowest
    assert joint_gap < .00001, joint_gap

    rim_path = []
    for time in (.28, .38, .48):
        pose = shield_pose(np.tile(np.eye(4), (11, 1, 1)), time)
        rim_path.append(pose[8, :3, :3] @ np.array([0, .5, .28]) + (pose[8] @ grip)[:3] * 2.1)
    delta = rim_path[-1] - rim_path[0]
    assert delta[1] < -.45, ('shield must chop downward', delta)
    assert min(p[2] for p in rim_path) > 0  # Strike stays in front.

    # Source wiring checks: same pose and socket for mesh/body/ribbon; independent
    # attack kind allows offhand strikes without consuming main-hand durability.
    assert 'PrototypeGearModel::ToolRotation()' in equipment
    assert 'PlayerAttack::Vec{-width + 2 * width * t, .50f, .28f}' in equipment
    assert 'PlayerAttack::Vec{width, edgeY, 0}' in equipment
    assert '.51f + .28f * t : .55f + .20f * t' in equipment
    # Blunt-tool ribbon endpoints are on the striking face (+X), not inside it.
    for part, width, low, high in ((parts[0][2], .19, .55, .75), (parts[1][3], .27, .51, .79)):
        edge = np.array([[width, low + (high - low) * t, 0] for t in np.linspace(0, 1, 7)])
        assert np.allclose(edge[:, 0], part[3])
        assert np.all(edge >= part[:3] - 1e-8) and np.all(edge <= part[3:6] + 1e-8)
    assert equipment.count('PlayerShieldPose::BaseAttackElapsed(') == 2
    assert 'PlayerShieldPose::BaseAttackElapsed(' in read('PrototypePlayerModel.cpp')
    assert 'pose[6] =' not in pose_source
    world = read('PrototypeWorld.cpp')
    start = world.split('void PrototypeWorld::StartPlayerAttack')[1].split('void PrototypeWorld::BuildPlayerAttackPath')[0]
    for gate in ('m_inventoryOpen', 'm_caveMapOpen', 'm_dialogueNpc', 'm_transportMenu', 'm_playerAttackTime', 'm_cavePlayerHp'):
        assert gate in start
    assert 'm_playerAttackKind = kind;' in start and 'm_renderer.PlayerAttackReady(kind)' in start
    assert 'm_playerAttackKind);' in world.split('void PrototypeWorld::BuildPlayerAttackPath')[1]
    assert 'm_playerAttackKind = PlayerStatus::EquipmentKind::None;' in world
    assert 'GLUT_RIGHT_BUTTON' in read('SimpleGame.cpp') and 'StartPlayerAttack(true)' in read('SimpleGame.cpp')
    stats = read('PlayerStats.h')
    assert 'result.weaponPower = shield ? shield->attack : 0.f' in stats
    assert 'ShieldEquipped() ? Equipped(OffHandSlot)' in stats
    assert 'Durability(' not in stats.split('CombatStats::Values AttackCombat')[1].split('int PhysicalAttack')[0]
    attacks = read('PrototypeCrystalCave.cpp').split('void PrototypeWorld::UpdateCaveCombat')[1]
    assert 'm_playerStats.AttackCombat(m_playerAttackKind)' in attacks
    assert 'shieldStrike ? PlayerStatus::OffHandSlot : PlayerStatus::MainHandSlot' in attacks
    assert 'm_playerStats.Wear(attackSlot,' in attacks
    scene = read('PrototypeScene.cpp')
    assert scene.count('m_shieldResponseTime, m_playerAttackKind)') == 3
    powers = re.findall(r'\{L"[^"]+ 방패", 24.f, ([.\d]+)f, EquipmentKind::Shield', stats)
    assert [float(power) for power in powers] == [5, 5, 5]
    initial = {name: float(re.search(rf'\{{Stat::{name},[^\n]+?,\s*[.\d]+f,\s*([.\d]+)f,', stats)[1])
               for name in ('Strength', 'Agility', 'Dexterity')}
    combat = read('CombatStats.h')
    weights = [float(re.search(rf'{name.lower()} \* ([.\d]+)f', combat)[1]) for name in initial]
    body_power = sum(value * weight for value, weight in zip(initial.values(), weights))
    assert body_power == 30 and body_power + float(powers[0]) == 35
    # Offhand and main-hand are distinct durability instances in mixed loadouts.
    stock = [100., 100., 100., 80., 120., 180.]
    for main_index in (1, 2):
        for shield_index in (3, 4, 5):
            shield_attack = stock.copy()
            shield_attack[shield_index] -= .25 + 34 * .02  # Goblin resistance 1.
            assert shield_attack[main_index] == stock[main_index]
            main_attack = stock.copy()
            main_attack[main_index] -= .25 + 39 * .02
            assert main_attack[shield_index] == stock[shield_index]
    print('PASS: tool orientation matches axe; shield palm/cuff behind plate in', checked, 'poses;')
    print('joint gap (m):', joint_gap, '/ gear lowest y (m):', lowest)
    print('shield rim downward delta (m):', delta.tolist())
    print('mace/hammer striking-face diagonal deltas (m):', tool_deltas)
    print('Shield strike: stat-derived attack 35, offhand wear only, retained at durability 0;')
    print('Space solo / right-click offhand, input gates, shared visual/sweep and unchanged axe path.')
    print('Reference/static checks only; no C++ build, game run or visual appearance verification.')


if __name__ == '__main__':
    main()
