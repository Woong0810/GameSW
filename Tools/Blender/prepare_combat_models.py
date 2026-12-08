"""Bake the checked-in combat v001 GLBs for the game's rigid, vertex-color renderer."""
import argparse
import hashlib
import json
import math
import struct
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
SOURCE = ROOT / "Assets/Modeling/combat_lowpoly/v001"
RUNTIME = ROOT / "SimpleGame/Assets/Combat/v001"
VERTEX = struct.Struct("<14f")
ZERO = (0.0, 0.0, 0.0)


def add(a, b):
    return tuple(x + y for x, y in zip(a, b))


def read_glb(source):
    raw = source.read_bytes()
    magic, version, size = struct.unpack_from("<4sII", raw)
    json_size, json_kind = struct.unpack_from("<I4s", raw, 12)
    bin_size, bin_kind = struct.unpack_from("<I4s", raw, 20 + json_size)
    if (magic, version, size, json_kind, bin_kind) != (b"glTF", 2, len(raw), b"JSON", b"BIN\0") or size != 28 + json_size + bin_size:
        raise ValueError(f"Unexpected GLB layout in {source}")
    return json.loads(raw[20:20 + json_size]), raw[28 + json_size:], hashlib.sha256(raw).hexdigest()


def read_accessor(doc, binary, index, kind):
    accessor = doc["accessors"][index]
    formats = {("VEC2", 5126): "<2f", ("VEC3", 5126): "<3f", ("VEC4", 5126): "<4f", ("SCALAR", 5126): "<f",
               ("SCALAR", 5123): "<H", ("SCALAR", 5125): "<I"}
    if accessor["type"] != kind or "sparse" in accessor or accessor.get("normalized"):
        raise ValueError(f"Unsupported accessor {index}")
    entry = struct.Struct(formats[(kind, accessor["componentType"])])
    view = doc["bufferViews"][accessor["bufferView"]]
    stride = view.get("byteStride", entry.size)
    offset = accessor.get("byteOffset", 0)
    start = view.get("byteOffset", 0) + offset
    count = accessor["count"]
    if (view["buffer"] != 0 or stride < entry.size or min(start, offset) < 0 or count <= 0 or
            offset + (count - 1) * stride + entry.size > view["byteLength"] or start + (count - 1) * stride + entry.size > len(binary)):
        raise ValueError(f"Invalid accessor range {index}")
    return [entry.unpack_from(binary, start + i * stride) for i in range(count)]


def movement(node, pivots, root):
    part = node.removeprefix(f"MON_{root}_")
    if part == "HeldDagger":
        return 2, pivots[f"MON_{root}_UpperArm_R"], ZERO
    name, _, side = part.partition("_")
    if name in ("UpperArm", "Forearm", "Hand"):
        return (1 if side == "L" else 2), pivots[f"MON_{root}_UpperArm_{side}"], ZERO
    if name in ("Thigh", "ShinFoot", "FrontLeg", "FrontPaw", "RearLeg", "RearPaw"):
        parent = "FrontLeg" if name.startswith("Front") else "RearLeg" if name.startswith("Rear") else "Thigh"
        return (3 if (side == "L") != (parent == "RearLeg") else 4), pivots[f"MON_{root}_{parent}_{side}"], ZERO
    if root == "BLADE_WOLF" and part in ("Head", "Jaw"):
        return (5 if part == "Head" else 6), pivots[node], pivots[f"MON_{root}_Head"]
    return 0, pivots[node], ZERO


def face_color(base, triangle):
    a, b, c = triangle
    u = [y - x for x, y in zip(a, b)]
    v = [y - x for x, y in zip(a, c)]
    normal = [u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0]]
    length = math.hypot(*normal)
    facing = sum(a * b for a, b in zip(normal, (-.45, .82, .35))) / length if length else 0
    shade = .65 + .35 * max(0, facing)
    linear = [component * shade for component in base[:3]]
    return tuple(12.92 * x if x <= .0031308 else 1.055 * x ** (1 / 2.4) - .055 for x in linear) + (base[3],)


