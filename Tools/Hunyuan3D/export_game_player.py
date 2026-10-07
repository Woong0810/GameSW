"""Convert approved GLB into the engine's static textured-mesh package.

Run with the Hunyuan runtime Python. No Blender or Python required at game runtime.
"""
import argparse
from pathlib import Path
import struct
import numpy as np
import trimesh
from player_rig import BONES, weights

p = argparse.ArgumentParser()
p.add_argument('--source', type=Path, required=True)
p.add_argument('--output', type=Path, required=True)
a = p.parse_args()
scene = trimesh.load(a.source, force='scene')
if len(scene.geometry) != 1:
    raise ValueError('Expected one mesh')
mesh = scene.dump(concatenate=True)
xyz = np.asarray(mesh.vertices).copy()
low, high = xyz.min(0), xyz.max(0)
xyz -= [(low[0]+high[0])/2, low[1], (low[2]+high[2])/2]
xyz /= high[1]-low[1]  # Grounded unit height; +Y up, +Z front.
normals = np.asarray(mesh.vertex_normals)
light = np.array([-.35,.82,.45]); light /= np.linalg.norm(light)
shade = np.clip(.85 + .15*(normals @ light), .70, 1)
color = np.column_stack([shade,shade,shade,np.ones(len(xyz))])
uv = np.asarray(mesh.visual.uv).copy()
# trimesh converts glTF UVs to bottom-origin coordinates; raw rows start at top.
uv[:,1] = 1-uv[:,1]
joints, influence = weights(xyz)
vertices = np.column_stack([xyz,color,uv,joints,influence])[mesh.faces.ravel()].astype('<f4')
image = mesh.visual.material.baseColorTexture.convert('RGBA')
w,h = image.size
assert np.isfinite(vertices).all() and len(vertices)%3 == 0
a.output.parent.mkdir(parents=True, exist_ok=True)
with a.output.open('wb') as f:
    f.write(struct.pack('<4sIIII',b'PLY2',len(vertices),w,h,len(BONES)))
    for name,parent,pivot in BONES:
        f.write(struct.pack('<i3f',parent,*pivot))
    f.write(vertices.tobytes()); f.write(image.tobytes())
print(f'{a.output}: {len(vertices)//3} triangles, {w}x{h}, {a.output.stat().st_size} bytes')
