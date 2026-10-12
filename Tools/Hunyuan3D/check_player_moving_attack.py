"""Moving-attack numerical references and wiring checks; no C++ build/game run."""
import math
import re
import struct

import numpy as np

from check_player_mouse_movement import (SOURCE, read, pose_at, foot_vertices, rest)
from check_player_attack import sample, right_handed, matrices
from check_gear_attacks import rotate_x, rows
from player_rig import BONES


def attack_layer(attack, lower):
    result = attack.copy()
    for thigh, foot in ((1, 9), (3, 10)):
        hip = np.r_[BONES[thigh][2], 1]
        delta = (attack[0] @ hip - lower[thigh] @ hip)[:3]
        for bone in (thigh, thigh+1, foot):
            result[bone] = lower[bone]
            result[bone, :3, 3] += delta
    result[:, 1, 3] += foot_vertices(lower)[:, 1].min() - foot_vertices(result)[:, 1].min()
    return result


def shield_pose(elapsed):
    result = matrices(rest)
    shoulder, elbow = shield_keys[0, 1:]
    for a, b in zip(shield_keys[:-1], shield_keys[1:]):
        if elapsed <= b[0]:
            t = np.clip((elapsed-a[0])/(b[0]-a[0]), 0, 1)
            shoulder, elbow = a[1:] + (b[1:]-a[1:])*t*t*(3-2*t)
            break
    result[5] = rotate_x(shoulder, np.array([.19, .625, 0]))
    result[6] = result[5] @ rotate_x(elbow, np.array([.265, .475, .015]))
    return result


raw = (SOURCE / 'Assets/Characters/player.attack').read_bytes()
_, bone_count, count, duration, _ = struct.unpack_from('<4sIIff', raw)
keys = np.frombuffer(raw, '<f4', offset=20+16*bone_count).reshape(count, bone_count, 7)
shield_keys = np.array(rows(read('PlayerShieldPose.h').split('StrikeKeys{{')[1].split('}};')[0]))
checked = 0
for running in (0, .5, 1):
    for moving in (0, .35, 1):
        for angle in np.arange(8)*math.pi/4:
            for phase in np.arange(6)/6:
                lower = pose_at(phase, running, angle, moving)[1]
                for elapsed in (0, .1, .28, .38, .48, .7, .9):
                    for upper in (right_handed(sample(keys, elapsed, duration)), shield_pose(elapsed)):
                        pose = attack_layer(upper, lower)
                        assert np.isfinite(pose).all()
                        assert np.allclose(np.linalg.det(pose[:, :3, :3]), 1, atol=1e-6)
                        assert abs(foot_vertices(pose)[:, 1].min()-foot_vertices(lower)[:, 1].min()) < 1e-9
                        # Layering only translates each WHOLE chain, never stretches or mirrors it.
                        assert np.allclose(pose[[1, 2, 3, 4, 9, 10], :3, :3],
                                           lower[[1, 2, 3, 4, 9, 10], :3, :3])
                        for thigh, foot in ((1, 9), (3, 10)):
                            hip = np.r_[BONES[thigh][2], 1]
                            assert np.allclose(pose[0] @ hip, pose[thigh] @ hip, atol=1e-7)
                            for parent, child in ((thigh, thigh+1), (thigh+1, foot)):
                                pivot = np.r_[BONES[child][2], 1]
                                assert np.allclose(pose[parent] @ pivot-pose[child] @ pivot,
                                                   lower[parent] @ pivot-lower[child] @ pivot, atol=1e-7)
                        # Every upper bone has the same grounding delta, so hand/elbow/torso
                        # attachment and the authored swing's relative shape are unchanged.
                        offset = pose[0, :3, 3]-upper[0, :3, 3]
                        for bone in (0, 5, 6, 7, 8):
                            assert np.allclose(pose[bone, :3, :3], upper[bone, :3, :3])
                            assert np.allclose(pose[bone, :3, 3]-upper[bone, :3, 3], offset)
                        checked += 1

# Both feet still alternate, including a moving attack facing the opposite way.
left, right = [], []
for phase in np.arange(48)/48:
    pose = attack_layer(right_handed(sample(keys, .38, duration)), pose_at(phase, 0, math.pi)[1])
    left.append((pose[9] @ np.r_[BONES[9][2], 1])[2])
    right.append((pose[10] @ np.r_[BONES[10][2], 1])[2])
assert np.ptp(left) > .1 and np.ptp(right) > .1
assert np.corrcoef(left, right)[0, 1] < -.7


def movement_scale(remaining):
    if remaining <= 0:
        return 1
    elapsed = np.clip(.9-remaining, 0, .9)
    t = np.clip((elapsed-.48)/.2, 0, 1)
    return .45 + .55*t*t*(3-2*t)


