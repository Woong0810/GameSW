"""Independent rigid equipment. Grip at origin, handle +Z, blade +X (Blender)."""
import argparse
import json
import sys
from pathlib import Path

import bpy

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
from asset_common import MeshFactory, join_parts, make_collection, make_atlas, preview_setup, aim


def build_axe(collection, material, scale=1):
    mesh = MeshFactory(collection, material, scale)
    mesh.segment('Handle', (0,0,-.38), (0,0,.84), .055,.07,.055,.07,'wood',None)
    mesh.box('Grip', (0,0,0), (.075,.075,.26),'wrap',None,.006)
    mesh.box('Socket', (0,0,.72), (.12,.14,.26),'steel',None,.015)
    mesh.segment('Blade', (.06,0,.72), (.40,0,.72), .22,.40,.10,.075,'steel',None)
    mesh.segment('Edge', (.40,0,.72), (.45,0,.72), .40,.37,.075,.025,'steel_edge',None)
    return join_parts(mesh.parts, 'Axe')


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--output', type=Path, default=HERE.parents[1]/'Assets/Equipment/axe/v001')
    parser.add_argument('--palette', type=Path, default=HERE/'presets/player_barbarian.json')
    parser.add_argument('--scale', type=float, default=1)
    parser.add_argument('--overwrite', action='store_true')
    parser.add_argument('--render', action='store_true')
    args = parser.parse_args(sys.argv[sys.argv.index('--')+1:] if '--' in sys.argv else [])
    output = args.output.resolve()
    if (output/'axe.blend').exists() and not args.overwrite:
        raise FileExistsError('Choose a new output version or pass --overwrite')
    if args.scale <= 0:
        raise ValueError('scale must be positive')
    output.mkdir(parents=True, exist_ok=True)
    config = json.loads(args.palette.read_text(encoding='utf-8'))
    scene = bpy.data.scenes.new('Equipment_Review')
    bpy.context.window.scene = scene
    scene.unit_settings.system = 'METRIC'
    asset = make_collection('EXPORT_Equipment', scene)
    material, _ = make_atlas(config['palette'], output, config['seed'])
    axe = build_axe(asset, material, args.scale)
    bpy.ops.object.select_all(action='DESELECT')
    axe.select_set(True)
    bpy.context.view_layer.objects.active = axe
    bpy.ops.export_scene.gltf(filepath=str(output/'axe.glb'), export_format='GLB', use_selection=True, use_active_scene=True)
    stage = make_collection('PREVIEW_ONLY', scene)
    camera = preview_setup(scene, stage, 1.5*args.scale)
    for obj in stage.objects:
        if obj.type == 'MESH':
            obj.location.z = -.42*args.scale
    camera.location = (2,-5,2)
    aim(camera, (.1,0,.25*args.scale))
    if args.render:
        scene.render.filepath = str(output/'preview.png')
        bpy.ops.render.render(write_still=True)
    bpy.ops.wm.save_as_mainfile(filepath=str(output/'axe.blend'))
    axe.data.calc_loop_triangles()
    (output/'manifest.json').write_text(json.dumps({
        'triangles':len(axe.data.loop_triangles), 'origin':'grip center',
        'attachment':'socket.hand.R or socket.hand.L', 'skinned':False,
        'blender_axes':'handle +Z, blade +X', 'gltf_axes':'handle +Y, blade +X'
    }, indent=2), encoding='utf-8')
    print('WEAPON_OK')


if __name__ == '__main__':
    main()
