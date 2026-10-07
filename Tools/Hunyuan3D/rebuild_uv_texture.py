"""Anatomical UV charts, exclusive view ownership, and surface-color continuation.

Run in Blender. No front/side/back image crossfade: each face has one owner.
Unobserved surfaces are filled by harmonic continuation over mesh adjacency.
"""
import argparse
import json
import math
from pathlib import Path
import sys

import bpy
import bmesh
import numpy as np
from mathutils import Vector
from mathutils.bvhtree import BVHTree
from mathutils.kdtree import KDTree

p=argparse.ArgumentParser()
p.add_argument('--model',type=Path,required=True)
p.add_argument('--images',type=Path,required=True)
p.add_argument('--output',type=Path,required=True)
args=p.parse_args(sys.argv[sys.argv.index('--')+1:])
out=args.output.resolve(); out.mkdir(parents=True,exist_ok=True)
if (out/'character.glb').exists(): raise SystemExit('Choose a new version')
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.gltf(filepath=str(args.model.resolve()))
obj=next(o for o in bpy.context.scene.objects if o.type=='MESH')
bpy.ops.object.select_all(action='DESELECT'); obj.select_set(True)
bpy.context.view_layer.objects.active=obj
bpy.ops.object.transform_apply(location=True,rotation=True,scale=True)
mesh=obj.data; mesh.update()
vertices=np.array([v.co[:] for v in mesh.vertices])
faces=np.array([list(f.vertices) for f in mesh.polygons])
low=vertices.min(0); high=vertices.max(0); unit=(vertices-low)/(high-low)
face_centers=vertices[faces].mean(1)
face_normals=np.array([f.normal[:] for f in mesh.polygons])
bvh=BVHTree.FromPolygons([Vector(v) for v in vertices],faces.tolist(),all_triangles=True)

images={}; coordinates={}; sampled={}
for view in ('front','back','left'):
    original=bpy.data.images.load(str((args.images/f'input_{view}.png').resolve()))
    w,h=original.size
    pixels=np.array(original.pixels[:],dtype=np.float32).reshape(h,w,4)
    mask=pixels[:,:,3]>.98
    yy,xx=np.where(mask); box=(xx.min()/w,yy.min()/h,(xx.max()+1)/w,(yy.max()+1)/h)
    for _ in range(2):
        mask &= np.roll(mask,1,0)&np.roll(mask,-1,0)&np.roll(mask,1,1)&np.roll(mask,-1,1)
    inside=mask&np.roll(mask,1,0)&np.roll(mask,-1,0)&np.roll(mask,1,1)&np.roll(mask,-1,1)
    boundary=np.argwhere(mask&~inside); tree=KDTree(len(boundary))
    for i,(y,x) in enumerate(boundary): tree.insert((float(x),float(y),0),i)
    tree.balance()
    for y,x in np.argwhere(~mask):
        _,i,_=tree.find((float(x),float(y),0)); by,bx=boundary[i]
        pixels[y,x,:3]=pixels[by,bx,:3]
    pixels[:,:,3]=1
    image=bpy.data.images.new('Reference_'+view,width=w,height=h,alpha=False)
    image.pixels.foreach_set(pixels.ravel()); image.update(); image.pack()
    images[view]=image
    uv=unit[:,[1,2] if view=='left' else [0,2]].copy()
    if view=='back': uv[:,0]=1-uv[:,0]
    uv[:,0]=box[0]+uv[:,0]*(box[2]-box[0]); uv[:,1]=box[1]+uv[:,1]*(box[3]-box[1])
    coordinates[view]=uv
    px=np.clip(uv[:,0]*w-.5,0,w-1); py=np.clip(uv[:,1]*h-.5,0,h-1)
    ix=px.astype(int); iy=py.astype(int); jx=np.minimum(ix+1,w-1); jy=np.minimum(iy+1,h-1)
    sx=(px-ix)[:,None]; sy=(py-iy)[:,None]
    sampled[view]=(pixels[iy,ix,:3]*(1-sx)+pixels[iy,jx,:3]*sx)*(1-sy)+(pixels[jy,ix,:3]*(1-sx)+pixels[jy,jx,:3]*sx)*sy
    layer=mesh.uv_layers.new(name='Source_'+view)
    for loop in mesh.loops: layer.data[loop.index].uv=uv[loop.vertex_index]

