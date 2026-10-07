"""Simplify small surface folds while retaining the head and main silhouette."""
import argparse
import json
from pathlib import Path
import sys
import bpy

parser = argparse.ArgumentParser()
parser.add_argument('--source', type=Path, required=True)
parser.add_argument('--output', type=Path, required=True)
parser.add_argument('--triangles', type=int, default=18000)
args = parser.parse_args(sys.argv[sys.argv.index('--') + 1:])
args.output.mkdir(parents=True, exist_ok=True)
target = args.output / 'mesh.glb'
if target.exists():
    raise SystemExit('Output exists; choose a new version.')
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.gltf(filepath=str(args.source.resolve()))
objects = [o for o in bpy.context.scene.objects if o.type == 'MESH']
before = sum(len(o.data.polygons) for o in objects)
for obj in objects:
    bpy.ops.object.select_all(action='DESELECT')
    obj.select_set(True)
    bpy.context.view_layer.objects.active = obj
    bpy.ops.object.transform_apply(location=False, rotation=True, scale=True)
    # Work on a coarser surface so smoothing removes folds rather than only noise.
    coarse = obj.modifiers.new('Intermediate topology', 'DECIMATE')
    coarse.ratio = min(1., 45000 / before)
    bpy.ops.object.modifier_apply(modifier=coarse.name)
    low = min(v.co.z for v in obj.data.vertices)
    height = max(v.co.z for v in obj.data.vertices) - low
    width = max(abs(v.co.x) for v in obj.data.vertices)
    group = obj.vertex_groups.new(name='Small_fold_reduction')
    for v in obj.data.vertices:
        z = (v.co.z - low) / height
        lateral = abs(v.co.x) / width
        # Full smoothing on boots, cuffs and arms; moderate on torso/cloth.
        # Fade smoothly out below the head to retain face and hair geometry.
        head_fade = max(0., min(1., (.76 - z) / .10))
        weight = (.8 if z < .29 or lateral > .48 else .15) * head_fade
        if weight > 0:
            group.add([v.index], weight, 'REPLACE')
    smooth = obj.modifiers.new('Reduce small folds', 'SMOOTH')
    smooth.factor = .5
    smooth.iterations = 10
    smooth.vertex_group = group.name
    bpy.ops.object.modifier_apply(modifier=smooth.name)
    decimate = obj.modifiers.new('Preview triangle budget', 'DECIMATE')
    total = sum(len(o.data.polygons) for o in objects)
    decimate.ratio = min(1., args.triangles / total)
    bpy.ops.object.modifier_apply(modifier=decimate.name)
    obj.data.validate(clean_customdata=True)
    obj.data.update()
    for polygon in obj.data.polygons:
        polygon.use_smooth = True
bpy.ops.export_scene.gltf(filepath=str(target.resolve()), export_format='GLB')
after = sum(sum(len(p.vertices)-2 for p in o.data.polygons) for o in objects)
stats = dict(source=str(args.source), input_triangles=before, triangles=after,
             vertices=sum(len(o.data.vertices) for o in objects),
             method='weighted smoothing after coarse decimation; protected head')
(args.output / 'simplification.json').write_text(json.dumps(stats, indent=2), encoding='utf-8')
print(json.dumps(stats, indent=2))
