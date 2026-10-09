"""Author a reusable Attack action on the existing rig, without changing its mesh.

Writes a small action/armature-only Blender library. The original Walk/Run source
is never saved over. Angles are radians in the engine's +Y-up, +Z-forward space.
"""
import argparse
import json
import math
from pathlib import Path
import sys

import bpy
import numpy as np
from mathutils import Matrix

sys.path.insert(0, str(Path(__file__).resolve().parent))
from player_rig import BONES


def pivot_rotation(axis, angle, pivot):
    result = Matrix.Rotation(angle, 4, axis)
    p = np.asarray(pivot)
    result.translation = p - np.asarray(result.to_3x3()) @ p
    return result


def pose_at(time, settings):
    keys = settings['keys']
    index = next((i for i in range(len(keys)-1) if time <= keys[i+1]['time']), len(keys)-2)
    a, b = keys[index:index+2]
    t = min(1., max(0., (time-a['time'])/(b['time']-a['time'])))
    t = t*t*(3-2*t)
    values = {name: a[name]*(1-t)+b[name]*t for name in a if name != 'time'}
    root = pivot_rotation('Y', values['torso_yaw'], BONES[0][2])
    matrices = [root.copy() for _ in BONES]
    # Tilt the swing plane across the torso, not just the entire character yaw.
    # Both rotations pivot at the shoulder, so the elbow stays attached.
    diagonal = pivot_rotation('Z', values.get('weapon_arm_z', 0), BONES[5][2])
    matrices[5] = root @ diagonal @ pivot_rotation('X', values['weapon_arm_x'], BONES[5][2])
    matrices[6] = matrices[5] @ pivot_rotation('X', values['weapon_elbow_x'], BONES[6][2])
    matrices[7] = root @ pivot_rotation('X', values['free_arm_x'], BONES[7][2])
    matrices[8] = matrices[7].copy()
    return matrices


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--source', type=Path, required=True)
    parser.add_argument('--output', type=Path, required=True)
    parser.add_argument('--settings', type=Path, default=Path(__file__).with_name('player_attack.json'))
    parser.add_argument('--overwrite', action='store_true', help='Replace only the explicitly named output library')
    args = parser.parse_args(sys.argv[sys.argv.index('--')+1:])
    if args.output.exists() and not args.overwrite:
        raise RuntimeError('Choose a fresh action library path; original actions are preserved')
    settings = json.loads(args.settings.read_text(encoding='utf-8'))
    assert settings['keys'][0]['time'] == 0 and settings['keys'][-1]['time'] == settings['duration']
    assert 0 < settings['impact_time'] < settings['duration']
    assert all(a['time'] < b['time'] for a, b in zip(settings['keys'], settings['keys'][1:]))
    bpy.ops.wm.open_mainfile(filepath=str(args.source.resolve()))
    rig = bpy.data.objects['PlayerRig']
    rig.animation_data_clear()
    rig.animation_data_create()
    action = bpy.data.actions.new(settings['clip'])
    action.use_fake_user = True
    # PAN1 retains a positive distance field; it is unused for a one-shot clip.
    action['cycle_distance'] = 1.
    action['impact_time'] = settings['impact_time']
    action['one_shot'] = True
    rig.animation_data.action = action
    scene = bpy.context.scene
    scene.render.fps = 60
    scene.render.fps_base = 1
    scene.frame_start = 1
    frames = round(settings['duration']*60)
    scene.frame_end = frames+1
    conversion = Matrix(((1,0,0,0),(0,0,-1,0),(0,1,0,0),(0,0,0,1)))
    for frame in range(1, frames+2):
        scene.frame_set(frame)
        matrices = pose_at((frame-1)/60, settings)
        for j, (name, _, _) in enumerate(BONES):
            bone = rig.pose.bones[name]
            bone.rotation_mode = 'QUATERNION'
            matrix = matrices[j]
            bone.matrix = conversion @ matrix @ conversion.inverted() @ bone.bone.matrix_local
            bpy.context.view_layer.update()
            bone.keyframe_insert('location', frame=frame)
            bone.keyframe_insert('rotation_quaternion', frame=frame)
            bone.keyframe_insert('scale', frame=frame)
    # Save only the new action and original rest skeleton: no duplicate texture/mesh.
    for obj in list(bpy.data.objects):
        if obj != rig:
            bpy.data.objects.remove(obj, do_unlink=True)
    for old_action in list(bpy.data.actions):
        if old_action != action:
            bpy.data.actions.remove(old_action)
    for collection in (bpy.data.meshes, bpy.data.materials, bpy.data.images):
        for item in list(collection):
            if item.users == 0:
                collection.remove(item)
    scene.frame_set(1)
    args.output.parent.mkdir(parents=True, exist_ok=True)
    bpy.ops.wm.save_as_mainfile(filepath=str(args.output.resolve()))
    print(f'Authored Attack: {frames+1} frames, {settings["duration"]}s, impact={settings["impact_time"]}s')


if __name__ == '__main__':
    main()
