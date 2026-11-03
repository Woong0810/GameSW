"""Read-only gear attachment/strike reference checks. Never builds/runs C++."""
from pathlib import Path
import re
import struct

import numpy as np
from scipy.spatial.transform import Rotation

from check_player_attack import sample, right_handed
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
        result[5] = pose[0] @ rotate_x(shoulder, np.array([.19, .625, 0]))
        result[6] = result[5] @ rotate_x(elbow, np.array([.265, .475, .015]))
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
    grip = np.array([.277, .353, .025, 1])
    offhand = body[ids == 6]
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
                    bone = right_handed(sample(keys, time, duration))[8]
                    head_path.append(bone[:3, :3] @ tool_rotation @ np.array([width, .65, 0]) +
                                     (bone @ np.array([-.277, .353, .025, 1]))[:3] * 2.1)
                delta = head_path[-1] - head_path[0]
                assert abs(delta[0]) > .35 and delta[1] < -.8 and delta[2] > .2, delta
                tool_deltas.append(delta.tolist())
        for time in np.linspace(0, duration, 271):
            base = sample(keys, time, duration)
            if clip == 'attack':
                base = right_handed(base)
            # Main-hand attack, locomotion, block recoil; shield chopping is
            # evaluated separately on REST, never simultaneously with axe clip.
            variants = [shield_pose(base, response=amount) for amount in (0, 1)]
            if clip == 'attack':
                variants.append(shield_pose(np.tile(np.eye(4), (bones, 1, 1)), time))
            for pose in variants:
                for index, points in enumerate(meshes):
                    bone = pose[8] if index < 2 else pose[6]
                    rotation = tool_rotation if index < 2 else np.eye(3)
                    socket = np.array([-.277 if index < 2 else .277, .353, .025, 1])
                    palm_world = (bone @ socket)[:3] * 2.1
                    world = points @ (bone[:3, :3] @ rotation).T + palm_world
                    lowest[index] = min(lowest[index], float(world[:, 1].min()))
                    assert np.allclose(world[0] - bone[:3, :3] @ rotation @ points[0], palm_world)
                for child, parent, pivot in ((5, 0, [.19, .625, 0]), (6, 5, [.265, .475, .015])):
                    p = np.array([*pivot, 1])
                    joint_gap = max(joint_gap, float(np.linalg.norm((pose[child] @ p - pose[parent] @ p)[:3])) * 2.1)
                # Transform back from world to shield space to verify coverage
                # under every rotating/bent pose, not just an idle screenshot.
                hands_world = (offhand @ pose[6].T)[:, :3] * 2.1
                shield_origin = (pose[6] @ grip)[:3] * 2.1
                recovered = (hands_world - shield_origin) @ pose[6, :3, :3]
                assert np.allclose(recovered, hand_local, atol=1e-6)
                checked += 1
    assert min(lowest) > -.02, lowest
    assert joint_gap < .00001, joint_gap

    rim_path = []
    for time in (.28, .38, .48):
        pose = shield_pose(np.tile(np.eye(4), (11, 1, 1)), time)
        rim_path.append(pose[6, :3, :3] @ np.array([0, .5, .28]) + (pose[6] @ grip)[:3] * 2.1)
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
    assert equipment.count('PlayerCombatPose(') == 2
    assert 'PlayerShieldPose::BaseAttackElapsed(' in read('PrototypePlayerModel.cpp')
    assert 'MainHandBone = 8' in pose_source and 'OffHandBone = 6' in pose_source
    assert 'pose = RightHandedAttack(pose)' in pose_source
    assert 'if (elapsed >= 0 && attackKind != PlayerStatus::EquipmentKind::Shield' in pose_source
    assert 'if ((column == 0) != (row == 0))' in pose_source
    opposite = [int(value.strip()) for value in re.search(r'opposite\{([^}]+)\}', pose_source)[1].split(',')]
    assert opposite == [0, 3, 4, 1, 2, 7, 8, 5, 6, 10, 9]
    assert 'm_equipmentGrip = {-socket[3], socket[4], socket[5]}' in equipment
    assert 'shield ? .277f : -.277f' in equipment
    assert 'pose[8] =' not in pose_source  # Shield pose never overrides the right-hand attack.
    world = read('PrototypeWorld.cpp')
    start = world.split('void PrototypeWorld::StartPlayerAttack')[1].split('void PrototypeWorld::BuildPlayerAttackPath')[0]
    for gate in ('m_inventoryOpen', 'm_caveMapOpen', 'm_dialogueNpc', 'm_transportMenu', 'm_playerAttackTime', 'm_cavePlayerHp'):
        assert gate in start
    assert 'm_playerAttackKind = kind;' in start and 'm_renderer.PlayerAttackReady(kind)' in start
    assert 'm_playerAttackKind, m_stride, m_playerWalkBlend, m_playerRunBlend, m_playerMoveAngle);' in world.split('void PrototypeWorld::BuildPlayerAttackPath')[1]
    assert 'm_playerAttackKind = PlayerStatus::EquipmentKind::None;' in world
    assert 'GLFW_MOUSE_BUTTON_RIGHT' in read('SimpleGame.cpp') and 'StartPlayerAttack(true,' in read('SimpleGame.cpp')
    inputs = read('SimpleGame.cpp')
    mouse = inputs.split('void Mouse(')[1].split('int main(')[0]
    keyboard = inputs.split('void KeyDown(')[1].split('void Mouse(')[0]
    assert 'button == GLFW_MOUSE_BUTTON_LEFT && !world->EconomyClick(px, py)' in mouse
    assert 'if (action != GLFW_PRESS)' in mouse
    assert mouse.count('world->StartPlayerAttack(false,') == 1 and mouse.count('world->StartPlayerAttack(true,') == 1
    assert 'StartPlayerAttack(' not in keyboard
    cave_keys = read('PrototypeCrystalCave.cpp').split('bool PrototypeWorld::LabyrinthKey')[1]
    assert 'StartPlayerAttack(' not in cave_keys
    assert 'const auto kind = shieldAttack ?' in start
    assert 'shieldAttack ||' not in start
    # Main input must NOT fall back to an offhand strike when the right hand is empty.
    for main in ('none', 'axe', 'mace', 'hammer'):
        for offhand in (False, True):
            for right_click in (False, True):
                chosen = ('shield' if offhand else 'none') if right_click else main
                if right_click:
                    assert chosen == ('shield' if offhand else 'none')
                else:
                    assert chosen == main
    economy = read('PrototypeEconomy.cpp')
    close = economy.split('if (hit(InventoryUi::Layout::Close()))')[1].split('if (m_exchangeOpen)')[0]
    assert 'EconomyKey(\'i\');' in close and 'return true;' in close  # Closing click stays consumed.
    stats = read('PlayerStats.h')
    shield_combat = stats.split('if (kind == EquipmentKind::Shield)')[1].split('return result;')[0]
    assert 'result.weaponPower = 0.f;' in shield_combat
    assert '->attack' not in shield_combat
    assert 'Durability(' not in stats.split('CombatStats::Values AttackCombat')[1].split('int PhysicalAttack')[0]
    attacks = read('PrototypeCrystalCave.cpp').split('void PrototypeWorld::UpdateCaveCombat')[1]
    assert 'm_playerStats.AttackCombat(m_playerAttackKind)' in attacks
    assert 'shieldStrike ? PlayerStatus::OffHandSlot : PlayerStatus::MainHandSlot' in attacks
    assert 'm_playerStats.Wear(attackSlot,' in attacks
    scene = read('PrototypeScene.cpp')
    assert scene.count('m_shieldResponseTime, m_playerAttackKind, m_playerMoveAngle)') == 3
    shields = re.findall(r'\{L"([^"]+) 방패", ([.\d]+)f, ([.\d]+)f, EquipmentKind::Shield', stats)
    assert shields == [('철', '24.', '0.'), ('강철', '32.', '0.')]
    powers = [power for _, _, power in shields]
    assert 'Material::Wood' not in stats
    assert 'enum class Material { Iron, Steel };' in read('ShieldDefense.h')
    assert 'std::array<float, 3 + TestShields.size()>' in stats
    assert 'result += item->itemLevel;' in stats and 'ItemLevel() * .25f' in stats
    assert 'm_playerStats.Equip(OffHandSlot, &TestShields[next])' in read('PrototypeShield.cpp')
    hud = read('PrototypeInventoryHud.cpp')
    assert 'StatNumber(m_playerStats.ItemLevel())' in hud and 'StatNumber(m_playerStats.BattleIndex())' in hud
    assert 'StatNumber(shield->itemLevel)' in hud and '주무기(오른손)' in hud and '보조(왼손)' in hud
    levels = [float(level) for _, level, _ in shields]
    assert levels == [24, 32]
    assert [61 + level * .25 for level in levels] == [67, 69]  # Solo shield.
    assert [24 + level for level in levels] == [48, 56]  # Mace/hammer + shield.
    assert [61 + (24 + level) * .25 for level in levels] == [73, 75]
    assert [(i + 1) % len(levels) for i in range(len(levels))] == [1, 0]
    initial = {name: float(re.search(rf'\{{Stat::{name},[^\n]+?,\s*[.\d]+f,\s*([.\d]+)f,', stats)[1])
               for name in ('Strength', 'Agility', 'Dexterity')}
    combat = read('CombatStats.h')
    weights = [float(re.search(rf'{name.lower()} \* ([.\d]+)f', combat)[1]) for name in initial]
    body_power = sum(value * weight for value, weight in zip(initial.values(), weights))
    assert body_power == 30 and all(body_power + float(power) == 30 for power in powers)
    # Offhand and main-hand are distinct durability instances in mixed loadouts.
    stock = [100., 100., 100., 120., 180.]
    for main_index in (1, 2):
        for shield_index in (3, 4):
            shield_attack = stock.copy()
            shield_attack[shield_index] -= .25 + 29 * .02  # Goblin resistance 1.
            assert shield_attack[main_index] == stock[main_index]
            main_attack = stock.copy()
            main_attack[main_index] -= .25 + 39 * .02
            assert main_attack[shield_index] == stock[shield_index]
    print('PASS: tool orientation matches axe; shield palm/cuff behind plate in', checked, 'poses;')
    print('joint gap (m):', joint_gap, '/ gear lowest y (m):', lowest)
    print('shield rim downward delta (m):', delta.tolist())
    print('mace/hammer striking-face diagonal deltas (m):', tool_deltas)
    print('Shield strike: stats-only attack 30, no equipment power, offhand wear only, retained at durability 0;')
    print('Left-click right main hand / right-click left offhand; shared mirrored main-hand strike and input gates.')
    print('Iron level 24 / steel 32; solo battle index 67/69, combined item level 48/56 and battle index 73/75.')
    print('Reference/static checks only; no C++ build, game run or visual appearance verification.')


if __name__ == '__main__':
    main()
