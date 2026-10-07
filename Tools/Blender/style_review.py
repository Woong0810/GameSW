"""Deterministic banded normal shading and exact city-camera size review.

Preview shader is Blender-only. Exported GLB retains its conventional base material.
No generative images or painted-over model renders are used.
"""
import json
import math
import bpy
from mathutils import Vector
from asset_common import aim


def toon_material(source):
    material=source.copy()
    material.name='REVIEW_four_tone_normal_shader'
    nodes,links=material.node_tree.nodes,material.node_tree.links
    output=next(n for n in nodes if n.type=='OUTPUT_MATERIAL')
    texture=next(n for n in nodes if n.type=='TEX_IMAGE')
    geom=nodes.new('ShaderNodeNewGeometry')
    dot=nodes.new('ShaderNodeVectorMath')
    dot.operation='DOT_PRODUCT'
    dot.inputs[1].default_value=Vector((-.5,-.7,.55)).normalized()
    links.new(geom.outputs['Normal'],dot.inputs[0])
    remap=nodes.new('ShaderNodeMath')
    remap.operation='MULTIPLY_ADD'
    remap.inputs[1].default_value=.5
    remap.inputs[2].default_value=.5
    links.new(dot.outputs['Value'],remap.inputs[0])
    ramp=nodes.new('ShaderNodeValToRGB')
    ramp.color_ramp.interpolation='CONSTANT'
    levels=[(0,(.29,.24,.31,1)),(.38,(.56,.45,.45,1)),
            (.60,(.86,.76,.69,1)),(.81,(1.12,1.05,.95,1))]
    for i,(pos,color) in enumerate(levels):
        element=ramp.color_ramp.elements[i] if i<2 else ramp.color_ramp.elements.new(pos)
        element.position=pos
        element.color=color
    links.new(remap.outputs[0],ramp.inputs[0])
    mix=nodes.new('ShaderNodeMixRGB')
    mix.blend_type='MULTIPLY'
    mix.inputs[0].default_value=1
    links.new(texture.outputs['Color'],mix.inputs[1])
    links.new(ramp.outputs['Color'],mix.inputs[2])
    emission=nodes.new('ShaderNodeEmission')
    links.new(mix.outputs[0],emission.inputs[0])
    links.new(emission.outputs[0],output.inputs['Surface'])
    return material


def outlined(source_path, output_path, factor=1, outline=True):
    source=bpy.data.images.load(str(source_path),check_existing=False)
    width,height=source.size
    data=list(source.pixels)
    result=[]
    for y in range(height):
        for x in range(width):
            idx=(y*width+x)*4
            if data[idx+3]>=.5:
                result.append(tuple(data[idx:idx+3])+(1,))
            else:
                edge=outline and any(data[(ny*width+nx)*4+3]>=.5
                    for nx,ny in ((x-1,y),(x+1,y),(x,y-1),(x,y+1))
                    if 0<=nx<width and 0<=ny<height)
                result.append((.075,.060,.080,1) if edge else (.15,.18,.20,1))
    image=bpy.data.images.new(output_path.stem,width=width*factor,height=height*factor)
    pixels=[]
    for y in range(height*factor):
        for x in range(width*factor):
            pixels.extend(result[(y//factor)*width+x//factor])
    image.pixels.foreach_set(pixels)
    image.filepath_raw=str(output_path)
    image.file_format='PNG'
    image.save()
    occupied=[(i%width,i//width) for i in range(width*height) if data[i*4+3]>=.5]
    return {'width':max(x for x,y in occupied)-min(x for x,y in occupied)+1,
            'height':max(y for x,y in occupied)-min(y for x,y in occupied)+1}


def render_review(scene,camera,meshes,material,output):
    toon=toon_material(material)
    for obj in meshes:
        obj.data.materials[0]=toon
    for obj in scene.objects:
        if obj.name.startswith('Preview_ground'):
            obj.hide_render=True
    scene.render.film_transparent=True
    scene.view_settings.view_transform='Standard'
    scene.view_settings.exposure=0
    scene.cycles.samples=8
    scene.cycles.use_denoising=False
    scene.cycles.filter_width=.01
    scene.render.resolution_percentage=100
    scale=min(1920/460,1080/340)*10
    reports={}
    for name,yaw,pitch,size,ortho in [
        ('reference_angle',.25,.16,(128,160),2.45),
        ('city_walk',.4,.7,(128,128),128/scale),
        ('city_high',.4,1.05,(128,128),128/scale),
        ('city_detail',.4,.7,(192,192),2.5),
    ]:
        target=Vector((0,0,1))
        direction=Vector((math.sin(yaw)*math.cos(pitch),-math.cos(yaw)*math.cos(pitch),math.sin(pitch)))
        camera.location=target+direction*8
        aim(camera,target)
        camera.data.ortho_scale=ortho
        scene.render.resolution_x,scene.render.resolution_y=size
        scene.render.filepath=str(output/f'{name}_raw.png')
        bpy.ops.render.render(write_still=True)
        reports[name]=outlined(output/f'{name}_raw.png',output/f'{name}_native.png')
        outlined(output/f'{name}_raw.png',output/f'{name}_4x.png',4)
        if name=='city_walk':
            outlined(output/f'{name}_raw.png',output/'city_walk_no_outline_4x.png',4,False)
    reports.update({'source_viewport':[1920,1080], 'city_zoom':10,
        'pixels_per_meter':scale, 'yaw_radians':.4, 'pitches_radians':[.7,1.05],
        'source':'PrototypeScene.cpp Scale/View; PrototypeDistrictWorld.cpp DistrictWorldFocus',
        'note':'Blender recreation of camera/scale, not an in-game screenshot. Shader and outline not in GLB.'})
    (output/'camera_review.json').write_text(json.dumps(reports,indent=2),encoding='utf-8')
    # Open the blend on the most useful city view, at an enlarged inspection resolution.
    target=Vector((0,0,1))
    camera.location=target+Vector((math.sin(.4)*math.cos(.7),-math.cos(.4)*math.cos(.7),math.sin(.7)))*8
    aim(camera,target)
    camera.data.ortho_scale=2.5
    scene.render.resolution_x=scene.render.resolution_y=512
