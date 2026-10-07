"""Non-destructive regional cleanup of the reconstructed head/neck mesh.

Keeps triangle connectivity and source facial geometry. Outputs a fresh version
for texture_head.py; smoothing is limited to neck transition and upper hair.
"""
import argparse
import json
from pathlib import Path

import numpy as np
import trimesh
from scipy.sparse import coo_matrix


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--source', type=Path, required=True)
    parser.add_argument('--output', type=Path, required=True)
    args = parser.parse_args()
    if args.output.exists():
        raise FileExistsError('Choose a fresh version directory')
    mesh = trimesh.load(args.source / 'mesh.glb', force='mesh')
    cfg = json.loads((args.source / 'assembly.json').read_text())
    v = mesh.vertices.copy()
    before = v.copy()
    z = v[:, 2]
    # Constrain the residual bust flange to an elliptical neck envelope.
    neck = np.clip((z - .370) / .014, 0, 1) * np.clip((.428 - z) / .014, 0, 1)
    centers_x = np.interp(z, [.37, .39, .415, .428], [.025, .028, .032, .040])
    rx = np.interp(z, [.37, .39, .415, .428], [.065, .050, .052, .064])
    ry = np.interp(z, [.37, .39, .415, .428], [.084, .058, .057, .069])
    delta = v[:, :2] - np.column_stack((centers_x, np.full(len(v), -.004)))
    radius = np.sqrt((delta[:, 0] / rx) ** 2 + (delta[:, 1] / ry) ** 2)
    contraction = 1 - neck * (1 - 1 / np.maximum(radius, 1))
    v[:, :2] -= delta * (1 - contraction[:, None])
    edges = mesh.edges_unique
    rows = np.r_[edges[:, 0], edges[:, 1]]
    cols = np.r_[edges[:, 1], edges[:, 0]]
    degrees = np.bincount(rows, minlength=len(v))
    adjacency = coo_matrix((1 / degrees[rows], (rows, cols)), shape=(len(v), len(v))).tocsr()
    hair = np.clip((z - .479) / .019, 0, 1)
    weights = np.maximum(neck * .45, hair * .22)
    for _ in range(32):
        v += weights[:, None] * (adjacency @ v - v)
    mesh.vertices = v
    mesh.fix_normals()
    colors = mesh.visual.vertex_colors.copy().astype(float)
    # Replace pale reconstruction streaks on the hair with a restrained brown.
    # Front strands are subsequently supplied by the approved reference projection.
    hair_color_weight = np.maximum(np.clip((z - .474) / .015, 0, 1),
        np.clip((z - .436) / .02, 0, 1) * np.clip((.025 - v[:, 0]) / .03, 0, 1))
    def linear_color(rgb):
        c = np.array(rgb) / 255.
        return np.where(c <= .04045, c / 12.92, ((c + .055) / 1.055) ** 2.4) * 255
    brown = linear_color([119., 70., 39.])
    modulation = np.clip(mesh.vertex_normals[:, 2] * .08 + 1, .9, 1.08)
    colors[:, :3] = colors[:, :3] * (1 - hair_color_weight[:, None]) + brown * modulation[:, None] * hair_color_weight[:, None]
    # The source neck contains baked shadows from two different reconstructions.
    # Match the joint locally; preserve distant body colors and facial texture.
    neck_tint = neck * .92
    colors[:, :3] = colors[:, :3] * (1 - neck_tint[:, None]) + linear_color([217., 176., 145.]) * neck_tint[:, None]
    mesh.visual.vertex_colors = colors.clip(0, 255).astype(np.uint8)
    args.output.mkdir(parents=True)
    mesh.export(args.output / 'mesh.glb')
    displacement = np.linalg.norm(v - before, axis=1)
    cfg.update(output=str(args.output), refinement_source=str(args.source),
               suppress_upper_hair_projection=True,
               triangles=len(mesh.faces), vertices=len(v), watertight=bool(mesh.is_watertight),
               winding_consistent=bool(mesh.is_winding_consistent),
               connected_components=len(mesh.split(only_watertight=False)),
               max_vertex_displacement=float(displacement.max()),
               changed_vertices=int(np.count_nonzero(displacement > 1e-8)))
    (args.output / 'assembly.json').write_text(json.dumps(cfg, indent=2), encoding='utf-8')
    print(json.dumps(cfg, indent=2))


if __name__ == '__main__':
    main()
