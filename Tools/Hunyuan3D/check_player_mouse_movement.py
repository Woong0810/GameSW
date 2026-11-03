"""Reference/static checks for mouse aim and directional rigid locomotion; no build."""
from pathlib import Path
import math
import re
import struct
import xml.etree.ElementTree as ET
import numpy as np
from player_rig import BONES
from check_player_attack import matrices

ROOT = Path(__file__).resolve().parents[2]
SOURCE = ROOT / 'SimpleGame'


def read(name):
    return (SOURCE / name).read_text(encoding='utf-8')


def mix(a, b, t):
    result = a*(1-t)+b*t
    sign = np.where(np.sum(a[:, 3:]*b[:, 3:], axis=1) < 0, -1, 1)
    result[:, 3:] = a[:, 3:]*(1-t)+b[:, 3:]*sign[:, None]*t
    result[:, 3:] /= np.linalg.norm(result[:, 3:], axis=1)[:, None]
    return result


def sample(keys, phase):
    frame = (phase % 1)*(len(keys)-1)
    index = min(int(frame), len(keys)-2)
    return mix(keys[index], keys[index+1], frame-index)


def clip(name):
    data = (SOURCE / 'Assets/Characters' / f'player.{name}').read_bytes()
    _, bones, count, _, distance = struct.unpack_from('<4sIIff', data)
    return np.frombuffer(data, '<f4', offset=20 + 16*bones).reshape(count, bones, 7), distance


walk, walk_distance = clip('walk')
run, run_distance = clip('run')
rest = np.zeros((11, 7))
rest[:, 6] = 1
parts = []
for line in read('BoxPlayerModel.h').splitlines():
    match = re.match(r'\s*\{([-\d.f, ]+)\}', line)
    if match:
        values = [float(v.strip().removesuffix('f')) for v in match[1].split(',')]
        if len(values) == 10:
            parts.append(values)


def foot_vertices(pose):
    points = []
    for p in parts:
        if int(p[9]) not in (9, 10):
            continue
        for corner in range(8):
            xyz = [p[a+3] if corner & (1 << a) else p[a] for a in range(3)]
            points.append((pose[int(p[9])] @ np.r_[xyz, 1])[:3])
    return np.array(points)


def hip_turn(angle, pivot):
    result = np.eye(4)
    c, s = math.cos(angle), math.sin(angle)
    result[:3, :3] = [[c, 0, s], [0, 1, 0], [-s, 0, c]]
    result[:3, 3] = pivot - result[:3, :3] @ pivot
    return result


def directional(pose, upper, angle):
    result = pose.copy()
    if abs(angle) < .00001:
        return result
    floor = foot_vertices(pose)[:, 1].min()
    result[[0, 5, 6, 7, 8]] = upper[[0, 5, 6, 7, 8]]
    for thigh, foot in ((1, 9), (3, 10)):
        original_foot = result[foot].copy()
        pivot = np.array(BONES[thigh][2])
        wanted = (result[0] @ np.r_[pivot, 1])[:3]
        current = (result[thigh] @ np.r_[pivot, 1])[:3]
        turn = hip_turn(angle, current)
        for bone in (thigh, thigh+1, foot):
            result[bone] = turn @ result[bone]
            result[bone, :3, 3] += wanted - current
        ankle = np.array(BONES[foot][2])
        target = (result[foot] @ np.r_[ankle, 1])[:3]
        result[foot, :3, :3] = original_foot[:3, :3]
        result[foot, :3, 3] = target - result[foot, :3, :3] @ ankle
    result[:, 1, 3] += floor - foot_vertices(result)[:, 1].min()
    return result


def pose_at(phase, blend, angle, movement_weight=1):
    w, r = sample(walk, phase), sample(run, phase)
    source = matrices(mix(rest, mix(w, r, blend), movement_weight))
    upper = matrices(mix(rest, mix(w, r, blend * max(0, math.cos(angle))), movement_weight))
    return source, directional(source, upper, angle * movement_weight)


