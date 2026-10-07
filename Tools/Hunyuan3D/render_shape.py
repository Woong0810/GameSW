"""Render neutral clay views of a standard Y-up GLB in Blender."""
import argparse
from pathlib import Path
import sys
import bpy
from mathutils import Vector

parser = argparse.ArgumentParser()
parser.add_argument('--model', type=Path, required=True)
args = parser.parse_args(sys.argv[sys.argv.index('--') + 1:])
args.model = args.model.resolve()
bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene
bpy.ops.import_scene.gltf(filepath=str(args.model))
objects = [o for o in scene.objects if o.type == 'MESH']
mat = bpy.data.materials.new('Neutral_clay')
mat.diffuse_color = (.55, .55, .55, 1)
for obj in objects:
    obj.data.materials.clear()
    obj.data.materials.append(mat)
    for polygon in obj.data.polygons:
        polygon.use_smooth = True
bpy.context.view_layer.update()
points = [obj.matrix_world @ Vector(p) for obj in objects for p in obj.bound_box]
low = Vector(tuple(min(p[i] for p in points) for i in range(3)))
high = Vector(tuple(max(p[i] for p in points) for i in range(3)))
center = (low + high) * .5
size = max(high - low)
bpy.ops.object.camera_add()
camera = bpy.context.object
camera.data.type = 'ORTHO'
camera.data.ortho_scale = size * 1.2
scene.camera = camera
scene.render.engine = 'BLENDER_WORKBENCH'
scene.display.shading.light = 'STUDIO'
scene.display.shading.color_type = 'MATERIAL'
scene.display.shading.show_shadows = True
scene.display.shading.show_cavity = True
scene.display.shading.cavity_type = 'BOTH'
scene.display.shading.background_type = 'WORLD'
scene.world = bpy.data.worlds.new('Review_world')
scene.world.color = (.16, .16, .16)
scene.render.resolution_x = scene.render.resolution_y = 768
scene.render.resolution_percentage = 100
scene.render.image_settings.file_format = 'PNG'
for name, direction in [('front', (0,-3,.05)), ('left', (-3,0,.05)),
                        ('back', (0,3,.05)), ('three_quarter', (-1.7,-3,.6))]:
    camera.location = center + Vector(direction) * size
    camera.rotation_euler = (center-camera.location).to_track_quat('-Z','Y').to_euler()
    scene.render.filepath = str(args.model.parent / f'preview_{name}.png')
    bpy.ops.render.render(write_still=True)
bpy.ops.wm.save_as_mainfile(filepath=str(args.model.parent / 'review.blend'))