owner=np.full(len(faces),2,dtype=np.int32)
for i,(center,normal) in enumerate(zip(face_centers,face_normals)):
    if abs(normal[1])<.55: continue
    index=0 if normal[1]<0 else 1
    direction=Vector((0,-1 if index==0 else 1,0))
    hit,_,_,_=bvh.ray_cast(Vector(center)+direction*3,-direction,4)
    if hit is not None and (hit-Vector(center)).length<.015:
        owner[i]=index

# Give the entire tattooed upper arm one reference, instead of stamping both
# front and rear tattoo drawings onto opposite sides of the same shoulder.
for i,(x,y,z) in enumerate(face_centers):
    height=(z-low[2])/(high[2]-low[2])
    if .525<height<.70 and x>.30: owner[i]=3
    # Hands, bracers, boots and the plain right upper arm do not need projected
    # illustration shading. Continuous material bands remove stretched folds.
    if height<.245 or (.32<height<.525 and abs(x)>.35) or (.525<=height<.68 and x<-.30):
        owner[i]=4

# The boundary colors of every projected face are Dirichlet constraints.
# Unknown surface points interpolate only along the actual surface, not between
# unmatched pixels from independently drawn camera views.
colors=np.zeros((len(vertices),3)); counts=np.zeros(len(vertices))
for index,view in ((0,'front'),(1,'back'),(3,'left')):
    ids=np.unique(faces[owner==index].ravel())
    colors[ids]+=sampled[view][ids]; counts[ids]+=1
fixed=counts>0; colors[fixed]/=counts[fixed,None]
edges=np.array([e.vertices[:] for e in mesh.edges])
src=np.concatenate((edges[:,0],edges[:,1])); dst=np.concatenate((edges[:,1],edges[:,0]))
edge_weights=1/np.maximum(np.linalg.norm(vertices[src]-vertices[dst],axis=1),.003)
degree=np.bincount(src,weights=edge_weights,minlength=len(vertices))
colors[~fixed]=colors[fixed].mean(0)
residual=0.
for iteration in range(600):
    sums=np.column_stack([np.bincount(src,weights=edge_weights*colors[dst,c],minlength=len(vertices)) for c in range(3)])
    next_colors=sums/np.maximum(degree[:,None],1e-8)
    residual=float(np.max(abs(next_colors[~fixed]-colors[~fixed])))
    colors[~fixed]=next_colors[~fixed]
    if residual<1e-6: break
# Unknown hand/boot sidewalls use clean material regions, not a blurred mixture
# of nearby skin, fur, cloth and leather. Keep detailed visible reference faces.
for i,(x,y,z) in enumerate(vertices):
    if fixed[i]: continue
    height=unit[i,2]
    if .33<height<.405 and abs(x)>.38: colors[i]=(.93,.65,.45)
    elif .42<height<.47 and abs(x)>.38: colors[i]=(.29,.18,.14)
    elif height<.24:
        colors[i]=(.32,.19,.14)
        if height<.035: colors[i]=(.20,.14,.11)
        elif .18<height<.215: colors[i]=(.40,.25,.18)
attribute=mesh.color_attributes.new(name='ContinuedColor',type='FLOAT_COLOR',domain='POINT')
# Image pixels are sRGB-encoded, while FLOAT_COLOR attributes are scene-linear.
linear_colors=np.where(colors<=.04045,colors/12.92,((colors+.055)/1.055)**2.4)
for i,rgb in enumerate(linear_colors): attribute.data[i].color=(*rgb,1)