# Projection/inverse across yaw, pitch, viewport, zoom, camera height and player height.
aim_cases = 0
for yaw in (-2.5, -.4, 0, .12, 1.7):
    c, s = math.cos(yaw), math.sin(yaw)
    for pitch in (.35, .65, 1.05, 1.5):
        for width, height in ((640, 480), (1280, 800), (1920, 1080)):
            for zoom in (2, 6, 12):
                scale = min(width/460, height/340)*zoom
                camera = np.array([7., 12., -4.])
                player = np.array([10., 2.5, 8.])
                def project(p):
                    x, y, z = p-camera
                    return np.array([width*.5+(x*c-z*s)*scale,
                                     height*.5+((x*s+z*c)*math.sin(pitch)-y*math.cos(pitch))*scale])
                for heading in np.arange(8)*math.pi/4:
                    target = player + np.array([math.sin(heading)*6, 0, math.cos(heading)*6])
                    dx, dy = project(target)-project(player)
                    right, forward = dx/scale, dy/(scale*math.sin(pitch))
                    recovered = np.array([right*c+forward*s, -right*s+forward*c])
                    assert np.allclose(recovered, (target-player)[[0, 2]], atol=1e-10)
                    aim_cases += 1

# Walk/Run phase, rigid lengths, loop closure and grounding in all eight directions.
max_gap = 0
checks = 0
for blend in (0, .5, 1):
    for angle in np.arange(8)*math.pi/4:
        for phase in np.linspace(0, 1, 121):
            source, pose = pose_at(phase, blend, angle)
            assert np.isfinite(pose).all()
            assert np.allclose(np.linalg.det(pose[:, :3, :3]), 1, atol=1e-6)
            assert np.allclose(pose[[9, 10], :3, :3], source[[9, 10], :3, :3])
            assert np.allclose(foot_vertices(source)[:, 1].min(), foot_vertices(pose)[:, 1].min(), atol=1e-9)
            if angle == 0:
                assert np.array_equal(source, pose)  # Preferred forward walk retained.
            for thigh, foot in ((1, 9), (3, 10)):
                hip, knee, ankle = [np.r_[BONES[b][2], 1] for b in (thigh, thigh+1, foot)]
                for bone, pivot in ((thigh, knee), (thigh+1, ankle)):
                    # Preserve original chain exactly, including the preferred walk's legacy offsets.
                    other = thigh+1 if bone == thigh else foot
                    gap = np.linalg.norm((pose[bone]@pivot-pose[other]@pivot)[:3])
                    original_gap = np.linalg.norm((source[bone]@pivot-source[other]@pivot)[:3])
                    assert abs(gap-original_gap) < 1e-7
                    if blend == 1:
                        max_gap = max(max_gap, gap)
                hip_gap = np.linalg.norm((pose[0]@hip-pose[thigh]@hip)[:3])
                original_hip_gap = np.linalg.norm((source[0]@hip-source[thigh]@hip)[:3])
                assert hip_gap <= original_hip_gap + 1e-7
                for bone, a, b in ((thigh, hip, knee), (thigh+1, knee, ankle)):
                    assert abs(np.linalg.norm((pose[bone]@a-pose[bone]@b)[:3])-
                               np.linalg.norm(a[:3]-b[:3])) < 1e-7
            checks += 1
        assert np.allclose(pose_at(0, blend, angle)[1], pose_at(1, blend, angle)[1], atol=1e-5)

# Idle and shield attack use the true resting legs, not a leftover side/back twist.
for angle in np.arange(8)*math.pi/4:
    for weight in (0, .2, .8):
        for phase in (.1, .5, .9):
            source, pose = pose_at(phase, 1, angle, weight)
            assert np.isfinite(pose).all()
            assert np.allclose(foot_vertices(source)[:, 1].min(), foot_vertices(pose)[:, 1].min())
            if weight == 0:
                assert np.array_equal(pose, matrices(rest))

# A planted foot moves opposite travel, not the aim, in the contact part of the run.
stance_drift = 0
for angle in np.arange(8)*math.pi/4:
    contacts = []
    for phase in np.linspace(.04, .26, 12):
        pose = pose_at(phase, 1, angle)[1]
        ankle = (pose[9] @ np.r_[BONES[9][2], 1])[:3]
        ankle += phase*run_distance*np.array([math.sin(angle), 0, math.cos(angle)])
        contacts.append(ankle)
    drift = np.max(np.abs(np.array(contacts)-contacts[0]))
    stance_drift = max(stance_drift, drift)
    # Sub-millimetre drift from interpolated baked hip translations, never a stretched leg.
    assert drift < .00025, (angle, drift)

