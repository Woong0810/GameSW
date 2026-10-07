"""Blender review for TripoSR's vertex-colored GLB, preserving raw coordinates."""
import argparse
from pathlib import Path
import sys
import bpy
from mathutils import Vector, Matrix
import math

parser=argparse.ArgumentParser()
parser.add_argument('--model',type=Path,required=True)
args=parser.parse_args(sys.argv[sys.argv.index('--')+1:])
args.model=args.model.resolve()
scene=bpy.data.scenes.new('TripoSR_Review')
bpy.context.window.scene=scene
bpy.ops.import_scene.gltf(filepath=str(args.model.resolve()))
objects=[o for o in scene.objects if o.type=='MESH']
for obj in objects:
    # TripoSR exports raw Z-up coordinates in a GLB container. Blender's GLB
    # importer applies its normal Y-up conversion; undo that conversion for review.
    obj.matrix_world=Matrix.Rotation(-math.pi/2,4,'X') @ obj.matrix_world
    material=bpy.data.materials.new('TripoSR_VertexColor_Review')
    material.use_nodes=True
    nodes=material.node_tree.nodes;links=material.node_tree.links
    color=nodes.new('ShaderNodeVertexColor')
    if obj.data.color_attributes:color.layer_name=obj.data.color_attributes[0].name
    emission=nodes.new('ShaderNodeEmission')
    links.new(color.outputs['Color'],emission.inputs[0])
    output=next((n for n in nodes if n.type=='OUTPUT_MATERIAL'),None)
    if output is None:output=nodes.new('ShaderNodeOutputMaterial')
    links.new(emission.outputs[0],output.inputs['Surface'])
    obj.data.materials.clear();obj.data.materials.append(material)
bpy.context.view_layer.update()
points=[obj.matrix_world@Vector(p) for obj in objects for p in obj.bound_box]
low=Vector(tuple(min(p[i] for p in points) for i in range(3)))
high=Vector(tuple(max(p[i] for p in points) for i in range(3)))
center=(low+high)*.5;size=max(high-low)
bpy.ops.object.camera_add()
camera=bpy.context.object;camera.data.type='ORTHO';camera.data.ortho_scale=size*1.35
scene.camera=camera
scene.render.engine='CYCLES';scene.cycles.samples=8
scene.render.resolution_x=scene.render.resolution_y=640
scene.render.resolution_percentage=100
scene.render.film_transparent=True
scene.view_settings.view_transform='Standard'
scene.render.image_settings.file_format='PNG'
for name,direction in [('front',(3,0,.15)),('side',(0,-3,.15)),('back',(-3,0,.15)),('three_quarter',(3,-1,1))]:
    camera.location=center+Vector(direction)*size
    camera.rotation_euler=(center-camera.location).to_track_quat('-Z','Y').to_euler()
    scene.render.filepath=str(args.model.parent/f'preview_{name}.png')
    bpy.ops.render.render(write_still=True)
bpy.ops.wm.save_as_mainfile(filepath=str(args.model.parent/'review.blend'))
