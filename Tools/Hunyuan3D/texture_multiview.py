"""Bake reference-view projections into a conventional UV atlas for review."""
import argparse
import json
import math
from pathlib import Path
import sys
import bpy
import numpy as np
from mathutils import Vector
from mathutils.kdtree import KDTree

parser = argparse.ArgumentParser()
parser.add_argument('--model', type=Path, required=True)
parser.add_argument('--images', type=Path, required=True)
parser.add_argument('--output', type=Path, required=True)
args = parser.parse_args(sys.argv[sys.argv.index('--') + 1:])
folder = args.output.resolve()
folder.mkdir(parents=True, exist_ok=True)
if (folder / 'character.glb').exists():
    raise SystemExit('Choose a new output version.')
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.gltf(filepath=str(args.model.resolve()))
obj = next(o for o in bpy.context.scene.objects if o.type == 'MESH')
bpy.ops.object.select_all(action='DESELECT')
bpy.context.view_layer.objects.active = obj
obj.select_set(True)
bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
mesh = obj.data
mesh.update()
positions = np.array([v.co[:] for v in mesh.vertices])
low, high = positions.min(axis=0), positions.max(axis=0)
unit = (positions-low)/(high-low)
uv_values = {'front': unit[:, [0,2]], 'back': np.column_stack((1-unit[:,0],unit[:,2])),
             'left': unit[:,[1,2]]}
images = {}
for view in ('front','back','left'):
    image = bpy.data.images.load(str((args.images / f'input_{view}.png').resolve()))
    w,h = image.size
    pixels = np.array(image.pixels[:], dtype=np.float32).reshape(h,w,4)
    mask = pixels[:,:,3] > .98
    yy,xx = np.where(mask)
    bounds = (xx.min()/w, yy.min()/h, (xx.max()+1)/w, (yy.max()+1)/h)
    # Nearest opaque interior colors avoid scanline streaks and matte fringes.
    for _ in range(2):
        mask &= np.roll(mask,1,0) & np.roll(mask,-1,0) & np.roll(mask,1,1) & np.roll(mask,-1,1)
    interior = mask & np.roll(mask,1,0) & np.roll(mask,-1,0) & np.roll(mask,1,1) & np.roll(mask,-1,1)
    boundary = np.argwhere(mask & ~interior)
    tree = KDTree(len(boundary))
    for i,(y,x) in enumerate(boundary): tree.insert((float(x),float(y),0),i)
    tree.balance()
    for y,x in np.argwhere(~mask):
        _,i,_ = tree.find((float(x),float(y),0))
        by,bx = boundary[i]
        pixels[y,x,:3] = pixels[by,bx,:3]
    pixels[:,:,3] = 1
    image = bpy.data.images.new(f'Extended_{view}',width=w,height=h,alpha=False)
    image.pixels.foreach_set(pixels.ravel())
    image.update()
    image.pack()
    images[view] = image
    layer = mesh.uv_layers.new(name=f'Projection_{view}')
    coords = uv_values[view].copy()
    coords[:,0] = bounds[0] + coords[:,0]*(bounds[2]-bounds[0])
    coords[:,1] = bounds[1] + coords[:,1]*(bounds[3]-bounds[1])
    if view == 'left':
        # Match jaw and neck heights to the front reference while leaving hair
        # and eye levels fixed. Avoid per-scanline warps on detailed face art.
        adjustment = np.interp(unit[:,2],[0,.64,.70,.73,.81,1],[0,0,.02,.015,0,0])
        coords[:,1] += adjustment*(bounds[3]-bounds[1])
        coords[:,0] += np.interp(unit[:,2],[0,.69,.73,.86,.90,1],[0,0,.16,.16,0,0])*(bounds[2]-bounds[0])
    for loop in mesh.loops:
        layer.data[loop.index].uv = coords[loop.vertex_index]

back_weight = mesh.color_attributes.new(name='BackWeight',type='FLOAT_COLOR',domain='POINT')
side_weight = mesh.color_attributes.new(name='LeftWeight',type='FLOAT_COLOR',domain='POINT')
repair_color = mesh.color_attributes.new(name='RepairColor',type='FLOAT_COLOR',domain='POINT')
repair_weight = mesh.color_attributes.new(name='RepairWeight',type='FLOAT_COLOR',domain='POINT')
def linear_color(rgb):
    return tuple(v/12.92 if v<=.04045 else ((v+.055)/1.055)**2.4 for v in rgb)
for vertex in mesh.vertices:
    x,y,z = vertex.co
    height = unit[vertex.index,2]
    n = vertex.normal
    back = max(0.,min(1.,(n.y+.3)/.6))
    side = 0.
    if height > .70:
        # Eye and jaw must not switch references at each small surface fold.
        angle = math.degrees(math.atan2(x,-y))
        threshold = 25 if height < .76 else 52
        side = 1. if x>0 and threshold<angle<145 else 0.
        back = max(0.,min(1.,(y-.015)/.07))
    elif .525 < height < .70 and x > .30:
        # Keep the torso harness in the front view; profile art owns outer arm.
        side = max(0.,min(1.,(n.x-.25)/.18))
    back_weight.data[vertex.index].color = (back,back,back,1)
    side_weight.data[vertex.index].color = (side,side,side,1)
    weight=0.
    rgb=(.94,.64,.43)
    if .69<height<.755 and abs(x)<.20:
        weight=min(1.,(height-.69)/.012,(.755-height)/.012)
        weight*=max(0.,min(1.,(y+.15)/.065))
    elif .335<height<.41 and abs(x)>.38:
        weight=max(0.,min(1.,(abs(n.x)-.25)/.35))
        weight*=min(1.,(height-.335)/.015,(.41-height)/.015)
    elif height<.26:
        rgb=(.32,.19,.14)
        weight=max(0.,min(1.,(abs(n.x)-.25)/.35))
        weight*=min(1.,(.26-height)/.035)
    repair_color.data[vertex.index].color=(*linear_color(rgb),1)
    repair_weight.data[vertex.index].color=(weight,weight,weight,1)

