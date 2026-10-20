"""Regression source only; not run by this change. HTTP case uses a temporary listener, never the game."""
import importlib.util
import json
from pathlib import Path
import tempfile
import unittest
import socket
import threading
import urllib.request

SPEC = importlib.util.spec_from_file_location("monitor_server", Path(__file__).resolve().parents[1] / "Tools/NpcMonitor/server.py")
SERVER = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(SERVER)


class MonitorSnapshotTests(unittest.TestCase):
    def test_idle_browser_socket_does_not_block_page(self):
        server = SERVER.MonitorServer(("127.0.0.1", 0), SERVER.Handler)
        server.state_paths = []
        worker = threading.Thread(target=server.serve_forever, daemon=True)
        worker.start()
        idle = socket.create_connection(server.server_address, timeout=1)
        try:
            opener = urllib.request.build_opener(urllib.request.ProxyHandler({}))
            with opener.open(f"http://127.0.0.1:{server.server_port}/api/health", timeout=1) as response:
                self.assertEqual(response.status, 200)
                self.assertEqual(json.load(response)["service"], "dungeon-npc-monitor")
            with opener.open(f"http://127.0.0.1:{server.server_port}/", timeout=1) as response:
                self.assertIsNone(response.headers.get("X-Frame-Options"))
                self.assertNotIn("frame-ancestors", response.headers.get("Content-Security-Policy", ""))
        finally:
            idle.close()
            server.shutdown()
            server.server_close()
            worker.join(timeout=2)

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
