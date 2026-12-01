"""Bake Rafdonia v003 GLBs and NPC recipes into the prototype's static geometry pack."""
import argparse
import hashlib
import json
import math
import struct
from pathlib import Path

from prepare_combat_models import add, face_color, read_accessor, read_glb

ROOT = Path(__file__).resolve().parents[2]
SOURCE = ROOT / "Assets/Modeling/rafdonia_lowpoly/v003"
RUNTIME = ROOT / "SimpleGame/Assets/Rafdonia/v003"
TABLE = ROOT / "SimpleGame/RafdoniaModels.generated.h"
FACE = struct.Struct("<13fI")
PALETTE = {"MAT_cloth": 1, "MAT_cloth_alt": 2, "MAT_hair": 3, "MAT_skin_ref": 4}


def load(name):
    return json.loads((SOURCE / name).read_text(encoding="utf-8-sig"))


def part_id(slot, index, female):
    return 100 + slot * 80 + index * 2 + female


def read_morph(doc, binary, index):
    accessor = doc["accessors"][index]
    sparse = accessor.get("sparse")
    if not sparse:
        return read_accessor(doc, binary, index, "VEC3")
    if accessor.get("bufferView") is not None or (accessor["type"], accessor["componentType"]) != ("VEC3", 5126):
        raise ValueError("Expected a sparse float morph with a zero base")

    def rows(info, layout):
        view = doc["bufferViews"][info["bufferView"]]
        offset = info.get("byteOffset", 0)
        start = view.get("byteOffset", 0) + offset
        size = sparse["count"] * layout.size
        if view["buffer"] != 0 or min(offset, start) < 0 or offset + size > view["byteLength"] or start + size > len(binary):
            raise ValueError("Sparse morph exceeds its buffer view")
        return list(layout.iter_unpack(binary[start:start+size]))

    indices = rows(sparse["indices"], struct.Struct({5121: "<B", 5123: "<H", 5125: "<I"}[sparse["indices"]["componentType"]]))
    vectors = rows(sparse["values"], struct.Struct("<3f"))
    delta = [(0, 0, 0)] * accessor["count"]
    previous = -1
    for (i,), v in zip(indices, vectors):
        if not previous < i < len(delta):
            raise ValueError("Invalid sparse morph index")
        delta[i], previous = v, i
    return delta


def bake(record, female=False, recolor=False):
    doc, binary, source_hash = read_glb(SOURCE / record["file"])
    (root,) = doc["scenes"][doc["scene"]]["nodes"]
    output = bytearray()

    def visit(index, offset):
        node = doc["nodes"][index]
        if {"matrix", "rotation", "scale"} & node.keys():
            raise ValueError(f"Unsupported transform on {node['name']}")
        offset = add(offset, node.get("translation", (0, 0, 0)))
        if "mesh" in node:
            mesh = doc["meshes"][node["mesh"]]
            if mesh["name"] != record["mesh_name"]:
                raise ValueError(f"Catalog and GLB names differ in {record['file']}")
            for primitive in mesh["primitives"]:
                if primitive.get("mode", 4) != 4:
                    raise ValueError("Expected triangles")
                material = doc["materials"][primitive["material"]]
                params = material["pbrMetallicRoughness"]
                base = params.get("baseColorFactor", (1, 1, 1, 1))
                if ("baseColorTexture" in params or material.get("alphaMode", "OPAQUE") != "OPAQUE" or base[3] != 1 or
                        not all(0 <= channel <= 1 for channel in base)):
                    raise ValueError(f"Unsupported material {material['name']}")
                slot = PALETTE.get(material["name"], 0) if recolor else 0
                points = read_accessor(doc, binary, primitive["attributes"]["POSITION"], "VEC3")
                if female and primitive.get("targets"):
                    names = mesh["extras"]["targetNames"]
                    delta = read_morph(doc, binary, primitive["targets"][names.index("BodyFit_F")]["POSITION"])
                    if len(points) != len(delta):
                        raise ValueError("Mismatched morph targets")
                    points = [add(p, d) for p, d in zip(points, delta)]
                points = [add(p, offset) for p in points]
                indices = [value for value, in read_accessor(doc, binary, primitive["indices"], "SCALAR")]
                if len(indices) % 3:
                    raise ValueError("Partial triangle")
                for start in range(0, len(indices), 3):
                    triangle = [points[i] for i in indices[start:start+3]]
                    values = [v for point in triangle for v in point]
                    if not all(math.isfinite(v) and abs(v) < 200 for v in values):
                        raise ValueError(f"Invalid vertex in {record['file']}")
                    # Palette-tagged triangles retain the baked luminance of a white surface.
                    color = face_color((1, 1, 1, 1) if slot else base, triangle)
                    output.extend(FACE.pack(*values, *color, slot))
        for child in node.get("children", ()):
            visit(child, offset)

    visit(root, (0, 0, 0))
    if len(output) != record["triangles"] * FACE.size:
        raise ValueError(f"Triangle count mismatch in {record['file']}")
    return output, source_hash


