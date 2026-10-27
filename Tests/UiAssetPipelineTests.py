"""Read-only source/derivative validation plus small deterministic crop fixtures; no C++/game."""
import importlib.util
import io
import unittest
from pathlib import Path
from PIL import Image

ROOT = Path(__file__).resolve().parents[1]
spec = importlib.util.spec_from_file_location("prepare_ui", ROOT/"Tools/UiAssets/prepare.py")
prepare = importlib.util.module_from_spec(spec)
spec.loader.exec_module(prepare)


class UiAssetsTests(unittest.TestCase):
    def test_alpha_noise_and_source_preservation(self):
        source = Image.new("RGBA", (40, 30), (0, 0, 0, 1))
        for y in range(8, 22):
            for x in range(12, 28):
                source.putpixel((x, y), (180, 100, 30, 255))
        stream = io.BytesIO()
        source.save(stream, format="PNG")
        before = stream.getvalue()
        stream.seek(0)
        config = {"alpha_threshold": 8, "icon_size": 128, "icon_padding": 6}
        data, crop, size, alignment = prepare.prepare_image(stream, {"id": "fixture"}, "item_icons", config, {})
        self.assertEqual(stream.getvalue(), before)
        self.assertEqual(crop, [12, 8, 28, 22])
        self.assertEqual(size, [128, 128])
        self.assertIsNone(alignment)
        with Image.open(io.BytesIO(data)) as icon:
            box = icon.getchannel("A").point(lambda a: 255 if a > 8 else 0).getbbox()
            self.assertTrue(4 <= box[0] <= 7 and box[2] <= 124)
            self.assertEqual(icon.getpixel((0, 0))[3], 0)

    def test_pipeline_rejects_empty_and_escaped_source(self):
        stream = io.BytesIO()
        Image.new("RGBA", (10, 10)).save(stream, format="PNG")
        stream.seek(0)
        with self.assertRaisesRegex(ValueError, "Empty visible"):
            prepare.prepare_image(stream, {"id": "empty"}, "item_icons", {"alpha_threshold": 8}, {})
        with self.assertRaisesRegex(ValueError, "escapes"):
            prepare.contained(ROOT.parent/"outside.png", ROOT)

    def test_current_assets_and_bindings(self):
        report = prepare.read_json(ROOT/"SimpleGame/Assets/UI/runtime/manifest.json")
        indexed = {item["id"]: item for item in report["assets"]}
        config = prepare.read_json(ROOT/"Tools/UiAssets/integration.json")
        source_root = ROOT/config["source_root"]
        catalog = prepare.read_json(source_root/"catalog.json")
        selected, reserved = set(), set()
        for pack in catalog["packs"]:
            for item in prepare.read_json(source_root/pack["manifest"])["assets"]:
                if item.get("availability") == "reserved" or item["category"] == "reserved":
                    reserved.add(item["id"])
                else:
                    selected.add(item["id"])
        self.assertEqual(set(indexed), selected)
        self.assertEqual(set(report["excluded_reserved"]), reserved)
        masters = []
        for item in report["assets"]:
            self.assertNotIn("reserved/", item["source"])
            source = ROOT/item["source"]
            self.assertEqual(prepare.sha(source.read_bytes()), item["source_sha256"])
            masters.append(source)
            path = ROOT/config["runtime_root"]/item["file"]
            self.assertEqual(prepare.sha(path.read_bytes()), item["sha256"])
            with Image.open(path) as image:
                self.assertEqual(image.mode, "RGBA")
                self.assertEqual(list(image.size), item["runtime_size"])
                self.assertTrue(max(image.size) <= 2048)
                self.assertTrue(image.getchannel("A").getextrema()[1] >= 200)
            if item["id"].startswith("ui_bar_fill_"):
                self.assertTrue(item["source"].endswith("_worn.png"))
        for group in config["normalized_state_groups"]:
            self.assertEqual(len({tuple(indexed[key]["runtime_size"]) for key in group}), 1)
        shared_prefix = (source_root/catalog["shared_ui_assets"]["root"]).relative_to(ROOT).as_posix()+"/"
        self.assertEqual(sum(item["source"].startswith(shared_prefix) for item in report["assets"]),
                         catalog["shared_ui_assets"]["count"])
        self.assertTrue(report["rgba_bytes"] < 48*1024*1024)
        # Regenerate typed bindings in memory; manifest paths/IDs, never guessed basenames.
        expected = prepare.generated_header(report["assets"], config)
        self.assertEqual(expected, prepare.normalized_text(ROOT/config["generated_header"]))
        self.assertNotIn(b"reserve_", expected)


if __name__ == "__main__":
    unittest.main(verbosity=2)
