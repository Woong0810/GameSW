"""Bake labyrinth v001 prop meshes and rigid animation for the game renderer."""
import argparse
from bisect import bisect_right
import hashlib
import json
import math
import struct
import wave

from prepare_combat_models import ROOT, VERTEX, face_color, read_accessor, read_glb
from prepare_remaining_models import bake as bake_prop

SOURCE = ROOT / "Assets/Modeling/labyrinth_lowpoly/v001"
RUNTIME = ROOT / "SimpleGame/Assets/Labyrinth/v001"
FIRST_PROP = 1100
POSE_RATE = 12
EQUIPMENT = {
    "goblin_swordsman": ["goblin_scimitar"],
    "goblin_archer": ["goblin_shortbow", "goblin_quiver"],
    "kobold_shieldbearer": ["kobold_shield"],
}
# The terrain shader indexes these layers by floor, region and surface role.
GROUND_LAYERS = (
    "f1_bedrock", "f1_wet_bedrock",
    "forest_leaf_floor", "forest_packed_path", "forest_root_moss",
    "beast_canyon_rock", "beast_worn_path", "beast_scree",
    "dead_black_mud", "dead_compacted_path", "dead_shallow_margin",
    "desert_fine_sand", "desert_gravel_track", "desert_ruin_bedrock",
    "f1_buried_slate", "f1_pebble_patch",
    "north_edge_blend", "east_edge_blend", "south_edge_blend", "west_edge_blend",
)


def digest(data):
    return hashlib.sha256(data).hexdigest()


def node_matrix(node):
    if "matrix" in node:
        raise ValueError(f"Expected TRS on {node['name']}")
    x, y, z, w = node.get("rotation", (0, 0, 0, 1))
    sx, sy, sz = node.get("scale", (1, 1, 1))
    tx, ty, tz = node.get("translation", (0, 0, 0))
    return (
        ((1-2*(y*y+z*z))*sx, 2*(x*y-z*w)*sy, 2*(x*z+y*w)*sz, tx),
        (2*(x*y+z*w)*sx, (1-2*(x*x+z*z))*sy, 2*(y*z-x*w)*sz, ty),
        (2*(x*z-y*w)*sx, 2*(y*z+x*w)*sy, (1-2*(x*x+y*y))*sz, tz),
    )


def combine(parent, child):
    return tuple(tuple(sum(row[k] * child[k][j] for k in range(3)) + (row[3] if j == 3 else 0)
                       for j in range(4)) for row in parent)


def channel_at(track, time):
    times, values, quaternion = track
    i = bisect_right(times, time)
    if i == 0 or i == len(times):
        return values[0 if i == 0 else -1]
    t = (time - times[i-1]) / (times[i] - times[i-1])
    a, b = values[i-1], values[i]
    if quaternion and sum(x*y for x, y in zip(a, b)) < 0:
        b = tuple(-x for x in b)
    result = tuple(x+(y-x)*t for x, y in zip(a, b))
    return tuple(x/math.hypot(*result) for x in result) if quaternion else result


