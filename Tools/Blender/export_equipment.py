"""Package a rigid GLB and a character socket for the game's textured renderer.

EQP1: <4sIIIIi10f>, then triangle vertices <9f> (xyz, rgba, uv), then RGBA8.
Header: magic, vertex count, width, height, bone index, bone parent,
bone rest pivot xyz, unit-height grip xyz, equipment rotation quaternion xyzw.
Geometry stays in metres; only the socket position uses character unit height.
Optional ABL1 sidecar: text magic/count + seven metre-scale cutting-edge xyz.
The sidecar is generated from the same axe profile as the Blender mesh builder.
"""

import argparse
import json
import struct
import sys
from pathlib import Path

import numpy as np
import trimesh

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "Tools/Hunyuan3D"))
from player_rig import BONES
from axe_profile import cutting_edge_gltf


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--source", type=Path, required=True)
    parser.add_argument("--socket", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--blade-preset", type=Path,
                        help="Axe mesh preset; export matching .blade cutting-edge markers")
    args = parser.parse_args()
    socket = json.loads(args.socket.read_text(encoding="utf-8"))
    joint = next(i for i, bone in enumerate(BONES) if bone[0] == socket["bone"])
    _, parent, pivot = BONES[joint]
    grip = np.asarray(socket["grip_position_unit_height"], dtype=float)
    rotation = np.asarray(socket["rotation_xyzw"], dtype=float)
    assert grip.shape == (3,) and rotation.shape == (4,)
    assert np.isfinite(grip).all() and np.isfinite(rotation).all()
    assert abs(np.linalg.norm(rotation) - 1) < 1e-6

    scene = trimesh.load(args.source, force="scene")
    if len(scene.geometry) != 1:
        raise ValueError("Expected one rigid equipment mesh")
    mesh = scene.dump(concatenate=True)
    scale = float(socket.get("equipment_scale", 1))
    if not np.isfinite(scale) or not 0 < scale <= 4:
        raise ValueError("Invalid equipment scale")
    xyz = np.asarray(mesh.vertices) * scale
    edge = None
    if args.blade_preset:
        config = json.loads(args.blade_preset.read_text(encoding="utf-8"))
        edge = np.asarray(cutting_edge_gltf(config)) * scale
        # Validate against the actual exported mesh, not just the author preset.
        distances = np.linalg.norm(edge[:, None, :] - xyz[None, :, :], axis=2).min(axis=1)
        if len(edge) != 7 or not np.isfinite(edge).all() or distances.max() > .01:
            raise ValueError(f"Cutting-edge markers do not match source mesh: {distances}")
    normals = np.asarray(mesh.vertex_normals)
    light = np.array([-.35, .82, .45])
    light /= np.linalg.norm(light)
    shade = np.clip(.85 + .15 * (normals @ light), .70, 1)
    color = np.column_stack((shade, shade, shade, np.ones(len(xyz))))
    uv = np.asarray(mesh.visual.uv).copy()
    # Same top-row image / UV convention used by export_game_player.py.
    uv[:, 1] = 1 - uv[:, 1]
    vertices = np.column_stack((xyz, color, uv))[mesh.faces.ravel()].astype("<f4")
    image = mesh.visual.material.baseColorTexture.convert("RGBA")
    width, height = image.size
    if not np.isfinite(vertices).all() or len(vertices) % 3 or len(vertices) > 120000:
        raise ValueError("Invalid equipment geometry")
    if not (0 < width <= 2048 and 0 < height <= 2048):
        raise ValueError("Invalid equipment texture")
    args.output.parent.mkdir(parents=True, exist_ok=True)
    with args.output.open("wb") as stream:
        stream.write(struct.pack("<4sIIIIi10f", b"EQP1", len(vertices), width, height,
                                 joint, parent, *pivot, *grip, *rotation))
        stream.write(vertices.tobytes())
        stream.write(image.tobytes())
    if edge is not None:
        lines = ['ABL1 7'] + [' '.join(f'{v:.9g}' for v in point) for point in edge]
        args.output.with_suffix('.blade').write_text('\n'.join(lines) + '\n', encoding='ascii')
    print(f"{args.output}: {len(vertices) // 3} triangles, {width}x{height}, "
          f"socket={socket['bone']}, {args.output.stat().st_size} bytes")


if __name__ == "__main__":
    main()