def bake(asset):
    doc, binary, source_hash = read_glb(SOURCE / asset["file"])
    root = asset["root_node"]
    meshes = []

    def visit(index, parent):
        node = doc["nodes"][index]
        # All v001 nodes use translation only. Reject exporter changes that would otherwise lose a transform.
        if {"matrix", "rotation", "scale"} & node.keys():
            raise ValueError(f"Unsupported transform on {node['name']}")
        pivot = add(parent, node.get("translation", ZERO))
        if "mesh" in node:
            meshes.append((node, pivot))
        for child in node.get("children", ()):
            visit(child, pivot)

    roots = doc["scenes"][doc["scene"]]["nodes"]
    if len(roots) != 1 or doc["nodes"][roots[0]]["name"] != root:
        raise ValueError(f"Catalog and GLB roots disagree for {asset['key']}")
    visit(roots[0], ZERO)
    pivots = {node["name"]: pivot for node, pivot in meshes}
    vertices = bytearray()
    parts = []
    low, high = [math.inf] * 3, [-math.inf] * 3
    for node, pivot in meshes:
        mode, joint, parent = movement(node["name"], pivots, root)
        start = len(vertices)
        for primitive in doc["meshes"][node["mesh"]]["primitives"]:
            if primitive.get("mode", 4) != 4:
                raise ValueError("Combat meshes must be triangles")
            material = doc["materials"][primitive["material"]]
            params = material["pbrMetallicRoughness"]
            base = params.get("baseColorFactor", [1, 1, 1, 1])
            if ("baseColorTexture" in params or material.get("alphaMode", "OPAQUE") != "OPAQUE" or base[3] != 1 or
                    not all(0 <= channel <= 1 for channel in base)):
                raise ValueError(f"Unsupported material {material['name']}")
            positions = read_accessor(doc, binary, primitive["attributes"]["POSITION"], "VEC3")
            positions = [add(position, pivot) for position in positions]
            indices = [value for value, in read_accessor(doc, binary, primitive["indices"], "SCALAR")]
            if len(indices) % 3:
                raise ValueError("Partial triangle")
            for first in range(0, len(indices), 3):
                triangle = [positions[index] for index in indices[first:first + 3]]
                color = face_color(base, triangle)
                for xyz in triangle:
                    for axis, coordinate in enumerate(xyz):
                        if not math.isfinite(coordinate):
                            raise ValueError(f"Non-finite position in {node['name']}")
                        low[axis] = min(low[axis], coordinate)
                        high[axis] = max(high[axis], coordinate)
                    vertices.extend(VERTEX.pack(*xyz, *color, *joint, float(mode), *parent))
        parts.append({"node": node["name"], "pivot_m": pivot, "pose_group": mode,
                      "triangles": (len(vertices) - start) // (3 * VERTEX.size)})

    triangles = len(vertices) // (3 * VERTEX.size)
    bounds = [[lo, hi] for lo, hi in zip(low, high)]
    if triangles != asset["triangles"] or any(
            abs(actual - expected) > .0001 for actual_axis, expected_axis in zip(bounds, asset["validated_gltf_bounds_xyz_m"])
            for actual, expected in zip(actual_axis, expected_axis)):
        raise ValueError(f"Geometry differs from the catalog for {asset['key']}")
    mesh = struct.pack("<4sI", b"CMV1", triangles * 3) + vertices
    return mesh, {"source": asset["file"], "source_sha256": source_hash,
                  "mesh_sha256": hashlib.sha256(mesh).hexdigest(), "triangles": triangles,
                  "bounds_m": bounds, "parts": parts}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--check", action="store_true", help="Validate assets and compare with committed derivatives")
    args = parser.parse_args()
    catalog = json.loads((SOURCE / "catalog.json").read_text(encoding="utf-8"))
    records, outputs = {}, {}
    for asset in catalog["assets"]:
        if asset["key"] == "goblin_dagger":
            continue  # The Goblin GLB contains the complete, grip-aligned dagger mesh.
        mesh, record = bake(asset)
        key = asset["key"]
        records[key] = record
        outputs[key + ".mesh"] = mesh
    if not any(part["node"] == "MON_GOBLIN_HeldDagger" and part["pose_group"] == 2
               for part in records["goblin"]["parts"]):
        raise ValueError("Goblin must have one dagger attached to its right arm")
    manifest = {"version": 1, "package": catalog["package"], "meshes": records}
    outputs["manifest.json"] = (json.dumps(manifest, indent=2) + "\n").encode()
    if args.check:
        for name, data in outputs.items():
            path = RUNTIME / name
            if not path.is_file() or (path.read_bytes().replace(b"\r\n", b"\n") if path.suffix == ".json" else path.read_bytes()) != data:
                raise SystemExit(f"Stale or missing combat derivative: {path}")
    else:
        RUNTIME.mkdir(parents=True, exist_ok=True)
        for name, data in outputs.items():
            (RUNTIME / name).write_bytes(data)
    print(f"Combat v001: {len(records)} meshes, {sum(r['triangles'] for r in records.values())} triangles verified.")


if __name__ == "__main__":
    main()
