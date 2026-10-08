"""Arrange actual Blender renders, not generated image references. Uses Pillow."""

import argparse
import json
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("directory", type=Path)
    parser.add_argument("--overwrite", action="store_true", help="Refresh a generated review sheet")
    args = parser.parse_args()
    target = args.directory / "review_sheet.png"
    if target.exists() and not args.overwrite:
        raise FileExistsError("Preserve review sheets; use a new asset revision")
    sheet = Image.new("RGB", (2048, 930), (40, 43, 48))
    draw = ImageDraw.Draw(sheet)
    font_path = Path("C:/Windows/Fonts/arial.ttf")
    font = ImageFont.truetype(str(font_path), 24) if font_path.exists() else ImageFont.load_default()
    preset = json.loads((args.directory / "manifest.json").read_text(encoding="utf-8"))["preset"]
    title = (f"AXE {args.directory.name} | Actual Blender renders | "
             f"{preset['overall_length_m'] * 100:g} cm overall / "
             f"{preset['blade_height_m'] * 100:g} cm blade")
    draw.text((36, 20), title, font=font, fill="white")
    for index, (view, title) in enumerate((("side", "SIDE"), ("front", "EDGE-ON"),
                                         ("back", "REVERSE SIDE"), ("three_quarter", "3/4"))):
        with Image.open(args.directory / ("preview_" + view + ".png")) as source:
            panel = source.convert("RGB").resize((512, 768), Image.Resampling.LANCZOS)
        sheet.paste(panel, (index * 512, 78))
        draw.text((index * 512 + 28, 856), title, font=font, fill="white")
    sheet.save(target)
    print(target.resolve())


if __name__ == "__main__":
    main()