def bake_monster(asset, equipment):
    path = SOURCE / asset["file"]
    doc, binary, sha = read_glb(path)
    nodes = doc["nodes"]
    (root,) = doc["scenes"][doc["scene"]]["nodes"]
    if sha != asset["sha256"] or nodes[root]["name"] != asset["root_node"]:
        raise ValueError(f"Catalog differs for {path}")
    mesh_indices = [i for i, node in enumerate(nodes) if "mesh" in node]
    records = {part["node"]: part for part in asset["parts"]}
    packed = bytearray()
    translucent = False
    for slot, i in enumerate(mesh_indices):
        node = nodes[i]
        mesh = doc["meshes"][node["mesh"]]
        part = records.pop(node["name"])
        start = len(packed)
        if mesh["name"] != part["mesh"]:
            raise ValueError(f"Mesh differs for {node['name']}")
        for primitive in mesh["primitives"]:
            material = doc["materials"][primitive["material"]]
            pbr = material.get("pbrMetallicRoughness", {})
            if "baseColorTexture" in pbr or primitive.get("mode", 4) != 4:
                raise ValueError(f"Expected colored triangles on {node['name']}")
            base = pbr.get("baseColorFactor", (1, 1, 1, 1))
            translucent |= base[3] < 1
            points = read_accessor(doc, binary, primitive["attributes"]["POSITION"], "VEC3")
            indices = [v for v, in read_accessor(doc, binary, primitive["indices"], "SCALAR")]
            if len(indices) % 3:
                raise ValueError(f"Partial triangle in {node['name']}")
            for first in range(0, len(indices), 3):
                triangle = [points[k] for k in indices[first:first+3]]
                color = face_color(base, triangle)
                for point in triangle:
                    packed.extend(VERTEX.pack(*point, *color, 0, 0, 0, slot, 0, 0, 0))
        if len(packed)-start != part["triangles"] * 3 * VERTEX.size:
            raise ValueError(f"Triangle count differs for {node['name']}")
    if records or len(packed) != asset["triangle_count"] * 3 * VERTEX.size:
        raise ValueError(f"Catalog parts differ for {path}")
    for key in EQUIPMENT.get(asset["id"], []):
        merged_triangles = sum(part["triangles"] for part in asset["parts"] if f"__{key}__" in part["node"])
        if merged_triangles != equipment[key]["triangle_count"]:
            raise ValueError(f"Mounted equipment differs for {key} on {path}")

    authored = {clip["name"]: clip for clip in doc["animations"]}
    clip_names = ["Idle", "Move"] + [name for name in asset["animations"] if name not in ("Idle", "Move")]
    clips = {}
    poses = bytearray()
    frames_so_far = 0
    for name in clip_names:
        clip = authored[name]
        tracks = {}
        for channel in clip["channels"]:
            sampler = clip["samplers"][channel["sampler"]]
            target = channel["target"]
            kind = target["path"]
            if kind not in ("translation", "rotation", "scale") or sampler.get("interpolation", "LINEAR") != "LINEAR":
                raise ValueError(f"Unsupported channel in {path}: {name}")
            times = [v for v, in read_accessor(doc, binary, sampler["input"], "SCALAR")]
            values = read_accessor(doc, binary, sampler["output"], "VEC4" if kind == "rotation" else "VEC3")
            if len(times) != len(values) or any(a >= b for a, b in zip(times, times[1:])):
                raise ValueError(f"Invalid keys in {path}: {name}")
            tracks.setdefault(target["node"], {})[kind] = (times, values, kind == "rotation")
        duration = max(track[0][-1] for entry in tracks.values() for track in entry.values())
        intervals = max(1, round(duration * POSE_RATE))
        clips[name] = (frames_so_far, intervals + 1, duration)
        frames_so_far += intervals + 1
        for frame in range(intervals + 1):
            time = frame * duration / intervals
            transforms = {}

            def visit(index, parent):
                node = nodes[index]
                overrides = {key: channel_at(track, time) for key, track in tracks.get(index, {}).items()}
                local = node_matrix({**node, **overrides})
                world = combine(parent, local) if parent else local
                transforms[index] = world
                for child in node.get("children", []):
                    visit(child, world)

            visit(root, None)
            for i in mesh_indices:
                rows = [v for row in transforms[i] for v in row]
                if not all(math.isfinite(v) and abs(v) <= 16 for v in rows):
                    raise ValueError(f"Invalid pose in {path}")
                poses.extend(struct.pack("<12f", *rows))
    if frames_so_far * len(mesh_indices) * 3 > 65536:
        raise ValueError(f"Pose buffer exceeds the GL 3.3 minimum on {path}")
    blob = struct.pack("<4sIII", b"LMV1", len(packed)//VERTEX.size, len(mesh_indices), frames_so_far) + packed + poses
    return blob, clips, translucent


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--check", action="store_true")
    args = parser.parse_args()
    catalog_bytes = (SOURCE / "catalog.json").read_bytes()
    catalog = json.loads(catalog_bytes)
    version = catalog["schema_version"]
    props = [a for a in catalog["assets"] if a["group"] == "props"]
    monsters = [a for a in catalog["assets"] if a["group"] == "monsters"]
    equipment = {a["id"]: a for a in catalog["assets"] if a["group"] == "equipment"}
    texture_by_id = {item["id"]: item for item in catalog["textures"]}
    if set(texture_by_id) != set(GROUND_LAYERS):
        raise ValueError("Texture layer IDs differ from the terrain shader")
    textures = [texture_by_id[key] for key in GROUND_LAYERS]
    outputs = {}
    report = {"schema_version": version, "catalog_sha256": digest(catalog_bytes), "files": {}, "sources": {}}
    geometry = bytearray(struct.pack("<4sI", b"LBV1", len(props)))
    for i, asset in enumerate(props):
        faces, _ = bake_prop({**asset, "triangles": asset["triangle_count"]}, source=SOURCE)
        geometry.extend(struct.pack("<II", FIRST_PROP+i, asset["triangle_count"]) + faces)
    outputs[RUNTIME / "geometry.pack"] = bytes(geometry)

    header = ["// Generated by Tools/Blender/prepare_labyrinth_models.py.", "#pragma once", "", "namespace LabyrinthModels", "{",
              f"inline constexpr unsigned FirstProp = {FIRST_PROP};",
              f"inline constexpr unsigned PropCount = {len(props)};", "enum class Prop : unsigned", "{"]
    header += [f"    {a['id']} = {FIRST_PROP+i}," for i, a in enumerate(props)]
    header += ["};", "enum class Monster : unsigned", "{"] + [f"    {a['id']}," for a in monsters] + ["    Count", "};",
        "struct Clip { unsigned first, count; float seconds; };",
        "struct MonsterModel { const wchar_t *file, *name; Clip idle, move, attack, alternate; bool transparent; };",
        "inline constexpr MonsterModel Monsters[] =", "{"]
    for asset in monsters:
        raw, clips, transparent = bake_monster(asset, equipment)
        key = asset["id"]
        outputs[RUNTIME / f"{key}.mesh"] = raw
        info = [f"{{{first}, {count}, {seconds:.6f}f}}" for first, count, seconds in clips.values()]
        if len(info) == 3:
            info.append("{}")
        header.append(f'    {{L"{key}.mesh", L{json.dumps(asset["label_ko"], ensure_ascii=False)}, ' +
                      ", ".join(info) + f", {str(transparent).lower()}}},")
    header += ["};", "enum class Texture : unsigned", "{"]
    header += [f"    {a['id']}," for a in textures]
    header += ["    Count", "};", "struct GroundTexture { const wchar_t *path; float repeatX, repeatZ; };",
               "inline constexpr GroundTexture Textures[] =", "{"]
    for item in textures:
        path = SOURCE / item["file"]
        contents = path.read_bytes()
        if contents[:8] != b"\x89PNG\r\n\x1a\n" or struct.unpack_from(">II", contents, 16) != (512, 512):
            raise ValueError(f"Expected a 512 square PNG: {path}")
        x, z = item["repeat_m"]
        header.append(f'    {{L"Assets/Labyrinth/v001/{item["file"]}", {x:.1f}f, {z:.1f}f}},')
        report["sources"][item["file"]] = digest(contents)
    (audio,) = catalog["audio"]
    with wave.open(str(SOURCE / audio["file"])) as wav:
        if (wav.getnchannels(), wav.getsampwidth(), wav.getframerate()) != (1, 2, audio["sample_rate_hz"]):
            raise ValueError("Unexpected banshee WAV format")
    report["sources"][audio["file"]] = digest((SOURCE / audio["file"]).read_bytes())
    header += ["};", f'inline constexpr const wchar_t *BansheeWail = L"Assets/Labyrinth/v001/{audio["file"]}";', "}", ""]
    for item in catalog["assets"]:
        sha = digest((SOURCE / item["file"]).read_bytes())
        if sha != item["sha256"]:
            raise ValueError(f"Source hash differs for {item['file']}")
        report["sources"][item["file"]] = sha
    report["files"] = {path.name: digest(data) for path, data in outputs.items()}
    report["mounted_equipment"] = EQUIPMENT
    outputs[RUNTIME / "manifest.json"] = (json.dumps(report, indent=2) + "\n").encode()
    outputs[ROOT / "SimpleGame/LabyrinthModels.generated.h"] = "\n".join(header).encode()
    for path, data in outputs.items():
        if args.check:
            actual = path.read_bytes()
            if path.suffix in (".h", ".json"):
                actual = actual.replace(b"\r\n", b"\n")
            if actual != data:
                raise SystemExit(f"Outdated: {path.relative_to(ROOT)}")
        else:
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_bytes(data)
    print(f"{len(props)} prop meshes, {len(monsters)} animated monsters, {len(equipment)} mounted equipment meshes, "
          f"{len(catalog['textures'])} textures and one WAV validated")


if __name__ == "__main__":
    main()
