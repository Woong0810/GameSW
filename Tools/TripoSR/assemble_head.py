"""Replace a reconstructed character head using explicit, reusable fitting data.

Inputs/outputs use the upstream TripoSR Z-up convention. Triangle clipping
interpolates vertex colors; an actual triangle strip joins the two neck rims.
"""
import argparse
import json
from pathlib import Path

import numpy as np
import trimesh


def clip(mesh, height, keep_above):
    vertices = mesh.vertices.tolist()
    colors = (mesh.visual.vertex_colors.astype(float) / 255).tolist()
    faces = []
    intersections = {}

    def inside(index):
        return (vertices[index][2] >= height) == keep_above

    def crossing(a, b):
        key = tuple(sorted((a, b)))
        if key not in intersections:
            va, vb = np.array(vertices[a]), np.array(vertices[b])
            t = (height - va[2]) / (vb[2] - va[2])
            intersections[key] = len(vertices)
            vertices.append((va + t * (vb - va)).tolist())
            ca, cb = np.array(colors[a]), np.array(colors[b])
            colors.append((ca + t * (cb - ca)).tolist())
        return intersections[key]

    for face in mesh.faces:
        polygon = []
        for a, b in zip(face, np.roll(face, -1)):
            if inside(a):
                polygon.append(int(a))
            if inside(a) != inside(b):
                polygon.append(crossing(int(a), int(b)))
        for i in range(1, len(polygon) - 1):
            faces.append([polygon[0], polygon[i], polygon[i + 1]])
    result = trimesh.Trimesh(vertices=vertices, faces=faces,
                             vertex_colors=np.uint8(np.array(colors).clip(0, 1) * 255),
                             process=False)
    result.remove_unreferenced_vertices()
    return result


def rim(mesh, height):
    edges = mesh.edges_sorted
    unique, counts = np.unique(edges, axis=0, return_counts=True)
    boundary = unique[counts == 1]
    boundary = boundary[np.all(np.abs(mesh.vertices[boundary, 2] - height) < 1e-6, axis=1)]
    adjacency = {}
    for a, b in boundary:
        adjacency.setdefault(int(a), []).append(int(b))
        adjacency.setdefault(int(b), []).append(int(a))
    if not adjacency or any(len(n) != 2 for n in adjacency.values()):
        raise ValueError('Neck cut must produce a closed boundary loop')
    start = min(adjacency)
    loop, previous, current = [], None, start
    while current not in loop:
        loop.append(current)
        following = [n for n in adjacency[current] if n != previous][0]
        previous, current = current, following
    if current != start or len(loop) != len(adjacency):
        raise ValueError('Cut has multiple loops; adjust the neck plane')
    points = mesh.vertices[loop, :2]
    area = np.sum(points[:, 0] * np.roll(points[:, 1], -1) -
                  points[:, 1] * np.roll(points[:, 0], -1))
    if area < 0:
        loop.reverse()
    points = mesh.vertices[loop, :2]
    angles = np.arctan2(*(points - points.mean(axis=0))[:, ::-1].T)
    first = int(np.argmin(angles))
    return loop[first:] + loop[:first]


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--config', type=Path, required=True)
    args = parser.parse_args()
    cfg = json.loads(args.config.read_text(encoding='utf-8'))
    output = Path(cfg['output'])
    output.mkdir(parents=True, exist_ok=True)
    if (output / 'mesh.glb').exists():
        raise FileExistsError('Use a new output directory')
    body = clip(trimesh.load(cfg['body'], force='mesh'), cfg['body_cut_z'], False)
    # Remove the old reconstruction's remaining forward chin under the cut.
    neck_zone = np.clip((body.vertices[:, 2] - .355) / .03, 0, 1)
    body.vertices[:, 0] -= neck_zone * np.maximum(body.vertices[:, 0] - .083, 0)
    head = clip(trimesh.load(cfg['head'], force='mesh'), cfg['head_cut_z'], True)
    body_ring = rim(body, cfg['body_cut_z'])
    head_ring = rim(head, cfg['head_cut_z'])
    head_center = head.vertices[head_ring].mean(axis=0)
    body_center = body.vertices[body_ring].mean(axis=0)
    scale = cfg['head_scale']
    yaw = np.deg2rad(cfg['head_yaw_degrees'])
    rotation = np.array([[np.cos(yaw), -np.sin(yaw), 0],
                         [np.sin(yaw), np.cos(yaw), 0], [0, 0, 1]])
    head.vertices = ((head.vertices - head_center) * scale) @ rotation.T + body_center
    head.vertices[:, 2] += cfg['neck_gap']
    # Match the new neck perimeter to the retained body's cross-section.
    # Fade the correction before the chin to avoid a projecting bust flange.
    head_xy = head.vertices[head_ring, :2] - body_center[:2]
    body_xy = body.vertices[body_ring, :2] - body_center[:2]
    neck_ratio = np.ptp(body_xy, axis=0) / np.maximum(np.ptp(head_xy, axis=0), 1e-8)
    blend = np.clip(1 - (head.vertices[:, 2] - body_center[2] - cfg['neck_gap']) / .035, 0, 1)
    head.vertices[:, :2] = body_center[:2] + (head.vertices[:, :2] - body_center[:2]) * (1 + blend[:, None] * (neck_ratio - 1))
    # Blend base-of-neck tone to the retained body, leaving the face untouched.
    hc = head.visual.vertex_colors.astype(float)
    bc = body.visual.vertex_colors.astype(float)
    delta = bc[body_ring, :3].mean(axis=0) - hc[head_ring, :3].mean(axis=0)
    weight = np.clip(1 - (head.vertices[:, 2] - body_center[2]) / .025, 0, 1)
    hc[:, :3] += weight[:, None] * delta
    head.visual.vertex_colors = np.uint8(hc.clip(0, 255))
    offset = len(body.vertices)
    faces = np.vstack([body.faces, head.faces + offset]).tolist()
    a, b = body_ring, [i + offset for i in head_ring]
    i = j = 0
    while i < len(a) or j < len(b):
        if j == len(b) or (i < len(a) and (i + 1) / len(a) <= (j + 1) / len(b)):
            faces.append([a[i % len(a)], a[(i + 1) % len(a)], b[j % len(b)]])
            i += 1
        else:
            faces.append([a[i % len(a)], b[(j + 1) % len(b)], b[j % len(b)]])
            j += 1
    merged = trimesh.Trimesh(vertices=np.vstack([body.vertices, head.vertices]), faces=faces,
                            vertex_colors=np.vstack([body.visual.vertex_colors, head.visual.vertex_colors]),
                            process=False)
    merged.fix_normals()
    components = merged.split(only_watertight=False)
    discarded = sum(len(c.faces) for c in components if len(c.faces) < 200)
    merged = trimesh.util.concatenate([c for c in components if len(c.faces) >= 200])
    merged.export(output / 'mesh.glb')
    report = dict(cfg, vertices=len(merged.vertices), triangles=len(merged.faces),
                  source_head_center=head_center.tolist(), body_neck_center=body_center.tolist(),
                  discarded_fragment_triangles=discarded,
                  watertight=bool(merged.is_watertight), winding_consistent=bool(merged.is_winding_consistent),
                  neck_rim_vertices=[len(a), len(b)], connected_components=len(merged.split(only_watertight=False)))
    (output / 'assembly.json').write_text(json.dumps(report, indent=2), encoding='utf-8')
    print(json.dumps(report, indent=2))


if __name__ == '__main__':
    main()