def number(value):
    return f"{float(value):.7f}f"


def color(values):
    return "{" + ", ".join(map(number, values)) + "}"


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--check", action="store_true")
    args = parser.parse_args()
    env = load("environment_catalog.json")["assets"]
    catalog = load("part_catalog.json")
    recipe_book = load("npc_examples.json")
    recipes = recipe_book["examples"]
    slots = sorted(catalog["slot_indices"], key=catalog["slot_indices"].get)
    records, blobs = [], []

    def append(id, record, female=False, npc=False):
        geometry, source_hash = bake(record, female, npc)
        records.append({"id": id, "source": record["file"], "sha256": source_hash, "triangles": record["triangles"]})
        blobs.append(struct.pack("<II", id, record["triangles"]) + geometry)

    for record in env:
        append(record["index"], record)
    for record in catalog["parts"]:
        slot, index = record["slot_index"], record["index"]
        append(part_id(slot, index, 0), record, npc=True)
        if record["slot"] in ("upper", "lower"):
            append(part_id(slot, index, 1), record, female=True, npc=True)
    ids = {r["id"] for r in records}
    assert len(ids) == len(records)
    pack = struct.pack("<4sI", b"RFV1", len(blobs)) + b"".join(blobs)
    lines = ["// Generated by Tools/Blender/prepare_rafdonia_models.py.",
             "#pragma once", "", "namespace RafdoniaModels", "{",
             "enum class Environment : unsigned", "{", "    None = 0,"]
    lines += [f'    {e["key"]} = {e["index"]},' for e in env]
    legacy = {"Guard": -2, "Coachman": -3, "TicketClerk": -4, "Exchanger": -5, "Passerby": -1}
    lines += [f"    Count = {len(env)+1}", "};", "enum class LegacyNpc : int", "{"]
    lines += [f"    {name} = {value}," for name, value in legacy.items() if name != "Passerby"]
    lines += ["};",
              "struct Recipe", "{",
              "    int ancestry, gender, occupation, palette, skin;",
              "    unsigned parts[9];",
              "    float scale[3]; // GLB axes, metres",
              "};", "inline constexpr Recipe Recipes[] = {"]
    for r in recipes:
        sex = r["gender_index"]
        if r["parts"]["headwear"] in (1, 2) and r["parts"]["hair"]:
            raise ValueError("Helmet conflicts with hair")
        parts = [part_id(i, r["parts"][slot], sex if slot in ("upper", "lower") else 0)
                 if r["parts"][slot] else 0 for i, slot in enumerate(slots)]
        if not set(parts) <= ids | {0}:
            raise ValueError(f"Recipe refers to a missing NPC part: {r['npc_id']}")
        x, y, z = r["scale_xyz"]
        job = legacy.get(r["occupation_key"], r["engine_occupation_value"])
        if job is None:
            raise ValueError(f"Unknown occupation {r['occupation_key']}")
        lines.append(f'    {{{r["appearance_index"]}, {sex}, {job}, {r["palette_index"]}, {r["skin_palette_index"]}, '
                     + "{" + ", ".join(map(str, parts)) + "}, " + color((x, z, y)) + "},")
    lines += ["};", "inline constexpr float Palettes[][3][3] = {"]
    for p in catalog["palette_rules"]["palettes"]:
        lines.append("    {" + ", ".join(color(p[k]) for k in ("cloth", "cloth_alt", "hair")) + "},")
    lines += ["};", "inline constexpr float Skin[][3] = {"]
    lines += ["    " + color(p["base"]) + "," for p in catalog["palette_rules"]["skin_palettes"]]
    lines += ["};", "}", ""]
    manifest = {"version": 1, "pack_sha256": hashlib.sha256(pack).hexdigest(),
                "catalog_sha256": {name: hashlib.sha256((SOURCE / name).read_text(encoding="utf-8-sig").encode()).hexdigest()
                                   for name in ("part_catalog.json", "npc_examples.json", "environment_catalog.json")},
                "assets": records}
    outputs = {RUNTIME / "geometry.pack": pack, TABLE: "\n".join(lines).encode(),
               RUNTIME / "manifest.json": (json.dumps(manifest, indent=2) + "\n").encode()}
    for path, data in outputs.items():
        if args.check:
            current = path.read_bytes() if path.is_file() else b""
            if path.suffix != ".pack":
                current = current.replace(b"\r\n", b"\n")
            if current != data:
                raise SystemExit(f"Stale or missing {path}")
        else:
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_bytes(data)
    print(f"Rafdonia v003: {len(env)} environment models, {len(catalog['parts'])} NPC parts, {len(recipes)} recipes verified.")


if __name__ == "__main__":
    main()
