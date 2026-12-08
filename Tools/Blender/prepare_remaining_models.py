"""Bake the supplemental city and cave GLBs for the shared geometry loader."""
import argparse
import hashlib
import json
import math
import struct
import zlib
from functools import lru_cache

from prepare_combat_models import add, face_color, read_accessor, read_glb
from prepare_rafdonia_models import FACE, ROOT, part_id

SOURCE = ROOT / "Assets/Modeling/remaining_lowpoly/v001"
ESSENCE_TRAP_SOURCE = ROOT / "Assets/Modeling/essence_trap/v001"
DISTRICT_SOURCE = ROOT / "Assets/Modeling/rafdonia_districts_1_6/v001"
RUNTIME = ROOT / "SimpleGame/Assets/Remaining/v001"
HEADER = ROOT / "SimpleGame/RemainingModels.generated.h"
DISTRICT_HEADER = ROOT / "SimpleGame/DistrictLandmarks.generated.h"
FIRST_ID = 1000
SURFACES = {"city_road_repeat", "city_sidewalk_repeat", "city_crossing_paving",
            "city_plaza_tile", "cave_floor_repeat", "cave_wall_repeat"}


@lru_cache(maxsize=12)
def district_texture(data):
    """Read the package's non-interlaced 8-bit RGB(A) textures for face-color baking."""
    if data[:8] != b"\x89PNG\r\n\x1a\n":
        raise ValueError("Expected a PNG for a district material")
    width, height, depth, color, compression, filtering, interlace = struct.unpack_from(">IIBBBBB", data, 16)
    if depth != 8 or color not in (2, 6) or compression or filtering or interlace:
        raise ValueError("District texture requires 8-bit non-interlaced RGB(A)")
    channels = 4 if color == 6 else 3
    stride = width * channels
    compressed = bytearray()
    offset = 8
    while offset < len(data):
        size, kind = struct.unpack_from(">I4s", data, offset)
        if kind == b"IDAT":
            compressed.extend(data[offset+8:offset+8+size])
        offset += size + 12
    raw = zlib.decompress(compressed)
    if len(raw) != height * (stride+1):
        raise ValueError("Invalid district texture dimensions")
    pixels = bytearray(height*stride)
    for y in range(height):
        start = y*stride
        mode = raw[start+y]
        if mode > 4:
            raise ValueError("Unknown district PNG filter")
        for x in range(stride):
            left = pixels[start+x-channels] if x >= channels else 0
            up = pixels[start+x-stride] if y else 0
            corner = pixels[start+x-stride-channels] if y and x >= channels else 0
            if mode == 4:
                a, b, c = abs(up-corner), abs(left-corner), abs(left+up-2*corner)
                prediction = left if a <= b and a <= c else up if b <= c else corner
            else:
                prediction = (0, left, up, (left+up)//2)[mode]
            pixels[start+x] = (raw[start+y+1+x]+prediction) & 255
    return width, height, channels, pixels


def texture_face(texture, image, indices):
    width, height, channels, pixels = image
    a, b, c = (texture[i] for i in indices)
    samples = []
    for u, v in ((1/3, 1/3), (.6, .2), (.2, .6), (.2, .2)):
        x, y = (a[i]*(1-u-v) + b[i]*u + c[i]*v for i in range(2))
        offset = (int(y % 1 * height)*width + int(x % 1 * width))*channels
        samples.append(tuple(pixels[offset+i] / 255 for i in range(channels)))
    rgb = [sum((v[i]/12.92 if v[i] <= .04045 else ((v[i]+.055)/1.055)**2.4) for v in samples)/len(samples)
           for i in range(3)]
    return (*rgb, sum(v[3] for v in samples)/len(samples) if channels == 4 else 1)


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
                uv = image = None
                if "baseColorTexture" in pbr:
                    if source != DISTRICT_SOURCE:
                        raise ValueError(f"Unexpected texture on {node['name']}")
                    gltf_texture = doc["textures"][pbr["baseColorTexture"]["index"]]
                    embedded = doc["images"][gltf_texture["source"]]
                    view = doc["bufferViews"][embedded["bufferView"]]
                    image_start = view.get("byteOffset", 0)
                    image = district_texture(bytes(binary[image_start:image_start+view["byteLength"]]))
                    uv = read_accessor(doc, binary, primitive["attributes"]["TEXCOORD_0"], "VEC2")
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
                    corners = indices[i:i+3]
                    triangle = [points[j] for j in corners]
                    if image is None:
                        color = face_color((*rgb, alpha), triangle)
                    else:
                        texel = texture_face(uv, image, corners)
                        color = face_color(tuple(a*b for a,b in zip((*rgb,alpha),texel)), triangle)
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


def district_records(catalog):
    scenes = {scene["id"]: scene["instances"] for scene in catalog["assemblies"][:4]}
    keys = {item["asset_id"] for scene in scenes.values() for item in scene}
    # Keep the animation-ready source assets intact. Runtime placements bake the default pose.
    keys.update(item["id"] for item in catalog["assets"] if item["file"].startswith("npc/"))
    records = []
    for asset in catalog["assets"]:
        if asset["id"] not in keys:
            continue
        records.append(dict(asset, parts=asset["nodes"]))
    return scenes, records


def district_header(scenes, district_assets, remaining_assets, catalog, district_first_id):
    lines = ["// Generated by Tools/Blender/prepare_remaining_models.py.", "#pragma once", "",
             "namespace DistrictLandmarks", "{", "using Asset = RemainingModels::Asset;",
             "using Environment = RafdoniaModels::Environment;", "struct Piece", "{",
             "    Asset asset;", "    Environment environment;", "    BuildingVector position, scale;",
             "    float angle;", "};"]
    district_keys = {a["id"] for a in district_assets}
    environment_path = ROOT / "Assets/Modeling/rafdonia_lowpoly/v003/environment_catalog.json"
    environment = {a["key"] for a in json.loads(environment_path.read_bytes())["assets"]}
    supplements = {a["id"] for a in remaining_assets}

    def floats(values):
        return "{" + ", ".join(f"{v:.6f}f" for v in values) + "}"

    names = ("Palace", "Boulevard", "Irrigation", "Resort")
    for name, pieces in zip(names, scenes.values(), strict=True):
        lines += [f"inline constexpr Piece {name}[] =", "{"]
        for piece in pieces:
            key = piece["asset_id"]
            position = piece["position_m_gltf_xyz"]
            if (key in district_keys) or (key in supplements):
                asset, prop = key, "None"
            else:
                asset, prop = "None", key.removesuffix("_Carnon")
                if prop not in environment:
                    raise ValueError(f"Missing reused district asset {key}")
            # GLB positive-Y yaw rotates toward +X; the city placement angle uses the opposite sign.
            angle = -math.radians(piece["yaw_deg_about_positive_y"])
            lines.append(f"    {{Asset::{asset}, Environment::{prop}, {floats(position)}, "
                         f"{floats(piece['scale_gltf_xyz'])}, {angle:.7f}f}},")
        lines += ["};"]
    part_path = ROOT / "Assets/Modeling/rafdonia_lowpoly/v003/part_catalog.json"
    slots = json.loads(part_path.read_bytes())["slot_indices"]
    district_ids = {asset["id"]: district_first_id + i for i, asset in enumerate(district_assets)}
    lines += ["struct NpcRecipe", "{", "    int ancestry, gender;", "    unsigned parts[11];",
              "    BuildingVector scale;", "};", "inline constexpr NpcRecipe Npcs[] =", "{"]
    for npc in catalog["npc_examples"]:
        female = int(npc["gender"] == "female")
        parts = []
        for slot in sorted(slots, key=slots.get):
            key = npc["slot_asset_ids"].get(slot, "")
            index = npc["indices"][slot]
            parts.append(district_ids[key] if key in district_ids else
                         part_id(slots[slot], index, female if slot in ("upper", "lower") else 0) if index else 0)
        parts.extend(district_ids[layer["asset"]] for layer in npc["layer_accessory"])
        parts.extend([0] * (11-len(parts)))
        x, y, z = npc["scale_blender_xyz"]
        if len(parts) != 11:
            raise ValueError(f"Unexpected district NPC part count: {npc['id']}")
        lines.append(f"    {{{npc['appearance_index']}, {female}, {{{', '.join(map(str, parts))}}}, {floats((x,z,y))}}},")
    lines += ["};"]
    return ("\n".join(lines + ["}", ""])).encode()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--check", action="store_true")
    args = parser.parse_args()
    catalog = (SOURCE / "catalog.json").read_bytes()
    assets = [asset for asset in json.loads(catalog)["assets"] if asset["status"] in ("new", "adapted")]
    trap = next(asset for asset in assets if asset["id"] == "cave_goblin_trap")
    essence_catalog = (ESSENCE_TRAP_SOURCE / "catalog.json").read_bytes()
    essence_trap = json.loads(essence_catalog)
    city_catalog = (DISTRICT_SOURCE / "catalog.json").read_bytes()
    city_data = json.loads(city_catalog)
    scenes, city_assets = district_records(city_data)
    names, records, blobs, palettes = [], [], [], {}
    builds = [(asset, False, SOURCE) for asset in assets] + [(trap, True, SOURCE)]
    builds += [(essence_trap, triggered, ESSENCE_TRAP_SOURCE) for triggered in (False, True)]
    district_first_id = FIRST_ID + len(builds)
    builds += [(asset, False, DISTRICT_SOURCE) for asset in city_assets]
    for i, (asset, triggered, source) in enumerate(builds):
        name = asset["id"] + ("_triggered" if triggered else "")
        identifier = FIRST_ID + i
        geometry, samples = bake(asset, triggered, source)
        names.append(f"    {name} = {identifier},")
        filename = asset["file"] if source == SOURCE else "../../" + source.parent.name + "/v001/" + asset["file"]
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
                "district_catalog_sha256": hashlib.sha256(city_catalog).hexdigest(),
                "pack_sha256": hashlib.sha256(pack).hexdigest(), "assets": records}
    outputs = {HEADER: "\n".join(header).encode(), RUNTIME / "geometry.pack": pack,
               DISTRICT_HEADER: district_header(scenes, city_assets, assets, city_data, district_first_id),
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
    print(f"{len(assets) + 1 + len(city_assets)} source GLBs, {len(blobs)} runtime meshes, {len(palettes)} surface palettes")


if __name__ == "__main__":
    main()
