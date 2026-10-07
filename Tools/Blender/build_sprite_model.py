"""Build and render a reusable 3D interpretation of sprite v003.

blender --background --python Tools/Blender/build_sprite_model.py
"""
import json
import sys
from pathlib import Path
import bpy
from mathutils import Vector

HERE=Path(__file__).resolve().parent
sys.path.insert(0,str(HERE))
from asset_common import make_collection,make_atlas,preview_setup,aim
from warrior_builder import build_warrior


def main():
    output=HERE.parents[1]/'Assets/Characters/player_barbarian/v007'
    output.mkdir(parents=True,exist_ok=True)
    config=json.loads((HERE/'presets/player_reference.json').read_text())
    config.update(reference_sheet=False,sprite_reference=True,name='sprite_v003_3d')
    config['palette'].update(skin=[233,166,103],hair=[104,61,35],
        leather=[104,58,35],cloth=[143,40,33],wrap=[239,217,170],stone=[94,87,78])
    scene=bpy.data.scenes.new('Sprite_Model_Review')
    bpy.context.window.scene=scene
    collection=make_collection('EXPORT_Character',scene)
    stage=make_collection('PREVIEW_ONLY',scene)
    material,atlas=make_atlas(config['palette'],output,flat=True)
    rig,meshes=build_warrior(config,collection,material)
    # Bring the head and upper-body ratio closer to the approved sprite.
    scale=config['height_m']/2.2
    def warp(p):
        p=Vector(p)
        z=p.z/scale
        if z>1.77:
            p.x*=1.10;p.y*=1.08
        return p
    for obj in meshes:
        for vertex in obj.data.vertices:
            vertex.co=warp(vertex.co)
    bpy.context.view_layer.objects.active=rig
    bpy.ops.object.mode_set(mode='EDIT')
    for bone in rig.data.edit_bones:
        bone.head=warp(bone.head);bone.tail=warp(bone.tail)
    bpy.ops.object.mode_set(mode='OBJECT')
    bpy.ops.object.select_all(action='DESELECT')
    for obj in [rig]+meshes:obj.select_set(True)
    bpy.ops.export_scene.gltf(filepath=str(output/'player.glb'),export_format='GLB',
        use_selection=True,use_active_scene=True,export_animations=False)
    # Quantized normal lighting for the Blender review only. GLB keeps standard material.
    nodes=material.node_tree.nodes;links=material.node_tree.links
    tex=next(n for n in nodes if n.type=='TEX_IMAGE')
    geom=nodes.new('ShaderNodeNewGeometry')
    dot=nodes.new('ShaderNodeVectorMath');dot.operation='DOT_PRODUCT'
    dot.inputs[1].default_value=(-.35,-.55,.76)
    links.new(geom.outputs['Normal'],dot.inputs[0])
    ramp=nodes.new('ShaderNodeValToRGB');ramp.color_ramp.interpolation='CONSTANT'
    ramp.color_ramp.elements.remove(ramp.color_ramp.elements[1])
    for i,(pos,val) in enumerate([(0,.40),(.15,.62),(.45,.82),(.72,1.0)]):
        el=ramp.color_ramp.elements[0] if i==0 else ramp.color_ramp.elements.new(pos)
        el.position=pos;el.color=(val,val,val,1)
    links.new(dot.outputs['Value'],ramp.inputs[0])
    mix=nodes.new('ShaderNodeMixRGB');mix.blend_type='MULTIPLY';mix.inputs[0].default_value=1
    links.new(tex.outputs['Color'],mix.inputs[1]);links.new(ramp.outputs[0],mix.inputs[2])
    em=nodes.new('ShaderNodeEmission');links.new(mix.outputs[0],em.inputs[0])
    out=next(n for n in nodes if n.type=='OUTPUT_MATERIAL');links.new(em.outputs[0],out.inputs['Surface'])
    camera=preview_setup(scene,stage,config['height_m'])
    for obj in list(stage.objects):
        if obj.type=='MESH':
            bpy.data.objects.remove(obj,do_unlink=True)
    scene.cycles.samples=8
    scene.render.film_transparent=True
    scene.view_settings.view_transform='Standard'
    scene.view_settings.exposure=0
    camera.data.ortho_scale=2.65
    for name,pos in [('game',(-3,-6,5.0)),('front',(0,-6,1.1)),('back',(3,6,3))]:
        camera.location=pos;aim(camera,(0,0,1.05))
        scene.render.resolution_x=512;scene.render.resolution_y=640
        scene.render.filepath=str(output/f'preview_{name}.png')
        bpy.ops.render.render(write_still=True)
    camera.location=(-3,-6,5);aim(camera,(0,0,1.05))
    scene.render.resolution_x=128;scene.render.resolution_y=160
    scene.render.filepath=str(output/'preview_game_native.png')
    bpy.ops.render.render(write_still=True)
    bpy.ops.wm.save_as_mainfile(filepath=str(output/'player.blend'))
    meshes[0].data.calc_loop_triangles()
    report={'triangles':len(meshes[0].data.loop_triangles),'vertices':len(meshes[0].data.vertices),
        'polygons':len(meshes[0].data.polygons),'bones':len(rig.data.bones),
        'reference':'Assets/Characters/player_sprite/v003/idle_concept.png',
        'limitations':['Rigid per-part weights; no animation','Disconnected anatomy surfaces',
                       'Blender toon review shader differs from standard GLB material',
                       'Sprite resemblance is approximate; no engine integration']}
    (output/'manifest.json').write_text(json.dumps(report,indent=2),encoding='utf-8')
    print('ASSET_OK',json.dumps(report))


if __name__=='__main__':main()
