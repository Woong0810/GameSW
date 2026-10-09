"""Render actual runtime mesh/clip/socket packages in Blender; never runs the game."""
import math
import argparse
import struct
import sys
from pathlib import Path

import bpy
import numpy as np
from mathutils import Quaternion, Vector

ROOT = Path(__file__).resolve().parents[2]
parser = argparse.ArgumentParser()
parser.add_argument('--attack', action='store_true', help='Review the baked one-shot instead of locomotion')
parser.add_argument('--output', type=Path)
args = parser.parse_args(sys.argv[sys.argv.index('--')+1:] if '--' in sys.argv else [])
OUT = (args.output or ROOT / 'Assets/Equipment/axe/v002/equipped_review').resolve()
OUT.mkdir(parents=True, exist_ok=True)
bpy.ops.wm.read_factory_settings(use_empty=True)


def image_material(name, data, width, height):
    image = bpy.data.images.new(name, width=width, height=height, alpha=True)
    pixels = np.frombuffer(data, dtype=np.uint8).reshape(height, width, 4)[::-1].copy() / 255.
    image.pixels.foreach_set(pixels.astype(np.float32).ravel())
    mat = bpy.data.materials.new(name)
    mat.use_nodes = True
    nodes = mat.node_tree.nodes
    shader = nodes.get('Principled BSDF')
    shader.inputs['Roughness'].default_value = .8
    texture = nodes.new('ShaderNodeTexImage')
    texture.image = image
    texture.interpolation = 'Closest'
    mat.node_tree.links.new(texture.outputs['Color'], shader.inputs['Base Color'])
    return mat


def mesh_object(name, vertices, material):
    mesh = bpy.data.meshes.new(name)
    coords = vertices[:, :3][:, [0, 2, 1]].copy()
    coords[:, 1] *= -1
    mesh.from_pydata(coords, [], np.arange(len(coords)).reshape(-1, 3))
    mesh.update()
    obj = bpy.data.objects.new(name, mesh)
    bpy.context.collection.objects.link(obj)
    mesh.materials.append(material)
    uv = mesh.uv_layers.new()
    for loop in mesh.loops:
        u, v = vertices[loop.vertex_index, 7:9]
        uv.data[loop.index].uv = (float(u), float(1-v))
    return obj


def matrices(keys):
    result = []
    for key in keys:
        x, y, z, w = key[3:]
        matrix = Quaternion((w, x, y, z)).to_matrix().to_4x4()
        matrix.translation = Vector(key[:3])
        result.append(np.array(matrix))
    return np.array(result)


raw = (ROOT / 'SimpleGame/Assets/Characters/player.mesh').read_bytes()
_, count, width, height, bones = struct.unpack_from('<4sIIII', raw)
offset = 20 + 16*bones
body = np.frombuffer(raw, '<f4', offset=offset, count=count*17).reshape(count,17).copy()
body_mat = image_material('Player', raw[offset+count*68:], width, height)
raw = (ROOT / 'SimpleGame/Assets/Equipment/axe.mesh').read_bytes()
header = struct.unpack_from('<4sIIIIi10f', raw)
_, count, width, height, bone, parent, *socket = header
axe = np.frombuffer(raw, '<f4', offset=64, count=count*9).reshape(count,9).copy()
axe_mat = image_material('Axe', raw[64+count*36:], width, height)
rotation = matrices([list((0,0,0)) + socket[6:]])[0,:3,:3]
grip = np.array(socket[3:6])
direction = rotation @ [1,0,0]
assert abs(direction[0]) < 1e-6 and direction[2] > .5, 'Blade must face character forward'
assert np.allclose(rotation @ [0,1,0], [0, math.cos(math.radians(55)), math.sin(math.radians(55))], atol=1e-6), 'Expected 55 degree shaft tilt'
assert abs(np.ptp(axe[:,1])-2.0) < 1e-5, 'Expected 200cm axe'
assert np.linalg.norm(grip - [.277, .353, .025])*2.1 < .001, 'Grip should match fist center'
assert raw[:4] == b'EQP1' and len(raw) == 64+count*36+width*height*4