# Explicit chart allocation gives the two head panels almost half the atlas.
region=[]
for x,y,z in face_centers:
    height=(z-low[2])/(high[2]-low[2])
    if height>.70: r=0 if y<.01 else 1
    elif height<.33: r=5 if x>0 else 6
    elif .33<height<.70 and abs(x)>np.interp(height,[.33,.70],[.38,.24]): r=3 if x>0 else 4
    else: r=2
    region.append(r)
region=np.array(region)
atlas_uv=mesh.uv_layers.new(name='CharacterUV'); mesh.uv_layers.active=atlas_uv; atlas_uv.active_render=True
bpy.context.scene.tool_settings.use_uv_select_sync=True
bpy.context.tool_settings.mesh_select_mode=(False,False,True)
bpy.ops.object.mode_set(mode='EDIT')
bm=bmesh.from_edit_mesh(mesh); bm.faces.ensure_lookup_table()
for edge in bm.edges:
    linked=list(edge.link_faces)
    edge.seam=bool(len(linked)!=2 or region[linked[0].index]!=region[linked[1].index])
    if len(linked)==2:
        # A rear longitudinal seam opens limb cylinders and avoids UV folding.
        edge.seam |= (linked[0].normal.y>0)!=(linked[1].normal.y>0)
bmesh.update_edit_mesh(mesh)
bpy.ops.mesh.select_all(action='SELECT')
bpy.ops.uv.unwrap(method='ANGLE_BASED',margin=.012)
rects=[(.02,.55,.48,.98),(.52,.55,.98,.98),(.02,.26,.37,.53),
       (.39,.28,.67,.53),(.70,.28,.98,.53),(.39,.02,.67,.25),(.70,.02,.98,.25)]
for r,rect in enumerate(rects):
    bpy.ops.mesh.select_all(action='DESELECT')
    bm=bmesh.from_edit_mesh(mesh)
    for f in bm.faces: f.select_set(bool(region[f.index]==r))
    bmesh.update_edit_mesh(mesh)
    # Neural meshes have small folds that can overlap under a single unwrap.
    # Split each anatomical panel into angle-based projection islands first.
    bpy.ops.uv.smart_project(angle_limit=math.radians(66),island_margin=.02)
    bpy.ops.uv.pack_islands(rotate=True,margin=.025)
    bm=bmesh.from_edit_mesh(mesh); layer=bm.loops.layers.uv.active
    loops=[l for f in bm.faces if region[f.index]==r for l in f.loops]
    values=np.array([l[layer].uv[:] for l in loops]); a=values.min(0); b=values.max(0)
    size=np.array((rect[2]-rect[0],rect[3]-rect[1])); scale=min(size/(b-a))
    offset=np.array(rect[:2])+(size-(b-a)*scale)/2
    for l,value in zip(loops,values): l[layer].uv=offset+(value-a)*scale
    bmesh.update_edit_mesh(mesh)
bpy.ops.object.mode_set(mode='OBJECT')

# Isolate small folded triangles left by automatic projection. Reserve a panel
# exclusively for them, rather than allowing two faces to share painted pixels.
uv_layer=mesh.uv_layers.active
check_size=4096
coverage=np.full((check_size,check_size),-1,dtype=np.int32); overlaps=set()
for f in mesh.polygons:
    tri=np.array([uv_layer.data[i].uv[:] for i in f.loop_indices])*check_size
    a,b,c=tri; lo=np.maximum(np.floor(tri.min(0)).astype(int),0); hi=np.minimum(np.ceil(tri.max(0)).astype(int),check_size-1)
    det=(b[0]-a[0])*(c[1]-a[1])-(b[1]-a[1])*(c[0]-a[0])
    if abs(det)<1e-9: continue
    yy,xx=np.mgrid[lo[1]:hi[1]+1,lo[0]:hi[0]+1]; x=xx+.5-a[0]; y=yy+.5-a[1]
    u=(x*(c[1]-a[1])-y*(c[0]-a[0]))/det
    v=((b[0]-a[0])*y-(b[1]-a[1])*x)/det
    mask=(u>1e-5)&(v>1e-5)&(u+v<1-1e-5)
    panel=coverage[lo[1]:hi[1]+1,lo[0]:hi[0]+1]
    previous=panel[mask]; hit=previous[previous>=0]
    if len(hit): overlaps.add(f.index); overlaps.update(hit.tolist())
    panel[mask]=f.index
