"""Deterministic, non-generative runtime derivatives. Never edits source PNGs.

Read catalog -> selected manifests -> exact file paths (including ../v001).
Run with --check for read-only stale/missing/source-hash verification.
Requires Pillow; no game build, game process or network use.
"""
from __future__ import annotations

import argparse
import hashlib
import io
import json
import re
from pathlib import Path

from PIL import Image, ImageOps

ROOT = Path(__file__).resolve().parents[2]
CONFIG = Path(__file__).with_name("integration.json")


def sha(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest()


def normalized_text(path: Path) -> bytes:
    return path.read_text(encoding="utf-8-sig").replace("\r\n", "\n").encode("utf-8")


def read_json(path: Path):
    return json.loads(path.read_text(encoding="utf-8-sig"))


def json_bytes(value) -> bytes:
    return (json.dumps(value, ensure_ascii=False, indent=2) + "\n").encode("utf-8")


def contained(path: Path, parent: Path) -> Path:
    path = path.resolve()
    if not path.is_relative_to(parent.resolve()):
        raise ValueError(f"Path escapes asset directory: {path}")
    return path


def resized(image: Image.Image, size: tuple[int, int]) -> Image.Image:
    # Resize premultiplied pixels, then return straight alpha for the existing WIC/GL loader.
    return image.convert("RGBa").resize(size, Image.Resampling.LANCZOS).convert("RGBA")


def align_information(image: Image.Image, size: tuple[int, int], contract: dict):
    """Calibrate generated internal lines to the real 340/14/274 and 42/6/502 regions."""
    width, height = image.size
    gray = ImageOps.grayscale(image)
    column = list(gray.crop((0, height//4, width, 3*height//4)).resize((width, 1), Image.Resampling.BOX).get_flattened_data())
    row = list(gray.crop((width//8, 0, 7*width//8, height)).resize((1, height), Image.Resampling.BOX).get_flattened_data())
    sx = max(range(int(width*.45), int(width*.65)), key=lambda x: column[x])
    sy = max(range(int(height*.045), int(height*.16)), key=lambda y: row[y])
    gutter = contract["information"]["status_and_bag_panel"][0] - contract["information"]["portrait_panel"][2]
    # Map the narrow separator itself, preserving its width instead of stretching one side over it.
    x_source = [0, max(1, sx-5), min(width-1, sx+5), width]
    y_source = [0, max(1, sy-3), min(height-1, sy+3), height]
    scale = size[0] / contract["information"]["rect"][2]
    portrait_width = contract["information"]["portrait_panel"][2]
    x_target = [0, round(portrait_width*scale), round((portrait_width+gutter)*scale), size[0]]
    y_target = [0, round(contract["information"]["header"][3]*scale),
                round(contract["information"]["portrait_panel"][1]*scale), size[1]]
    output = Image.new("RGBA", size)
    for y in range(3):
        for x in range(3):
            patch = image.crop((x_source[x], y_source[y], x_source[x+1], y_source[y+1]))
            patch = resized(patch, (x_target[x+1]-x_target[x], y_target[y+1]-y_target[y]))
            output.paste(patch, (x_target[x], y_target[y]))
    return output, {"source_x": x_source, "source_y": y_source, "target_x": x_target, "target_y": y_target}


def prepare_image(path: Path, asset: dict, pack: str, config: dict, contract: dict):
    with Image.open(path) as source:
        if source.mode != "RGBA":
            raise ValueError(f"Expected RGBA master: {path}")
        image = source.copy()
    mask = image.getchannel("A").point(lambda a: 255 if a >= config["alpha_threshold"] else 0)
    bounds = mask.getbbox()
    if not bounds:
        raise ValueError(f"Empty visible image: {path}")
    # Preserve meaningful antialiasing, discard only the negligible exterior alpha noise.
    alpha = image.getchannel("A").point(lambda a: a if a >= config["alpha_threshold"] else 0)
    image.putalpha(alpha)
    image = image.crop(bounds)
    alignment = None
    if pack == "item_icons":
        size = (config["icon_size"],) * 2
        maximum = size[0] - config["icon_padding"]*2
        factor = min(maximum/image.width, maximum/image.height)
        icon = resized(image, (max(1, round(image.width*factor)), max(1, round(image.height*factor))))
        output = Image.new("RGBA", size)
        output.paste(icon, ((size[0]-icon.width)//2, (size[1]-icon.height)//2))
    else:
        size = config["size_overrides"].get(asset["id"])
        if not size:
            match = re.fullmatch(r"(\d+)x(\d+)", asset["intended_display_size"])
            if not match:
                raise ValueError(f"Define derivative dimensions for {asset['id']}")
            size = tuple(int(n)*config["skin_scale"] for n in match.groups())
        size = tuple(size)
        if asset["id"] == "ui_inventory_window":
            output, alignment = align_information(image, size, contract)
        else:
            output = resized(image, size)
    data = io.BytesIO()
    output.save(data, format="PNG", optimize=True)
    return data.getvalue(), list(bounds), list(output.size), alignment


def generated_header(assets: list[dict], config: dict) -> bytes:
    goods, gear, slots, shops = {}, {}, {}, {}
    ids = {a["id"] for a in assets}
    for a in assets:
        binding = a.get("binding", "")
        if match := re.fullmatch(r"TownGoods::Id::(\w+)", binding):
            goods[match[1]] = a["id"]
        elif match := re.fullmatch(r"PlayerStatus::GearId::(\w+)", binding):
            gear[match[1]] = a["id"]
        elif match := re.fullmatch(r"equipment slots? ([\d,]+)(?: shared)?", binding):
            for n in match[1].split(","):
                slots[int(n)] = a["id"]
        elif match := re.fullmatch(r"ShopKind::(\w+)", binding):
            shops[match[1]] = a["id"]
        elif a["category"] in ("items", "equipment") and "MagicTorch /" not in binding:
            raise ValueError(f"Unrecognized active binding; do not add gameplay implicitly: {binding}")
    if set(slots) != set(range(12)):
        raise ValueError("Empty equipment slots must cover all 12 indices")
    goods_without_single_asset = {"MagicTorch", *config.get("goods_with_text_fallback", [])}
    for filename, enum, mappings, extra in [("TownGoods.h", "Id", goods, goods_without_single_asset),
                                           ("PlayerStats.h", "GearId", gear, set()),
                                           ("ShopKind.h", "ShopKind", shops, {"None"})]:
        source = (ROOT/"SimpleGame"/filename).read_text(encoding="utf-8-sig")
        match = re.search(r"enum class "+enum+r"\s*\{([^}]+)\}", source)
        names = set(re.findall(r"\b[A-Za-z]\w*\b", match[1])) - {"Count"}
        if names != set(mappings) | extra:
            raise ValueError(f"Manifest/code binding mismatch: {enum}: {names ^ (set(mappings)|extra)}")
    lines = ["// Generated by Tools/UiAssets/prepare.py; edit manifests/config, then regenerate.",
             "#pragma once", '#include "TownGoods.h"', '#include "PlayerStats.h"', '#include "ShopKind.h"',
             "#include <array>", "namespace UiAssets", "{", "enum class Asset", "{"]
    lines += ["    "+a["id"]+"," for a in assets] + ["    Count", "};",
              "struct Image { const wchar_t *path; float border; float sourceBorder; bool skin; };",
              "inline constexpr std::array<Image, static_cast<size_t>(Asset::Count)> Images{{"]
    for a in assets:
        border = config["nine_slice_borders"].get(a["id"], 0)
        size = a["runtime_size"]
        logical = a.get("logical_size", [size[0]/config["skin_scale"], size[1]/config["skin_scale"]])
        source_border = border * min(size[0]/logical[0], size[1]/logical[1])
        skin = "true" if a["pack"] == "ui_skin" else "false"
        lines.append(f'    {{L"Assets/UI/runtime/{a["id"]}.png", {float(border):.5f}f, {source_border:.5f}f, {skin}}},')
    lines += ["}};", "inline const Image &Get(Asset asset)", "{",
              '    static constexpr Image missing{L"", 0, 0, false};',
              "    const auto index = static_cast<size_t>(asset);",
              "    return index < Images.size() ? Images[index] : missing;", "}"]
    for function, kind, mapping in [("GoodIcon", "TownGoods::Id", goods), ("GearIcon", "PlayerStatus::GearId", gear),
                                    ("ShopIcon", "ShopKind", shops)]:
        extra = ", bool lit = false" if function == "GoodIcon" else ""
        lines += [f"inline Asset {function}({kind} id{extra})", "{", "    switch (id)", "    {"]
        if function == "GoodIcon":
            if not {"item_magic_torch_lit", "item_magic_torch_unlit"} <= ids:
                raise ValueError("Both torch states required")
            lines.append("    case TownGoods::Id::MagicTorch: return lit ? Asset::item_magic_torch_lit : Asset::item_magic_torch_unlit;")
        lines += [f"    case {kind}::{key}: return Asset::{value};" for key, value in mapping.items()]
        lines += ["    default: return Asset::Count;", "    }", "}"]
    lines += ["inline Asset EmptySlot(int slot)", "{", "    switch (slot)", "    {"]
    lines += [f"    case {slot}: return Asset::{asset};" for slot, asset in sorted(slots.items())]
    lines += ["    default: return Asset::Count;", "    }", "}", "}", ""]
    return "\n".join(lines).encode("utf-8")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--check", action="store_true", help="read-only; fail if any generated output or source snapshot is stale")
    args = parser.parse_args()
    config = read_json(CONFIG)
    source = contained(ROOT/config["source_root"], ROOT)
    runtime = contained(ROOT/config["runtime_root"], ROOT/"SimpleGame/Assets/UI")
    catalog_path = source/"catalog.json"
    catalog = read_json(catalog_path)
    packs = {pack["id"]: pack for pack in catalog["packs"]}
    contract_path = source/packs["ui_skin"]["root"]/"layout_contract.json"
    contract = read_json(contract_path)
    baseline = read_json(source/packs["ui_skin"]["layout_source_hashes"])
    for entry in baseline:
        if entry["file"] not in ("SimpleGame/InventoryUiLayout.h", "SimpleGame/TownServiceUi.h"):
            continue
        text = normalized_text(ROOT/entry["file"])
        if entry["sha256"] not in (sha(text), sha(text.replace(b"\n", b"\r\n"))):
            raise ValueError("Layout header changed since artwork contract; review/update source metadata: "+entry["file"])
    # Layout header is authoritative; never silently adopt artwork for a different layout.
    header = (ROOT/"SimpleGame/InventoryUiLayout.h").read_text(encoding="utf-8-sig")
    numbers = {k: float(v) for k,v in re.findall(r"\b(Width|Height|ServiceWidth|Gap) = ([\d.]+)", header)}
    if [numbers["Width"], numbers["Height"]] != contract["information"]["rect"][2:] or \
       numbers["ServiceWidth"] != contract["service"]["rect"][2] or numbers["Gap"] != contract["service"]["paired_gap"]:
        raise ValueError("Current layout dimensions differ from selected artwork contract")
    records, excluded, inputs, outputs = [], [], {}, {}
    inputs["Tools/UiAssets/integration.json"] = sha(normalized_text(CONFIG))
    inputs["Tools/UiAssets/prepare.py"] = sha(normalized_text(Path(__file__)))
    for path in [source/"README.md", catalog_path, contract_path,
                 source/packs["ui_skin"]["layout_source_hashes"]]:
        inputs[path.relative_to(ROOT).as_posix()] = sha(normalized_text(path))
    seen = set()
    for pack in catalog["packs"]:
        manifest_path = contained(source/pack["manifest"], source)
        manifest = read_json(manifest_path)
        inputs[manifest_path.relative_to(ROOT).as_posix()] = sha(normalized_text(manifest_path))
        readme = contained(source/pack["readme"], source)
        inputs[readme.relative_to(ROOT).as_posix()] = sha(normalized_text(readme))
        for asset in manifest["assets"]:
            key = asset["id"]
            if not re.fullmatch(r"[a-z][a-z0-9_]*", key) or key in seen:
                raise ValueError(f"Invalid/duplicate ID: {key}")
            seen.add(key)
            if asset.get("availability") == "reserved" or asset["category"] == "reserved":
                excluded.append(key)
                continue
            if key.startswith("ui_bar_fill_") and not asset["file"].endswith("_worn.png"):
                raise ValueError(f"User requires worn resource fill: {key}")
            path = contained(manifest_path.parent/asset["file"], source)
            original_hash = sha(path.read_bytes())
            if asset.get("sha256", original_hash) != original_hash:
                raise ValueError(f"Stale manifest hash: {key}")
            png, bounds, size, alignment = prepare_image(path, asset, pack["id"], config, contract)
            record = {"id": key, "pack": pack["id"], "version": pack["version"],
                      "source": path.relative_to(ROOT).as_posix(), "source_sha256": original_hash,
                      "binding": asset.get("binding"), "category": asset["category"],
                      "crop_box": bounds, "runtime_size": size,
                      "file": f"{key}.png", "sha256": sha(png)}
            if pack["id"] == "ui_skin":
                dimensions = re.match(r"(\d+)x(\d+)", asset["intended_display_size"])
                record["logical_size"] = list(map(int, dimensions.groups())) if dimensions else [360, 384]
            if alignment: record["layout_alignment"] = alignment
            records.append(record)
            outputs[runtime/f"{key}.png"] = png
    indexed = {a["id"]: a for a in records}
    for group in config["normalized_state_groups"]:
        if len({tuple(indexed[key]["runtime_size"]) for key in group}) != 1:
            raise ValueError(f"State dimensions mismatch: {group}")
    report = {"schema_version": 1, "source_catalog": catalog_path.relative_to(ROOT).as_posix(),
              "assets": records, "excluded_reserved": excluded, "inputs": inputs,
              "text_hash_mode": "UTF-8, BOM removed, LF line endings; PNG hashes are exact bytes",
              "integration_sources": {p: sha(normalized_text(ROOT/p)) for p in config["integration_sources"]},
              "artwork_source_baseline": baseline,
              "deferred": config["deferred"], "rgba_bytes": sum(a["runtime_size"][0]*a["runtime_size"][1]*4 for a in records)}
    outputs[runtime/"manifest.json"] = json_bytes(report)
    outputs[ROOT/config["generated_header"]] = generated_header(records, config)
    errors = []
    for path, data in outputs.items():
        current = normalized_text(path) if path.is_file() and path.suffix in (".h", ".json") else path.read_bytes() if path.is_file() else None
        if args.check:
            if current != data:
                errors.append(path.relative_to(ROOT).as_posix())
        elif current != data:
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_bytes(data)
    stale = sorted(p.name for p in runtime.glob("*.png") if p not in outputs)
    if stale:
        # Do not delete arbitrary assets from a shared workspace. Report stale generated files for review.
        errors.extend("unexpected runtime PNG: "+p for p in stale)
    if errors:
        raise ValueError("Stale/missing generated resources; regenerate/review:\n"+"\n".join(errors))
    print(f"UI assets {'verified' if args.check else 'prepared'}: {len(records)} PNGs, {len(excluded)} reserved excluded, "
          f"RGBA {report['rgba_bytes']/1024/1024:.2f} MiB (plus mipmaps). Masters unchanged; C++/game not run.")


if __name__ == "__main__":
    main()