assert movement_scale(0) == 1
assert all(movement_scale(.9-t) == .45 for t in (0, .1, .28, .38, .48))
assert abs(movement_scale(.9-.58)-.725) < 1e-9
assert abs(movement_scale(.9-.68)-1) < 1e-9
assert np.all(np.diff([movement_scale(.9-t) for t in np.linspace(0, .899, 200)]) >= -1e-9)

# Historical samples stay put. Newly crossed samples follow resolved movement,
# not just the final origin; render and collision read this same world strip.
times = np.linspace(.28, .48, 49)
for before, after in ((0, .9), (.27, .34), (.35, .43), (.45, .5), (.38, .38)):
    old = np.zeros((49, 7, 3))
    old[:, :, 2] = times[:, None]*3
    new = old + np.array([.8, .15, -.2])
    weights = np.clip((times-before)/(after-before), 0, 1) if after > before else np.zeros(49)
    path = old*(1-weights[:, None, None])+new*weights[:, None, None]
    assert np.allclose(path[times <= before], old[times <= before])
    if after > before:
        assert np.allclose(path[times >= after], new[times >= after])
    for point, previous, weight in zip(path, old, weights):
        assert np.allclose(point-previous,
                           np.broadcast_to(np.array([.8, .15, -.2])*weight, (7, 3)))

world = read('PrototypeWorld.cpp')
update = world.split('void PrototypeWorld::Update(float')[1].split('void PrototypeWorld::Zoom')[0]
start = world.split('void PrototypeWorld::StartPlayerAttack')[1].split('void PrototypeWorld::BuildPlayerAttackPath')[0]
assert 'm_playerWalkBlend = m_playerRunBlend = 0' not in update + start
assert 'm_moving = false;' not in start
assert 'm_playerAttackPathReady = false;' in start
block = update.split('if (m_dialogueNpc ||')[1].split('horizontal = vertical = 0;')[0]
assert 'previousAttackTime' not in block and 'm_playerKnockbackThisFrame' in block
assert 'movementDt = previousAttackTime > 0 ? playerAttackDt : dt;' in update
assert 'walkSpeed * m_playerSpeedMultiplier * movementDt * attackSpeed' in update
assert update.index('!PlayerAttackTransformCurrent()') < update.index('MovePlayer(dx, dz)')
assert update.index('m_playerPreviousAttackPath = m_playerAttackPath;') < update.index('MovePlayer(dx, dz)')
assert update.index('UpdatePlayerAim(false);') < update.index('BuildPlayerAttackPath();') < update.index('UpdatePlayerAttackSweep(previousAttackTime);')
assert 'if (previousAttackTime > 0 && m_playerAttackPathReady)' in update
path_source = world.split('void PrototypeWorld::BuildPlayerAttackPath')[1].split('void PrototypeWorld::CancelPlayerAttack')[0]
assert 'movement != m_localAttackMovement' in path_source
assert 'm_localAttackMovement = movement;' in path_source
assert 'm_playerAttackPathReady && !localChanged && PlayerAttackTransformCurrent()' in path_source
assert 'm_playerAttackId' not in path_source
assert 'PlayerAttack::Interpolate(m_playerPreviousAttackPath[i], m_playerAttackPath[i], weight)' in world
model = read('PrototypePlayerModel.cpp')
combat = model.split('PlayerAnimation::Pose PrototypeRenderer::PlayerCombatPose')[1].split('std::array<float, 3> PrototypeRenderer::PlayerEquipmentPoint')[0]
assert combat.index('PlayerShieldPose::Apply') < combat.index('PlayerLocomotion::AttackLayer')
assert 'PlayerPose(phase, walkBlend, runBlend, -1.f, movementAngle)' in combat
assert 'inputs == m_playerCombatPoseInputs' in combat and 'std::array<float, 8>' in combat
assert read('PrototypeEquipment.cpp').count('PlayerCombatPose(') == 2
assert 'PlayerHitReaction::Pose(PlayerCombatPose(' in model
assert 'monster.lastPlayerAttack == m_playerAttackId' in read('PrototypeCrystalCave.cpp')
assert 'm_caveLayout.ClearSight(' in path_source
assert 'm_playerAttackPath' in read('PrototypeScene.cpp')
print(f'PASS: {checked} layered moving/idle attack poses; both feet alternate; fixed lengths,')
print('hip/leg continuity, preserved upper attachments, ground/air height, speed recovery,')
print('hit-stop locomotion, shared body/gear/blade pose, historical swept samples, cache, walls, one-hit ID.')
print('Reference/static checks only; no C++ build, game run or visual confirmation.')