columns=max(1,math.ceil(math.sqrt(len(overlaps)*.35/.22)))
rows=max(1,math.ceil(len(overlaps)/columns))
cell=np.array((.35/columns,.22/rows))
for slot,index in enumerate(sorted(overlaps)):
    f=mesh.polygons[index]; tri=np.array([uv_layer.data[i].uv[:] for i in f.loop_indices])
    a=tri.min(0); extent=np.maximum(tri.max(0)-a,1e-9)
    padding=np.minimum(cell*.15,4/2048)
    scale=min((cell-2*padding)/extent)
    offset=np.array((.02,.02))+cell*np.array((slot%columns,slot//columns))+padding
    for loop,value in zip(f.loop_indices,tri): uv_layer.data[loop].uv=offset+(value-a)*scale
print(f'Isolated {len(overlaps)} folded UV triangles',flush=True)

# Match simplified skin to the unobstructed chest, not nearby fur cuffs or
# shadowed armpits. Spatial nearest-color matching can mistake beige fur for skin.
skin_points=[]; skin_values=[]
for view,index in [('front',0),('back',1)]:
    candidates=np.unique(faces[owner==index].ravel())
    for i in candidates:
        r,g,b=sampled[view][i]
        x,y,z=vertices[i]; h=unit[i,2]
        if view=='front' and -.24<x<-.035 and .60<h<.68 and y<0 and .82<r<1 and .53<g<.84 and .32<b<.69 and .14<r-g<.30 and .09<g-b<.23:
            skin_points.append(vertices[i]); skin_values.append(sampled[view][i])
if not skin_points: raise RuntimeError('No reference skin samples found')
skin_rgb=np.median(skin_values,axis=0)
print('Reference chest skin sRGB:',skin_rgb.tolist(),flush=True)
skin_attribute=mesh.color_attributes.new(name='MatchedSkin',type='FLOAT_COLOR',domain='POINT')
for i,point in enumerate(vertices):
    rgb=skin_rgb
    linear=np.where(rgb<=.04045,rgb/12.92,((rgb+.055)/1.055)**2.4)
    skin_attribute.data[i].color=(*linear,1)

atlas=bpy.data.images.new('PlayerBaseColor',width=2048,height=2048,alpha=False)
mesh.materials.clear()
for index,view in enumerate(('front','back','continued','left','simple_materials')):
    mat=bpy.data.materials.new('Owner_'+view); mat.use_nodes=True
    mesh.materials.append(mat); nodes=mat.node_tree.nodes; links=mat.node_tree.links; nodes.clear()
    output=nodes.new('ShaderNodeOutputMaterial'); emission=nodes.new('ShaderNodeEmission')
    if index in (0,1,3):
        uv=nodes.new('ShaderNodeUVMap'); uv.uv_map='Source_'+view
        tex=nodes.new('ShaderNodeTexImage'); tex.image=images[view]; tex.extension='EXTEND'
        links.new(uv.outputs['UV'],tex.inputs['Vector']); color=tex.outputs['Color']
    elif index==2:
        color_node=nodes.new('ShaderNodeVertexColor'); color_node.layer_name='ContinuedColor'; color=color_node.outputs['Color']
    else:
        geometry=nodes.new('ShaderNodeNewGeometry'); split=nodes.new('ShaderNodeSeparateXYZ')
        links.new(geometry.outputs['Position'],split.inputs[0])
        subtract=nodes.new('ShaderNodeMath'); subtract.operation='SUBTRACT'; subtract.inputs[1].default_value=float(low[2])
        links.new(split.outputs['Z'],subtract.inputs[0])
        divide=nodes.new('ShaderNodeMath'); divide.operation='DIVIDE'; divide.inputs[1].default_value=float(high[2]-low[2])
        links.new(subtract.outputs[0],divide.inputs[0])
        ramp=nodes.new('ShaderNodeValToRGB'); ramp.color_ramp.interpolation='CONSTANT'
        stops=[(0,(.20,.14,.11)),(.027,(.34,.22,.17)),(.145,(.27,.17,.13)),
               (.173,(.43,.28,.21)),(.206,(.30,.19,.15)),(.26,(.94,.65,.45)),
               (.407,(.25,.16,.13)),(.433,(.33,.21,.16)),(.452,(.25,.16,.13)),
               (.471,(.55,.17,.15)),(.495,(.83,.77,.64)),(.525,(.94,.65,.45)),
               (.600,(.56,.19,.16)),(.614,(.94,.65,.45)),(.630,(.56,.19,.16)),(.644,(.94,.65,.45))]
        ramp.color_ramp.elements.remove(ramp.color_ramp.elements[1])
        for j,(position,rgb) in enumerate(stops):
            element=ramp.color_ramp.elements[0] if j==0 else ramp.color_ramp.elements.new(position)
            element.position=position
            linear=[v/12.92 if v<=.04045 else ((v+.055)/1.055)**2.4 for v in rgb]
            element.color=(*linear,0 if rgb==(.94,.65,.45) else 1)
        links.new(divide.outputs[0],ramp.inputs[0])
        # Broad form shading, rather than tiny painted wrinkles. This preserves
        # readable volume alongside the already-shaded reference artwork.
        dot=nodes.new('ShaderNodeVectorMath'); dot.operation='DOT_PRODUCT'
        dot.inputs[1].default_value=(-.35,-.45,.82)
        links.new(geometry.outputs['Normal'],dot.inputs[0])
        shade=nodes.new('ShaderNodeMath'); shade.operation='MULTIPLY_ADD'
        shade.inputs[1].default_value=.24; shade.inputs[2].default_value=.76
        links.new(dot.outputs['Value'],shade.inputs[0])
        multiply=nodes.new('ShaderNodeMixRGB'); multiply.blend_type='MULTIPLY'; multiply.inputs[0].default_value=1
        links.new(ramp.outputs['Color'],multiply.inputs[1]); links.new(shade.outputs[0],multiply.inputs[2])
        ao=nodes.new('ShaderNodeAmbientOcclusion'); ao.inputs['Distance'].default_value=.10
        ao.samples=8; ao.only_local=True
        links.new(multiply.outputs[0],ao.inputs['Color'])
        matched=nodes.new('ShaderNodeVertexColor'); matched.layer_name='MatchedSkin'
        choose=nodes.new('ShaderNodeMixRGB')
        links.new(ramp.outputs['Alpha'],choose.inputs[0])
        links.new(matched.outputs['Color'],choose.inputs[1])
        links.new(ao.outputs['Color'],choose.inputs[2]); color=choose.outputs[0]
    links.new(color,emission.inputs[0]); links.new(emission.outputs[0],output.inputs['Surface'])
    dest=nodes.new('ShaderNodeTexImage'); dest.image=atlas; nodes.active=dest
for f,label in zip(mesh.polygons,owner): f.material_index=int(label)
scene=bpy.context.scene; scene.render.engine='CYCLES'; scene.cycles.samples=32; scene.render.bake.margin=2
scene.render.threads_mode='FIXED'; scene.render.threads=4
mesh.update()
bpy.context.view_layer.update()
bpy.ops.wm.save_as_mainfile(filepath=str(out/'bake_source.blend'))
print('Baking exclusively owned surfaces...',flush=True)
bpy.ops.object.bake(type='EMIT')
atlas.filepath_raw=str(out/'base_color.png'); atlas.file_format='PNG'; atlas.save(); atlas.pack()
mat=bpy.data.materials.new('PlayerMaterial'); mat.use_nodes=True
nodes=mat.node_tree.nodes; links=mat.node_tree.links
bsdf=nodes.get('Principled BSDF'); bsdf.inputs['Roughness'].default_value=.9
texture=nodes.new('ShaderNodeTexImage'); texture.image=atlas
links.new(texture.outputs['Color'],bsdf.inputs['Base Color'])
mesh.materials.clear(); mesh.materials.append(mat)
for f in mesh.polygons: f.material_index=0; f.use_smooth=True
for layer in list(mesh.uv_layers):
    if layer.name!='CharacterUV': mesh.uv_layers.remove(layer)
for attr in list(mesh.color_attributes): mesh.color_attributes.remove(attr)
bpy.ops.export_scene.gltf(filepath=str(out/'character.glb'),export_format='GLB',use_selection=True)
np.savez(out/'uv_audit.npz',uv=np.array([d.uv[:] for d in mesh.uv_layers.active.data]),
         loops=np.array([list(f.loop_indices) for f in mesh.polygons]),regions=region)
bpy.ops.uv.export_layout(filepath=str(out/'uv_layout.svg'),mode='SVG',size=(2048,2048),opacity=.5,export_all=True)
report=dict(triangles=sum(len(f.vertices)-2 for f in mesh.polygons),texture_size=2048,
            owners={name:int(np.sum(owner==i)) for i,name in enumerate(('front','back','continued','left_arm','simple_materials'))},
            continuation_iterations=iteration+1,residual=residual,chart_rectangles=rects,
            isolated_folded_triangles=len(overlaps),
            method='exclusive per-face references with harmonic surface continuation; anatomical UV panels')
(out/'report.json').write_text(json.dumps(report,indent=2),encoding='utf-8')
# Direct color and studio-lit inspection, both retaining the same atlas.
output=nodes.get('Material Output'); emission=nodes.new('ShaderNodeEmission')
links.new(texture.outputs['Color'],emission.inputs[0]); links.new(emission.outputs[0],output.inputs['Surface'])
center=Vector((low+high)*.5); size=float(max(high-low))
bpy.ops.object.camera_add(); camera=bpy.context.object; camera.data.type='ORTHO'
camera.data.ortho_scale=size*1.2; scene.camera=camera
scene.render.resolution_x=scene.render.resolution_y=768; scene.render.resolution_percentage=100
scene.cycles.samples=8; scene.render.film_transparent=True; scene.view_settings.view_transform='Standard'
for name,direction in [('front',(0,-3,0)),('left',(3,0,0)),('right',(-3,0,0)),('back',(0,3,0)),('three_quarter',(-1.7,-3,.3))]:
    camera.location=center+Vector(direction)*size
    camera.rotation_euler=(center-camera.location).to_track_quat('-Z','Y').to_euler()
    scene.render.filepath=str(out/f'preview_{name}.png'); bpy.ops.render.render(write_still=True)
bpy.ops.wm.save_as_mainfile(filepath=str(out/'review.blend'))
# Also show the actual exported material under studio lighting. Unlit previews
# are useful for paint inspection but hide volume on deliberately plain areas.
links.new(bsdf.outputs['BSDF'],output.inputs['Surface'])
scene.cycles.samples=32
scene.world=bpy.data.worlds.new('StudioWorld'); scene.world.use_nodes=True
scene.world.node_tree.nodes['Background'].inputs[0].default_value=(.20,.20,.20,1)
scene.world.node_tree.nodes['Background'].inputs[1].default_value=.6
for position,power,area in [((-3,-4,5),400,4),((4,-1,3),180,3),((1,3,4),260,3)]:
    bpy.ops.object.light_add(type='AREA',location=center+Vector(position))
    light=bpy.context.object; light.data.energy=power; light.data.shape='DISK'; light.data.size=area
    light.rotation_euler=(center-light.location).to_track_quat('-Z','Y').to_euler()
for name,direction in [('three_quarter',(-1.7,-3,.3)),('left',(3,0,0))]:
    camera.location=center+Vector(direction)*size
    camera.rotation_euler=(center-camera.location).to_track_quat('-Z','Y').to_euler()
    scene.render.filepath=str(out/f'studio_{name}.png'); bpy.ops.render.render(write_still=True)
bpy.ops.wm.save_as_mainfile(filepath=str(out/'studio.blend'))
