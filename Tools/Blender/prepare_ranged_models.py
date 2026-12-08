"""Bake ranged-and-magic v001 using the game's existing colored mesh format."""
import argparse
import ast
from bisect import bisect_right
import hashlib
import json
import math
import struct

from prepare_combat_models import ROOT, VERTEX, face_color, read_accessor, read_glb
from prepare_labyrinth_models import channel_at, combine, node_matrix

SOURCE = ROOT / "Assets/Modeling/ranged_and_magic/v001"
RUNTIME = ROOT / "SimpleGame/Assets/Combat/v001"


def clip_tracks(doc, binary, name):
    tracks = {}
    clip = next(clip for clip in doc["animations"] if clip["name"] == name)
    for channel in clip["channels"]:
        sampler = clip["samplers"][channel["sampler"]]
        target = channel["target"]
        kind = target["path"]
        interpolation = sampler.get("interpolation", "LINEAR")
        if interpolation not in ("LINEAR", "STEP") or kind not in ("translation", "rotation", "scale"):
            raise ValueError(f"Unsupported animation in {name}")
        times = [value for value, in read_accessor(doc, binary, sampler["input"], "SCALAR")]
        values = read_accessor(doc, binary, sampler["output"], "VEC4" if kind == "rotation" else "VEC3")
        tracks.setdefault(target["node"], {})[kind] = (times, values, kind == "rotation", interpolation)
    return tracks


def sample(track, time):
    times, values, rotation, interpolation = track
    if interpolation == "STEP":
        return values[max(0, bisect_right(times, time)-1)]
    return channel_at((times, values, rotation), time)


def bake(asset, time=None):
    doc, binary, digest = read_glb(SOURCE / asset["file"])
    if digest != asset["sha256"]:
        raise ValueError(f"Source hash differs for {asset['id']}")
    tracks = clip_tracks(doc, binary, asset["animation"]["clip"]) if time is not None else {}
    packed = bytearray()

    def visit(index, parent=None):
        node = doc["nodes"][index]
        local = node_matrix({**node, **{k: sample(v, time) for k, v in tracks.get(index, {}).items()}})
        world = combine(parent, local) if parent else local
        if "mesh" in node:
            for primitive in doc["meshes"][node["mesh"]]["primitives"]:
                material = doc["materials"][primitive["material"]]
                pbr = material.get("pbrMetallicRoughness", {})
                if "baseColorTexture" in pbr or primitive.get("mode", 4) != 4:
                    raise ValueError(f"Expected colored triangles on {node['name']}")
                base = pbr.get("baseColorFactor", (1, 1, 1, 1))
                emit = material.get("emissiveFactor", (0, 0, 0))
                rgb = tuple(max(base[i], min(1, emit[i])) for i in range(3))
                points = read_accessor(doc, binary, primitive["attributes"]["POSITION"], "VEC3")
                points = [tuple(sum(a*b for a, b in zip(row, (*p, 1))) for row in world) for p in points]
                indices = [value for value, in read_accessor(doc, binary, primitive["indices"], "SCALAR")]
                if len(indices) % 3:
                    raise ValueError(f"Partial triangle on {node['name']}")
                for first in range(0, len(indices), 3):
                    triangle = [points[j] for j in indices[first:first+3]]
                    color = face_color((*rgb, base[3]), triangle)
                    for point in triangle:
                        if not all(math.isfinite(v) and abs(v) <= 10 for v in point):
                            raise ValueError(f"Position out of range on {node['name']}")
                        packed.extend(VERTEX.pack(*point, *color, *([0]*7)))
        for child in node.get("children", []):
            visit(child, world)

    for root in doc["scenes"][doc["scene"]]["nodes"]:
        visit(root)
    count = len(packed) // VERTEX.size
    if count != asset["triangles"] * 3:
        raise ValueError(f"Unexpected triangle count on {asset['id']}")
    return struct.pack("<4sI", b"CMV1", count) + packed