def posed(clip, phase):
    if clip == 'Idle':
        return np.tile(np.eye(4), (bones,1,1))
    raw = (ROOT / f'SimpleGame/Assets/Characters/player.{clip.lower()}').read_bytes()
    _, b, frames, _, _ = struct.unpack_from('<4sIIff',raw)
    assert b == bones
    keys = np.frombuffer(raw,'<f4',offset=20+16*b).reshape(frames,b,7)
    frame = phase*(frames-1)
    index = min(int(frame),frames-2)
    t = frame-index
    a, b = keys[index], keys[index+1]
    out = a*(1-t)+b*t
    signs = np.where((a[:,3:]*b[:,3:]).sum(1)<0,-1,1)
    out[:,3:] = a[:,3:]*(1-t)+b[:,3:]*signs[:,None]*t
    out[:,3:] /= np.linalg.norm(out[:,3:],axis=1)[:,None]
    return matrices(out)

scene = bpy.context.scene
scene.render.engine = 'CYCLES'
scene.cycles.samples = 16
scene.cycles.use_denoising = True
scene.render.resolution_x = 640
scene.render.resolution_y = 800
scene.render.resolution_percentage = 100
scene.world = bpy.data.worlds.new('Studio')
scene.world.use_nodes = True
nodes = scene.world.node_tree.nodes
bg = nodes.new('ShaderNodeBackground')
bg.inputs[0].default_value = (.18,.18,.18,1)
output = nodes.new('ShaderNodeOutputWorld')
scene.world.node_tree.links.new(bg.outputs[0],output.inputs['Surface'])
for location, energy in [((2,-4,5),450),((-3,-2,3),300),((1,3,4),350)]:
    bpy.ops.object.light_add(type='AREA', location=location)
    light = bpy.context.object
    light.data.energy = energy
    light.data.size = 3
    light.rotation_euler = (Vector((0,0,1))-light.location).to_track_quat('-Z','Y').to_euler()
bpy.ops.object.camera_add(location=(3,-5,2.7))
camera = bpy.context.object
camera.data.type = 'ORTHO'
camera.data.ortho_scale = 4.8
scene.camera = camera
camera.rotation_euler = (Vector((.12,0,1.6))-camera.location).to_track_quat('-Z','Y').to_euler()
objects = []
poses = [('Idle',0),('Walk',.25),('Run',.25),('Run',.75)]
if args.attack:
    poses = [('Attack', time/.9) for time in (0, .28, .38, .48, .9)]
for clip, phase in poses:
    for obj in objects:
        bpy.data.objects.remove(obj, do_unlink=True)
    pose = posed(clip,phase)
    p = np.column_stack((body[:,:3],np.ones(len(body))))
    deformed = sum(np.einsum('nij,nj->ni',pose[body[:,9+k].astype(int)],p)*body[:,13+k,None]
                   for k in range(4))[:,:3]*2.1
    body_view = body.copy()
    body_view[:,:3] = deformed
    equipped = axe.copy()
    equipped[:,:3] = (axe[:,:3] @ rotation.T) @ pose[bone,:3,:3].T + (pose[bone] @ np.append(grip,1))[:3]*2.1
    # Rotations preserve the weapon's length throughout locomotion.
    assert np.allclose(np.linalg.det(pose[bone,:3,:3] @ rotation),1,atol=1e-5)
    objects = [mesh_object('Player',body_view,body_mat), mesh_object('Axe',equipped,axe_mat)]
    scene.render.filepath = str(OUT / f'{clip.lower()}_{int(phase*100):02}.png')
    bpy.ops.render.render(write_still=True)
print(f'EQUIPMENT_REVIEW_OK: 2.0m axe, forward blade, rigid attachment, {len(poses)} actual package poses')