material = bpy.data.materials.new('ReferenceProjection')
material.use_nodes = True
mesh.materials.clear()
mesh.materials.append(material)
nodes,links = material.node_tree.nodes,material.node_tree.links
nodes.clear()
sources = {}
for view in images:
    uv = nodes.new('ShaderNodeUVMap'); uv.uv_map = f'Projection_{view}'
    tex = nodes.new('ShaderNodeTexImage'); tex.image = images[view]; tex.extension = 'EXTEND'
    links.new(uv.outputs['UV'],tex.inputs['Vector'])
    sources[view] = tex.outputs['Color']
def mix(a,b,attribute):
    weight = nodes.new('ShaderNodeVertexColor'); weight.layer_name = attribute
    node = nodes.new('ShaderNodeMixRGB')
    links.new(weight.outputs['Color'],node.inputs[0])
    links.new(a,node.inputs[1]); links.new(b,node.inputs[2])
    return node.outputs[0]
color = mix(mix(sources['front'],sources['back'],'BackWeight'),sources['left'],'LeftWeight')
repair=nodes.new('ShaderNodeVertexColor'); repair.layer_name='RepairColor'
color=mix(color,repair.outputs['Color'],'RepairWeight')
emission = nodes.new('ShaderNodeEmission')
output = nodes.new('ShaderNodeOutputMaterial')
links.new(color,emission.inputs[0]); links.new(emission.outputs[0],output.inputs['Surface'])
atlas_uv = mesh.uv_layers.new(name='CharacterUV')
mesh.uv_layers.active = atlas_uv
atlas_uv.active_render = True
bpy.ops.object.mode_set(mode='EDIT')
bpy.ops.mesh.select_all(action='SELECT')
bpy.ops.uv.smart_project(angle_limit=math.radians(66), island_margin=.008)
bpy.ops.object.mode_set(mode='OBJECT')
atlas = bpy.data.images.new('PlayerBaseColor',width=2048,height=2048,alpha=False)
destination = nodes.new('ShaderNodeTexImage'); destination.image=atlas; nodes.active=destination
scene = bpy.context.scene
scene.render.engine='CYCLES'; scene.cycles.samples=1
scene.render.bake.margin=12
print('Baking 2048px texture...',flush=True)
bpy.ops.object.bake(type='EMIT')
atlas.filepath_raw=str(folder/'base_color.png'); atlas.file_format='PNG'; atlas.save(); atlas.pack()
nodes.clear()
texture=nodes.new('ShaderNodeTexImage'); texture.image=atlas
principled=nodes.new('ShaderNodeBsdfPrincipled'); principled.inputs['Roughness'].default_value=.9
principled.inputs['Specular IOR Level'].default_value=.15
output=nodes.new('ShaderNodeOutputMaterial')
links.new(texture.outputs['Color'],principled.inputs['Base Color'])
links.new(principled.outputs[0],output.inputs['Surface'])
for layer in list(mesh.uv_layers):
    if layer.name != 'CharacterUV': mesh.uv_layers.remove(layer)
for attr in list(mesh.color_attributes): mesh.color_attributes.remove(attr)
bpy.ops.export_scene.gltf(filepath=str(folder/'character.glb'),export_format='GLB',use_selection=True)

# Unlit inspection shows the baked reference colors without compounded lighting.
emission=nodes.new('ShaderNodeEmission')
links.new(texture.outputs['Color'],emission.inputs[0]); links.new(emission.outputs[0],output.inputs['Surface'])
center=Vector((low+high)*.5); size=float(max(high-low))
bpy.ops.object.camera_add(); camera=bpy.context.object
camera.data.type='ORTHO'; camera.data.ortho_scale=size*1.2; scene.camera=camera
scene.render.resolution_x=scene.render.resolution_y=768; scene.render.resolution_percentage=100
scene.render.film_transparent=True; scene.cycles.samples=8
scene.view_settings.view_transform='Standard'
for name,direction in [('front',(0,-3,0)),('left',(3,0,0)),('back',(0,3,0)),('three_quarter',(-1.7,-3,.3))]:
    camera.location=center+Vector(direction)*size
    camera.rotation_euler=(center-camera.location).to_track_quat('-Z','Y').to_euler()
    scene.render.filepath=str(folder/f'preview_{name}.png')
    bpy.ops.render.render(write_still=True)
bpy.ops.wm.save_as_mainfile(filepath=str(folder/'review.blend'))
(folder/'texture_info.json').write_text(json.dumps(dict(triangles=len(mesh.polygons),
    texture_size=2048,method='three-view reference projection and UV bake',
    limitations='Approximate projection, baked reference lighting, no rig or geometry repair'),indent=2),encoding='utf-8')
