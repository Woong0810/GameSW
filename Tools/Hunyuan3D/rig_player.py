"""Create an editable armature, weights and separate Walk/Run actions."""
import sys
from pathlib import Path
import argparse
import json
import math
import bpy
import numpy as np
from mathutils import Matrix, Vector
sys.path.insert(0,str(Path(__file__).resolve().parent))
from player_rig import BONES, weights, locomotion_pose, LOCOMOTION

p=argparse.ArgumentParser()
p.add_argument('--source',type=Path,required=True)
p.add_argument('--output',type=Path,required=True)
a=p.parse_args(sys.argv[sys.argv.index('--')+1:])
out=a.output.resolve(); out.mkdir(parents=True,exist_ok=True)
if (out/'player.blend').exists(): raise RuntimeError('Choose a fresh output directory')
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.gltf(filepath=str(a.source.resolve()))
obj=next(o for o in bpy.context.scene.objects if o.type=='MESH')
bpy.context.view_layer.objects.active=obj; obj.select_set(True)
bpy.ops.object.transform_apply(location=True,rotation=True,scale=True)
v=np.array([v.co[:] for v in obj.data.vertices]); lo,hi=v.min(0),v.max(0)
v-=[(lo[0]+hi[0])/2,(lo[1]+hi[1])/2,lo[2]]; v/=hi[2]-lo[2]
for vert,co in zip(obj.data.vertices,v): vert.co=co
engine=v[:,[0,2,1]].copy(); engine[:,2]*=-1
ids,values=weights(engine)
assert np.isfinite(values).all() and np.allclose(values.sum(1),1)
C=Matrix(((1,0,0,0),(0,0,-1,0),(0,1,0,0),(0,0,0,1)))
armature=bpy.data.armatures.new('PlayerSkeleton')
rig=bpy.data.objects.new('PlayerRig',armature); bpy.context.collection.objects.link(rig)
bpy.context.view_layer.objects.active=rig; obj.select_set(False); rig.select_set(True)
bpy.ops.object.mode_set(mode='EDIT')
for name,parent,pivot in BONES:
    bone=armature.edit_bones.new(name); bone.head=(C@Vector((*pivot,1))).xyz
    bone.tail=bone.head+Vector((0,0,.075)); bone.use_deform=True
    if parent>=0: bone.parent=armature.edit_bones[BONES[parent][0]]
bpy.ops.object.mode_set(mode='OBJECT')
for j,(name,_,_) in enumerate(BONES):
    group=obj.vertex_groups.new(name=name)
    for i in range(len(v)):
        for bone,weight in zip(ids[i],values[i]):
            if bone==j and weight>1e-7: group.add([i],float(weight),'REPLACE')
modifier=obj.modifiers.new('Skin','ARMATURE'); modifier.object=rig
obj.parent=rig
scene=bpy.context.scene; scene.render.fps=60; scene.frame_start=1
rig.animation_data_create()
actions = {}
for clip, settings in LOCOMOTION.items():
    action = bpy.data.actions.new(clip)
    action.use_fake_user = True
    action['cycle_distance'] = settings['distance']
    action['stance_fraction'] = settings['stance']
    rig.animation_data.action = action
    frames = round(settings['duration']*60)
    for frame in range(1, frames+2):
        scene.frame_set(frame)
        matrices = locomotion_pose((frame-1)/frames*math.tau, clip)
        for j,(name,_,_) in enumerate(BONES):
            bone=rig.pose.bones[name]; bone.rotation_mode='QUATERNION'
            bone.matrix=C@Matrix(matrices[j].tolist())@C.inverted()@bone.bone.matrix_local
            bpy.context.view_layer.update()
            bone.keyframe_insert('location',frame=frame)
            bone.keyframe_insert('rotation_quaternion',frame=frame)
            bone.keyframe_insert('scale',frame=frame)
    actions[clip] = action
rig.animation_data.action = actions['Walk']
scene.frame_end = round(LOCOMOTION['Walk']['duration']*60)+1
scene.frame_set(1)
obj.select_set(True); rig.select_set(True)
bpy.ops.export_scene.gltf(filepath=str(out/'player.glb'),export_format='GLB',use_selection=True,
                         export_animations=True,export_skins=True,export_animation_mode='ACTIONS')
bpy.ops.wm.save_as_mainfile(filepath=str(out/'player.blend'))
# Actual deformed-mesh review frames, same camera and light for the cycle.
bpy.ops.object.camera_add(location=(1.6,-3,1.4))
camera=bpy.context.object; camera.rotation_euler=(Vector((0,0,.5))-camera.location).to_track_quat('-Z','Y').to_euler()
camera.data.type='ORTHO'; camera.data.ortho_scale=1.3; scene.camera=camera
scene.world=bpy.data.worlds.new('World'); scene.world.use_nodes=True
scene.world.node_tree.nodes['Background'].inputs[0].default_value=(.18,.18,.18,1)
for loc,power in [((-2,-3,4),160),((3,-1,3),100)]:
    bpy.ops.object.light_add(type='AREA',location=loc); light=bpy.context.object
    light.data.energy=power; light.data.size=3
    light.rotation_euler=(Vector((0,0,.5))-light.location).to_track_quat('-Z','Y').to_euler()
scene.render.engine='CYCLES'; scene.cycles.samples=16
scene.render.threads_mode='FIXED'; scene.render.threads=4
scene.render.resolution_x=scene.render.resolution_y=640; scene.render.resolution_percentage=100
scene.render.film_transparent=True; scene.view_settings.view_transform='Standard'
for clip, action in actions.items():
    rig.animation_data.action = action
    end = round(LOCOMOTION[clip]['duration']*60)
    for quarter in range(4):
        frame = 1+end*quarter/4
        scene.frame_set(math.floor(frame), subframe=frame%1)
        scene.render.filepath=str(out/f'{clip.lower()}_{quarter}.png')
        bpy.ops.render.render(write_still=True)
(out/'rig.json').write_text(json.dumps({'bones':BONES,'vertices':len(v),'max_influences':4,
    'animations': LOCOMOTION,
    'exporter':'export_player_animation.py --clip Walk or --clip Run'},indent=2))
