"""Build a reusable player asset, not a change to the running game's renderer.

blender --background --python Tools/Blender/build_player.py -- --render
Use --preset custom.json --output Assets/Characters/custom/v001 for variants.
"""
import argparse
import json
import sys
from pathlib import Path

import bpy

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
from asset_common import make_collection, make_atlas, preview_setup, aim
from humanoid_builder import build_humanoid


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--preset", type=Path, default=HERE / "presets/player_barbarian.json")
    parser.add_argument("--output", type=Path,
                        default=HERE.parents[1] / "Assets/Characters/player_barbarian/v001")
    parser.add_argument("--render", action="store_true")
    parser.add_argument("--overwrite", action="store_true")
    args = parser.parse_args(sys.argv[sys.argv.index("--")+1:] if "--" in sys.argv else [])
    output = args.output.resolve()
    if (output / "player.blend").exists() and not args.overwrite:
        raise FileExistsError("Existing asset: choose a new version directory or pass --overwrite")
    config = json.loads(args.preset.read_text(encoding="utf-8"))
    if not .5 <= config["height_m"] <= 4 or not .5 <= config["body_width"] <= 2:
        raise ValueError("Unsupported body dimensions")
    output.mkdir(parents=True, exist_ok=True)
    # Create our own scene rather than deleting the user's current scene/data.
    scene = bpy.data.scenes.new("Player_Asset_Review")
    bpy.context.window.scene = scene
    scene.unit_settings.system = "METRIC"
    scene.render.fps = 24
    asset = make_collection("EXPORT_Character", scene)
    stage = make_collection("PREVIEW_ONLY", scene)
    material, atlas = make_atlas(config["palette"], output, config["seed"],
                                 flat=config.get('flat_palette',False))
    if config.get('style') == 'warrior':
        from warrior_builder import build_warrior
        rig, meshes = build_warrior(config, asset, material)
    elif config.get('style') == 'chibi':
        from chibi_builder import build_chibi
        rig, meshes = build_chibi(config, asset, material)
    else:
        rig, meshes = build_humanoid(config, asset, material)

    triangles = 0
    for obj in meshes:
        obj.data.calc_loop_triangles()
        triangles += len(obj.data.loop_triangles)
        for vertex in obj.data.vertices:
            if len(vertex.groups) != 1 or abs(vertex.groups[0].weight-1) > 1e-5:
                raise ValueError("Invalid rigid skin weights")
        if not obj.data.uv_layers:
            raise ValueError("Missing texture UVs")
    if triangles > config.get('triangle_budget',6000):
        raise ValueError(f"Prototype triangle budget exceeded: {triangles}")
    bpy.ops.object.select_all(action="DESELECT")
    for obj in [rig] + meshes:
        obj.select_set(True)
    bpy.context.view_layer.objects.active = rig
    bpy.ops.export_scene.gltf(filepath=str(output / "player.glb"), export_format="GLB",
                              use_selection=True, use_active_scene=True, export_animations=False, export_yup=True,
                              export_def_bones=False)

    camera = preview_setup(scene, stage, config["height_m"])
    if config.get('style') in ('chibi','warrior'):
        camera.data.ortho_scale = config['height_m']*1.30
        scene.view_settings.view_transform = 'Standard'
        scene.view_settings.exposure = -1
    views = [("three_quarter", (3.1,-5,3.3)), ("front", (0,-6,1.4)), ("back", (-3.1,5,3.1))]
    if config.get('style') == 'warrior':
        views = [("three_quarter",(2.5,-6,1.8)),("front",(0,-6,1.05)),("back",(-2.5,6,1.8))]
    if config.get('reference_sheet'):
        views = [('three_quarter',(3,-6,1.7)),('front',(0,-6,1.05)),
                 ('side',(6,0,1.05)),('back',(0,6,1.05))]
    for name, position in views:
        camera.location = position
        aim(camera, (0,0,config["height_m"]*.5))
        if args.render:
            scene.render.filepath = str(output / f"preview_{name}.png")
            bpy.ops.render.render(write_still=True)
    camera.location = (3.1,-5,3.3)
    aim(camera, (0,0,config["height_m"]*.5))
    if args.render and config.get('style') in ('illustrated_pixel','chibi'):
        from pixel_humanoid import pixel_preview
        camera.location = (2.8,-6,2.65)
        camera.data.ortho_scale = config['height_m']*1.32
        aim(camera, (0,0,config['height_m']*.55))
        pixel_preview(scene, output)
    if args.render and config.get('style_review'):
        from style_review import render_review
        render_review(scene, camera, meshes, material, output)
    bpy.ops.object.select_all(action="DESELECT")
    rig.select_set(True)
    bpy.context.view_layer.objects.active = rig
    bpy.ops.wm.save_as_mainfile(filepath=str(output / "player.blend"))
    report = {"name": config["name"], "triangles": triangles, "meshes": len(meshes),
              "bones": len(rig.data.bones), "materials": 1, "texture": [128,128],
              "height_m": config["height_m"], "front_blender": "-Y", "up_blender": "+Z",
              "front_gltf": "+Z", "up_gltf": "+Y", "animations": [],
              "blender_version": bpy.app.version_string, "preset": config}
    (output / "manifest.json").write_text(json.dumps(report, indent=2, ensure_ascii=False), encoding="utf-8")
    print("ASSET_OK", json.dumps({k:v for k,v in report.items() if k != "preset"}))


if __name__ == "__main__":
    main()
