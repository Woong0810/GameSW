"""Read-only exported rigid equipment checks. Standard Python, no game build."""

import argparse
import json
import math
import struct
from pathlib import Path


def read_glb(path):
    raw = path.read_bytes()
    magic, version, total = struct.unpack_from("<4sII", raw)
    assert magic == b"glTF" and version == 2 and total == len(raw)
    offset, document, binary = 12, None, None
    while offset < len(raw):
        size, kind = struct.unpack_from("<II", raw, offset)
        chunk = raw[offset + 8:offset + 8 + size]
        if kind == 0x4E4F534A:
            document = json.loads(chunk)
        elif kind == 0x004E4942:
            binary = chunk
        offset += size + 8
    assert document is not None and binary is not None
    return document, binary


def accessor_values(document, binary, index):
    accessor = document["accessors"][index]
    assert "sparse" not in accessor
    view = document["bufferViews"][accessor["bufferView"]]
    assert view["buffer"] == 0
    count = {"SCALAR": 1, "VEC2": 2, "VEC3": 3, "VEC4": 4}[accessor["type"]]
    kind = {5121: "B", 5123: "H", 5125: "I", 5126: "f"}[accessor["componentType"]]
    fmt = "<" + kind * count
    stride = view.get("byteStride", struct.calcsize(fmt))
    offset = view.get("byteOffset", 0) + accessor.get("byteOffset", 0)
    return [struct.unpack_from(fmt, binary, offset + i * stride) for i in range(accessor["count"])]


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("directory", type=Path)
    args = parser.parse_args()
    manifest = json.loads((args.directory / "manifest.json").read_text(encoding="utf-8"))
    document, binary = read_glb(args.directory / "axe.glb")
    assert len(document["meshes"]) == len(document["materials"]) == 1
    assert not document.get("skins") and not document.get("animations")
    assert len(document["meshes"][0]["primitives"]) == 1
    primitive = document["meshes"][0]["primitives"][0]
    assert primitive.get("mode", 4) == 4 and primitive["material"] == 0
    positions = accessor_values(document, binary, primitive["attributes"]["POSITION"])
    normals = accessor_values(document, binary, primitive["attributes"]["NORMAL"])
    uv = accessor_values(document, binary, primitive["attributes"]["TEXCOORD_0"])
    indices = [item[0] for item in accessor_values(document, binary, primitive["indices"])]
    assert len(positions) == len(normals) == len(uv)
    assert len(indices) % 3 == 0 and max(indices) < len(positions)
    assert len(indices) // 3 == manifest["statistics"]["triangles"]
    assert all(math.isfinite(v) for vector in positions + normals + uv for v in vector)
    assert all(abs(sum(v * v for v in normal) - 1) < 1e-4 for normal in normals)
    assert all(0 <= value <= 1 for point in uv for value in point)
    # Blender exports Closest as NEAREST_MIPMAP_NEAREST for minification.
    assert all(sampler["magFilter"] == 9728 and sampler["minFilter"] in (9728, 9984)
               for sampler in document["samplers"])
    assert all("uri" not in image and "bufferView" in image for image in document["images"])
    length = max(p[1] for p in positions) - min(p[1] for p in positions)
    width = max(p[0] for p in positions) - min(p[0] for p in positions)
    assert abs(length - manifest["preset"]["overall_length_m"]) < 1e-6
    assert abs(width - manifest["preset"]["head_width_m"]) < 1e-6
    mesh_nodes = [node for node in document["nodes"] if "mesh" in node]
    assert len(mesh_nodes) == 1
    node = mesh_nodes[0]
    assert node.get("translation", [0, 0, 0]) == [0, 0, 0]
    assert node.get("scale", [1, 1, 1]) == [1, 1, 1]
    assert node.get("rotation", [0, 0, 0, 1]) == [0, 0, 0, 1]
    assert manifest["statistics"]["nonmanifold_edges"] == 0
    print(f"AXE_VALIDATED: {len(indices) // 3} triangles; one mesh/primitive/material; "
          f"{length:.3f} m long, {width:.3f} m head; grip at origin; nearest embedded textures; no rig.")


if __name__ == "__main__":
    main()
