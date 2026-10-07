"""Bake approved front-head projection and reconstructed colors to a UV atlas.

Run with Blender --background --python SCRIPT -- --assembly DIR --image PNG.
Projection uses TripoSR's canonical input camera and blends into vertex colors
at the sides and neck. Rear details remain the single-view model's inference.
"""
import argparse
import json
import math
from pathlib import Path
import sys

import bpy
from mathutils import Matrix, Vector


parser = argparse.ArgumentParser()
parser.add_argument('--assembly', type=Path, required=True)
parser.add_argument('--image', type=Path, required=True)
args = parser.parse_args(sys.argv[sys.argv.index('--') + 1:])
folder = args.assembly.resolve()
cfg = json.loads((folder / 'assembly.json').read_text())
if (folder / 'textured.blend').exists():
    raise FileExistsError('Textured result already exists')
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.gltf(filepath=str(folder / 'mesh.glb'))
obj = next(o for o in bpy.context.scene.objects if o.type == 'MESH')
bpy.ops.object.select_all(action='DESELECT')
bpy.context.view_layer.objects.active = obj
obj.select_set(True)
obj.matrix_world = Matrix.Rotation(-math.pi / 2, 4, 'X') @ obj.matrix_world
bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
mesh = obj.data
mesh.update()
original_color = mesh.color_attributes[0].name
projection = mesh.uv_layers.new(name='HeadProjection')
weight = mesh.color_attributes.new(name='HeadProjectionWeight', type='FLOAT_COLOR', domain='POINT')
rotation = Matrix.Rotation(-math.radians(cfg['head_yaw_degrees']), 3, 'Z')
base = Vector(cfg['body_neck_center']) + Vector((0, 0, cfg['neck_gap']))
source_center = Vector(cfg['source_head_center'])
coordinates = []
for vertex in mesh.vertices:
    p = rotation @ ((vertex.co - base) / cfg['head_scale']) + source_center
    denominator = 2 * (1.9 - p.x) * math.tan(math.radians(20))
    coordinates.append((.5 + p.y / denominator, .5 + p.z / denominator))
    normal = rotation @ vertex.normal
    front = max(0., min(1., (normal.x - .25) / .5))
    neck = max(0., min(1., (p.z + .24) / .10))
    factor = front * neck if vertex.co.z >= base.z - 1e-5 else 0.
    if cfg.get('suppress_upper_hair_projection'):
        factor *= max(0., min(1., (.495 - vertex.co.z) / .02))
    weight.data[vertex.index].color = (factor, factor, factor, 1.)
for loop in mesh.loops:
    projection.data[loop.index].uv = coordinates[loop.vertex_index]

material = bpy.data.materials.new('ProjectedHeadAndBody')
material.use_nodes = True
mesh.materials.clear()
mesh.materials.append(material)
nodes, links = material.node_tree.nodes, material.node_tree.links
nodes.clear()
output = nodes.new('ShaderNodeOutputMaterial')
emission = nodes.new('ShaderNodeEmission')
links.new(emission.outputs[0], output.inputs['Surface'])
color = nodes.new('ShaderNodeVertexColor')
color.layer_name = original_color
fac = nodes.new('ShaderNodeVertexColor')
fac.layer_name = weight.name
uv = nodes.new('ShaderNodeUVMap')
uv.uv_map = projection.name
source = nodes.new('ShaderNodeTexImage')
source.image = bpy.data.images.load(str(args.image.resolve()))
source.extension = 'EXTEND'
links.new(uv.outputs['UV'], source.inputs['Vector'])
mix = nodes.new('ShaderNodeMixRGB')
links.new(fac.outputs['Color'], mix.inputs[0])
links.new(color.outputs['Color'], mix.inputs[1])
links.new(source.outputs['Color'], mix.inputs[2])
links.new(mix.outputs[0], emission.inputs[0])

atlas_uv = mesh.uv_layers.new(name='CharacterAtlas')
mesh.uv_layers.active = atlas_uv
atlas_uv.active_render = True
# Equal-size triangle charts avoid subpixel UV islands in the dense reconstruction.
# This review atlas trades packing efficiency for reliable coverage of every face.
grid = math.ceil(math.sqrt(len(mesh.polygons)))
for index, polygon in enumerate(mesh.polygons):
    x, y = index % grid, index // grid
    for loop_index, corner in zip(polygon.loop_indices, ((.15, .15), (.85, .15), (.15, .85))):
        atlas_uv.data[loop_index].uv = ((x + corner[0]) / grid, (y + corner[1]) / grid)
mesh.uv_layers.active = mesh.uv_layers['CharacterAtlas']
mesh.uv_layers['CharacterAtlas'].active_render = True
atlas = bpy.data.images.new('CharacterBaseColor', width=4096, height=4096, alpha=False)
destination = nodes.new('ShaderNodeTexImage')
destination.image = atlas
nodes.active = destination
scene = bpy.context.scene
scene.render.engine = 'CYCLES'
scene.cycles.samples = 1
scene.render.bake.margin = 2
scene.render.bake.margin_type = 'EXTEND'
print('Baking 4096px character atlas...', flush=True)
bpy.ops.object.bake(type='EMIT')
atlas.filepath_raw = str(folder / 'base_color.png')
atlas.file_format = 'PNG'
atlas.save()
atlas.pack()

# A standard material and conventional Y-up GLB for subsequent asset work.
nodes.clear()
output = nodes.new('ShaderNodeOutputMaterial')
principled = nodes.new('ShaderNodeBsdfPrincipled')
principled.inputs['Roughness'].default_value = .85
texture = nodes.new('ShaderNodeTexImage')
texture.image = atlas
links.new(texture.outputs['Color'], principled.inputs['Base Color'])
links.new(principled.outputs[0], output.inputs['Surface'])
mesh.uv_layers.remove(mesh.uv_layers['HeadProjection'])
bpy.ops.export_scene.gltf(filepath=str(folder / 'character.glb'), export_format='GLB', use_selection=True)

# Emission previews show baked colors without additional illumination changes.
emission = nodes.new('ShaderNodeEmission')
links.new(texture.outputs['Color'], emission.inputs[0])
links.new(emission.outputs[0], output.inputs['Surface'])
points = [obj.matrix_world @ Vector(p) for p in obj.bound_box]
low = Vector(tuple(min(p[i] for p in points) for i in range(3)))
high = Vector(tuple(max(p[i] for p in points) for i in range(3)))
center = (low + high) * .5
size = max(high - low)
bpy.ops.object.camera_add()
camera = bpy.context.object
camera.data.type = 'ORTHO'
scene.camera = camera
scene.render.resolution_x = scene.render.resolution_y = 900
scene.render.resolution_percentage = 100
scene.render.film_transparent = True
scene.view_settings.view_transform = 'Standard'
scene.cycles.samples = 8
for name, direction, target, scale in [
    ('front', (3, 0, .15), center, size * 1.2),
    ('side', (0, -3, .15), center, size * 1.2),
    ('back', (-3, 0, .15), center, size * 1.2),
    ('head', (3, .8, .1), Vector((base.x, base.y, (base.z + high.z) * .5)), .24),
]:
    camera.data.ortho_scale = scale
    camera.location = target + Vector(direction) * size
    camera.rotation_euler = (target - camera.location).to_track_quat('-Z', 'Y').to_euler()
    scene.render.filepath = str(folder / f'textured_{name}.png')
    bpy.ops.render.render(write_still=True)
bpy.ops.wm.save_as_mainfile(filepath=str(folder / 'textured.blend'))