def bow_motion(record):
    doc, binary, digest = read_glb(SOURCE / record["file"])
    if digest != record["sha256"]:
        raise ValueError("Bow motion hash differs from the catalog")
    tracks = clip_tracks(doc, binary, record["clip"])
    source = ast.parse((ROOT / "Tools/Hunyuan3D/player_rig.py").read_text(encoding="utf-8"))
    bones = ast.literal_eval(next(x.value for x in source.body if isinstance(x, ast.Assign) and
                                 any(isinstance(t, ast.Name) and t.id == "BONES" for t in x.targets)))
    node_ids = {node["name"]: i for i, node in enumerate(doc["nodes"])}
    frames = record["frames"]
    count = frames["recovery"] - frames["release"] + 1
    duration = (count - 1) / record["fps"]
    data = bytearray(struct.pack("<4sIIff", b"PAN1", len(bones), count, duration, 1.0))
    for _, parent, pivot in bones:
        data.extend(struct.pack("<i3f", parent, *pivot))

    def multiply(a, b):
        x, y, z, w = a
        p, q, r, s = b
        return (w*p+x*s+y*r-z*q, w*q+y*s+z*p-x*r, w*r+z*s+x*q-y*p, w*s-x*p-y*q-z*r)

    for frame in range(frames["release"], frames["recovery"] + 1):
        time = (frame - frames["ready"]) / record["fps"]
        posed = []
        for name, parent, pivot in bones:
            index = node_ids[name]
            node = doc["nodes"][index]
            rest = tuple(pivot[j] - bones[parent][2][j] for j in range(3)) if parent >= 0 else pivot
            if math.dist(rest, node.get("translation", (0, 0, 0))) > 1e-5 or "rotation" in node:
                raise ValueError(f"Bow rig rest mismatch for {name}")
            local = {**node, **{k: sample(v, time) for k, v in tracks[index].items()}}
            if any(abs(v-1) > 1e-4 for v in local.get("scale", (1, 1, 1))):
                raise ValueError(f"Nonrigid pose for {name}")
            matrix = node_matrix(local)
            quat = tuple(local.get("rotation", (0, 0, 0, 1)))
            if parent >= 0:
                matrix = combine(posed[parent][0], matrix)
                quat = multiply(posed[parent][1], quat)
            posed.append((matrix, quat))
            shift = tuple(row[3] - sum(row[j]*pivot[j] for j in range(3)) for row in matrix)
            data.extend(struct.pack("<7f", *shift, *(q/math.hypot(*quat) for q in quat)))
    return data


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--check", action="store_true")
    args = parser.parse_args()
    catalog = json.loads((SOURCE / "catalog.json").read_text(encoding="utf-8"))
    outputs = {}
    for asset in catalog["assets"]:
        outputs[asset["id"] + ".mesh"] = bake(asset)
        if asset["id"] in ("hunting_bow", "scout_crossbow"):
            frame = asset["key_frames"]["drawn"] if asset["id"] == "hunting_bow" else 17
            outputs[asset["id"] + "_drawn.mesh"] = bake(asset, (frame - 1) / asset["animation"]["fps"])
    icon = catalog["bow_icon"]
    image = (SOURCE / icon["file"]).read_bytes()
    if hashlib.sha256(image).hexdigest() != icon["sha256"]:
        raise ValueError("Bow icon hash differs from the catalog")
    outputs["gear_hunting_bow.png"] = image
    outputs["player.bow"] = bow_motion(catalog["player_animation"])
    for name, payload in outputs.items():
        path = RUNTIME / name
        if args.check:
            if path.read_bytes() != payload:
                raise ValueError(f"Stale derivative: {path}")
        else:
            path.write_bytes(payload)
    print(f"Ranged v001: {len(outputs)} runtime assets verified")


if __name__ == "__main__":
    main()