# Input gates, attack repathing, cache and shared body/equipment animation routing.
world, app = read('PrototypeWorld.cpp'), read('SimpleGame.cpp')
update = world.split('void PrototypeWorld::Update(float')[1].split('void PrototypeWorld::Zoom')[0]
assert 'm_facing = std::atan2(dx, dz)' not in update
assert update.index('UpdatePlayerAim(false);') < update.index('UpdatePlayerAttackSweep(previousAttackTime);')
assert 'm_player.x - before.x' in update and 'PlayerControl::LocalMovementAngle' in update
assert all(f'glfwSet{callback}Callback(window,{handler});' in app for callback, handler in
           [('CursorPos', 'Motion'), ('CursorEnter', 'Entry')])
mouse = app.split('void Mouse(')[1].split('void Motion(')[0]
assert mouse.index('UpdatePointer(x,y)') < mouse.index('world->StartPlayerAttack(false,')
assert 'glfwGetCursorPos(window,&x,&y)' in app and 'ApplicationInput::PixelCoordinate' in app
aim = world.split('void PrototypeWorld::UpdatePlayerAim(bool rebaseAttack)')[1].split('void PrototypeWorld::StartPlayerAttack')[0]
assert all(gate in aim for gate in ('m_observing', 'm_inventoryOpen', 'm_exchangeOpen', 'm_caveMapOpen',
                                   'm_dialogueNpc', 'm_transportMenu', 'm_cavePlayerHp <= 0', 'm_pointerValid'))
assert 'm_playerAttackTime > 0 && m_playerAttackPathReady && PlayerAttackTransformCurrent()' in aim
assert 'if (rebase)' in aim and 'BuildPlayerAttackPath();' in aim
assert 'm_playerAttackId' not in aim and 'CancelPlayerAttack' not in aim
path = world.split('void PrototypeWorld::BuildPlayerAttackPath()')[1].split('void PrototypeWorld::CancelPlayerAttack()')[0]
assert 'm_localAttackKind != m_playerAttackKind' in path and 'm_playerLocalAttackPath[i][j]' in path
assert 'clipWall(PlayerAttack::ExpandReach(point, origin))' in path
assert 'm_playerAttackId' not in path
model = read('PrototypePlayerModel.cpp')
assert 'if (!attacking)' in model and 'PlayerLocomotion::Directional' in model
assert 'const std::array<float, 5> inputs' in model and 'movementAngle}' in model
assert 'forwardRun = runBlend * (std::max)(0.f, std::cos(movementAngle))' in model
assert 'movementAngle * (std::clamp)(walkBlend, 0.f, 1.f), m_playerBones)' in model
assert read('PrototypeScene.cpp').count('m_shieldResponseTime, m_playerAttackKind, m_playerMoveAngle)') == 3
assert 'PlayerCombatPose(phase, walkBlend, runBlend, attackElapsed,' in read('PrototypeEquipment.cpp')
assert 'PlayerShieldPose::BaseAttackElapsed(attackElapsed, attackKind)' in model
for filename in ('SimpleGame.vcxproj', 'SimpleGame.vcxproj.filters'):
    ET.fromstring(read(filename))
    assert all(header in read(filename) for header in ('PlayerControl.h', 'PlayerLocomotion.h'))

print(f'PASS: {aim_cases} ground-plane aim cases; {checks} directional poses; fixed lengths,')
print(f'planted-foot travel, loop seams, forward clip preservation; max run joint gap {max_gap:.8f}.')
print(f'Run stance drift: {stance_drift*2.1*1000:.3f} mm at 210 cm player height.')
print('Mouse aim independent of WASD; click coordinates, modal/outside/death gates;')
print('shared body/gear direction, live attack rebase, cached local path, wall clipping and single-hit ID retained.')
print('Reference/static checks only; no C++ build, game run or visual verification.')
