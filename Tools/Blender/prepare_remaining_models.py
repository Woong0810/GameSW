"""Bake the supplemental city and cave GLBs for the shared geometry loader."""
import argparse
import hashlib
import json
import math
import struct

from prepare_combat_models import add, face_color, read_accessor, read_glb
from prepare_rafdonia_models import FACE, ROOT

SOURCE = ROOT / "Assets/Modeling/remaining_lowpoly/v001"
ESSENCE_TRAP_SOURCE = ROOT / "Assets/Modeling/essence_trap/v001"
RUNTIME = ROOT / "SimpleGame/Assets/Remaining/v001"
HEADER = ROOT / "SimpleGame/RemainingModels.generated.h"
FIRST_ID = 1000
SURFACES = {"city_road_repeat", "city_sidewalk_repeat", "city_crossing_paving",
            "city_plaza_tile", "cave_floor_repeat", "cave_wall_repeat"}


def bake(asset, triggered=False, source=SOURCE):
    doc, binary, digest = read_glb(source / asset["file"])
    if digest != asset["sha256"]:
        raise ValueError(f"Source hash differs for {asset['file']}")
    (root,) = doc["scenes"][doc["scene"]]["nodes"]
    if doc["nodes"][root]["name"] != asset["root_node"]:
        raise ValueError(f"Unexpected GLB root for {asset['file']}")
    parts = {part["node"]: part for part in asset["parts"]}
    result = bytearray()
    samples = []

    def visit(index, parent_transform):
        node = doc["nodes"][index]
        if "matrix" in node:
            raise ValueError(f"Unsupported transform on {node['name']}")
        origin = node.get("translation", (0, 0, 0))
        sx, sy, sz = node.get("scale", (1, 1, 1))
        qx, qy, qz, qw = node.get("rotation", (0, 0, 0, 1))
        if triggered and "jaw_rotation_z_deg" in asset["states"]["triggered"]:
            state = asset["states"]["triggered"]
            for pivot, degrees in zip(state["order"], state["jaw_rotation_z_deg"]):
                if node["name"] == asset["anchors"][pivot]["node"]:
                    if (qx, qy, qz, qw) != (0, 0, 0, 1):
                        raise ValueError("Expected identity on the essence trap jaw pivot")
                    radians = math.radians(degrees) * .5
                    qz, qw = math.sin(radians), math.cos(radians)

        def transform(point):
            x, y, z = point[0] * sx, point[1] * sy, point[2] * sz
            # Apply the GLB node's quaternion before translation and the parent transform.
            tx, ty, tz = 2*(qy*z - qz*y), 2*(qz*x - qx*z), 2*(qx*y - qy*x)
            return parent_transform(add(origin, (x + qw*tx + qy*tz - qz*ty,
                                                 y + qw*ty + qz*tx - qx*tz,
                                                 z + qw*tz + qx*ty - qy*tx)))
        if "mesh" in node:
            part = parts.pop(node["name"])
            mesh = doc["meshes"][node["mesh"]]
            if part["mesh"] != mesh["name"]:
                raise ValueError(f"Catalog mesh differs for {node['name']}")
            angle = 0
            if triggered and "state_followers" in asset:
                key = node["name"].split("__", 1)[1]
                jaw = asset["state_followers"].get(key, key)
                angle = math.radians(asset["states"]["triggered"].get(jaw, 0))
            sine, cosine = math.sin(angle), math.cos(angle)
            effect = part.get("effect_role", "")
            start = len(result)
            for primitive in mesh["primitives"]:
                if primitive.get("mode", 4) != 4:
                    raise ValueError(f"Expected triangles on {node['name']}")
                material = doc["materials"][primitive["material"]]
                pbr = material.get("pbrMetallicRoughness", {})
                base = pbr.get("baseColorFactor", (1, 1, 1, 1))
                emission = material.get("emissiveFactor", (0, 0, 0))
                if "baseColorTexture" in pbr:
                    raise ValueError(f"Unexpected texture on {node['name']}")
                alpha = base[3]
                if effect in ("transparent_portal", "translucent_tail", "water_ripples") and alpha == 1:
                    alpha = {"transparent_portal": .42, "translucent_tail": .56, "water_ripples": .60}[effect]
                glow = any(emission) or effect.startswith("emissive") or effect == "faint_emissive_points"
                rgb = tuple(max(a, b) for a, b in zip(base[:3], emission))
                points = read_accessor(doc, binary, primitive["attributes"]["POSITION"], "VEC3")
                points = [transform((x*cosine - y*sine, x*sine + y*cosine, z)) for x, y, z in points]
                indices = [value for value, in read_accessor(doc, binary, primitive["indices"], "SCALAR")]
                if len(indices) % 3:
                    raise ValueError(f"Partial triangle on {node['name']}")
                for i in range(0, len(indices), 3):
                    triangle = [points[j] for j in indices[i:i+3]]
                    color = face_color((*rgb, alpha), triangle)
                    if glow:
                        color = (*[min(1, c * 1.16) for c in color[:3]], alpha)
                    values = [v for point in triangle for v in point]
                    if not all(math.isfinite(v) and abs(v) < 200 for v in values) or not all(0 <= c <= 1 for c in color):
                        raise ValueError(f"Invalid packed face on {node['name']}")
                    result.extend(FACE.pack(*values, *color, int(glow)))
                    if asset["id"] in SURFACES:
                        samples.append(color[:3])
            if (len(result) - start) // FACE.size != part["triangles"]:
                raise ValueError(f"Triangle count differs on {node['name']}")
        for child in node.get("children", ()):
            visit(child, transform)

    visit(root, lambda p: p)
    if parts or len(result) != asset["triangles"] * FACE.size:
        raise ValueError(f"Incomplete geometry for {asset['file']}")
    return result, samples


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--check", action="store_true")
    args = parser.parse_args()
    catalog = (SOURCE / "catalog.json").read_bytes()
    assets = [asset for asset in json.loads(catalog)["assets"] if asset["status"] in ("new", "adapted")]
    trap = next(asset for asset in assets if asset["id"] == "cave_goblin_trap")
    essence_catalog = (ESSENCE_TRAP_SOURCE / "catalog.json").read_bytes()
    essence_trap = json.loads(essence_catalog)
    names, records, blobs, palettes = [], [], [], {}
    builds = [(asset, False, SOURCE) for asset in assets] + [(trap, True, SOURCE)]
    builds += [(essence_trap, triggered, ESSENCE_TRAP_SOURCE) for triggered in (False, True)]
    for i, (asset, triggered, source) in enumerate(builds):
        name = asset["id"] + ("_triggered" if triggered else "")
        identifier = FIRST_ID + i
        geometry, samples = bake(asset, triggered, source)
        names.append(f"    {name} = {identifier},")
        filename = asset["file"] if source == SOURCE else "../../essence_trap/v001/" + asset["file"]
        records.append({"id": identifier, "key": name, "source": filename, "sha256": asset["sha256"],
                        "triangles": asset["triangles"], "representation": "surface palette" if samples else "mesh"})
        if samples:
            samples.sort(key=lambda c: sum(c))
            palettes[name] = [samples[round((len(samples)-1) * q)] for q in (.12, .25, .40, .55, .70, .84, .95, .98)]
        else:
            blobs.append(struct.pack("<II", identifier, asset["triangles"]) + geometry)

    pack = struct.pack("<4sI", b"RMV1", len(blobs)) + b"".join(blobs)
    header = ["// Generated by Tools/Blender/prepare_remaining_models.py.", "#pragma once", "",
              "namespace RemainingModels", "{", f"inline constexpr unsigned FirstId = {FIRST_ID};",
              f"inline constexpr unsigned Count = {len(names)};", "enum class Asset : unsigned", "{", "    None = 0,"]
    header += names + ["};", "struct SurfacePalette", "{", "    Asset asset;", "    float colors[8][3];", "};",
                       "inline constexpr SurfacePalette Surfaces[] =", "{"]
    for name, colors in palettes.items():
        rows = ["{" + ", ".join(f"{c:.7f}f" for c in row) + "}" for row in colors]
        header += [f"    {{Asset::{name}, {{", "        " + ", ".join(rows[:4]) + ",",
                   "        " + ", ".join(rows[4:]) + "}},"]
    header += ["};", "}", ""]
    manifest = {"version": 1, "catalog_sha256": hashlib.sha256(catalog).hexdigest(),
                "essence_trap_catalog_sha256": hashlib.sha256(essence_catalog).hexdigest(),
                "pack_sha256": hashlib.sha256(pack).hexdigest(), "assets": records}
    outputs = {HEADER: "\n".join(header).encode(), RUNTIME / "geometry.pack": pack,
               RUNTIME / "manifest.json": (json.dumps(manifest, indent=2) + "\n").encode()}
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
    print(f"{len(assets) + 1} source GLBs, {len(blobs)} runtime meshes, {len(palettes)} surface palettes")


if __name__ == "__main__":
    main()
