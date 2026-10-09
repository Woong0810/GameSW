"""Blender offline compiler: selected .blend action -> runtime PAN1 clip.

Runtime consumes sampled rigid skin transforms, not a hardcoded gait formula.
Bone names/rest pivots must match the PLY2 skeleton. Scale/shear is rejected.
"""
import argparse
import math
from pathlib import Path
import struct
import sys
import bpy
from mathutils import Matrix
sys.path.insert(0, str(Path(__file__).resolve().parent))
from player_rig import BONES

p = argparse.ArgumentParser()
p.add_argument('--source', type=Path, required=True)
p.add_argument('--output', type=Path, required=True)
p.add_argument('--clip', choices=['Walk', 'Run', 'Attack'], default='Walk')
p.add_argument('--sample-rate', type=int, default=60, help='Attack uses 240 to preserve fast joint arcs')
a = p.parse_args(sys.argv[sys.argv.index('--')+1:])
bpy.ops.wm.open_mainfile(filepath=str(a.source.resolve()))
rig = bpy.data.objects['PlayerRig']
action = bpy.data.actions.get(a.clip)
if not rig.animation_data or action is None:
    raise ValueError(f'Missing {a.clip} action')
rig.animation_data.action = action
scene = bpy.context.scene
start, end = action.frame_range
duration = (end-start)*scene.render.fps_base/scene.render.fps
assert 30 <= a.sample_rate <= 240
count = math.ceil(duration*a.sample_rate)+1
distance = float(action.get('cycle_distance', rig.get('walk_distance', 0)))
assert 0 < distance < 10 and 0 < duration < 60
C = Matrix(((1,0,0,0),(0,0,-1,0),(0,1,0,0),(0,0,0,1)))
samples = []
for i in range(count):
    frame = start+(end-start)*i/(count-1)
    scene.frame_set(math.floor(frame), subframe=frame%1)
    for name, parent, pivot in BONES:
        bone = rig.pose.bones[name]
        rest = C.inverted() @ bone.bone.matrix_local
        assert max(abs(rest.translation[j]-pivot[j]) for j in range(3)) < 1e-5
        skin = C.inverted() @ (bone.matrix @ bone.bone.matrix_local.inverted()) @ C
        pos, rot, scale = skin.decompose()
        rebuilt = Matrix.LocRotScale(pos, rot, scale)
        assert max(abs(scale[j]-1) for j in range(3)) < 1e-4
        assert max(abs(skin[r][c]-rebuilt[r][c]) for r in range(4) for c in range(4)) < 1e-4
        samples.append((*pos, rot.x, rot.y, rot.z, rot.w))
a.output.parent.mkdir(parents=True, exist_ok=True)
with a.output.open('wb') as f:
    f.write(struct.pack('<4sIIff', b'PAN1', len(BONES), count, duration, distance))
    for _, parent, pivot in BONES:
        f.write(struct.pack('<i3f', parent, *pivot))
    for sample in samples:
        f.write(struct.pack('<7f', *sample))
print(f'Exported {a.clip}: {count} samples, {duration}s, stride={distance}, {a.output}')
