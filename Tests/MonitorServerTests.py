"""Regression source only; not run by this change. No listener or game is started."""
import importlib.util
import json
from pathlib import Path
import tempfile
import unittest

SPEC = importlib.util.spec_from_file_location("monitor_server", Path(__file__).resolve().parents[1] / "Tools/NpcMonitor/server.py")
SERVER = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(SERVER)


class MonitorSnapshotTests(unittest.TestCase):
    def test_missing_and_bad_schema(self):
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "state.json"
            self.assertFalse(SERVER.snapshot([path])["available"])
            path.write_text('{"schemaVersion":2}', encoding="utf-8")
            self.assertFalse(SERVER.snapshot([path])["available"])

    def test_valid_and_size_limit(self):
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "state.json"
            fixture = {"schemaVersion":1, "npcs":[{"name":"레온 베른"}], "events":[], "regions":[], "rumors":[]}
            path.write_text(json.dumps(fixture, ensure_ascii=False), encoding="utf-8")
            result = SERVER.snapshot([path])
            self.assertTrue(result["available"])
            self.assertFalse(result["stale"])
            self.assertEqual(result["state"]["npcs"][0]["name"], "레온 베른")
            path.write_bytes(b"x" * (SERVER.MAX_SNAPSHOT + 1))
            self.assertFalse(SERVER.snapshot([path])["available"])


if __name__ == "__main__":
    unittest.main()
