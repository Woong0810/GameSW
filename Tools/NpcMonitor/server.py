"""Read-only loopback monitor. Python standard library only; never launches/modifies the game."""
from argparse import ArgumentParser
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from urllib.parse import urlsplit
import json
import os
import time
import threading
import webbrowser


class MonitorServer(ThreadingHTTPServer):
    daemon_threads = True
    # A browser's speculative/preconnected idle socket must not block all page/API requests.

    def __init__(self, *args, **kwargs):
        self.slots = threading.BoundedSemaphore(16)
        super().__init__(*args, **kwargs)

    def process_request(self, request, client_address):
        if not self.slots.acquire(blocking=False):
            self.shutdown_request(request)
            return
        try:
            super().process_request(request, client_address)
        except BaseException:
            self.slots.release()
            raise

    def process_request_thread(self, request, client_address):
        try:
            super().process_request_thread(request, client_address)
        finally:
            self.slots.release()

ROOT = Path(__file__).resolve().parents[2]
WEB = Path(__file__).resolve().parent / "dist"
MAX_SNAPSHOT = 4 * 1024 * 1024


def candidates(explicit=None):
    if explicit is not None:
        return [explicit]
    if os.environ.get("DUNGEON_MONITOR_DIR"):
        return [Path(os.environ["DUNGEON_MONITOR_DIR"]) / "state.json"]
    # Known VS output locations only; no recursive search of the PC/workspace.
    return [ROOT / folder / "MonitorData/state.json" for folder in (
        "x64/Debug", "x64/Release", "Debug", "Release", "SimpleGame/x64/Debug",
        "SimpleGame/x64/Release", "SimpleGame/Debug", "SimpleGame/Release",
        "SimpleGame/SimpleGame/x64/Debug", "SimpleGame/SimpleGame/x64/Release")]


def snapshot(paths):
    available = []
    for path in paths:
        try:
            stamp = path.stat()
            if stamp.st_size <= MAX_SNAPSHOT:
                available.append((stamp.st_mtime, path))
        except OSError:
            pass
    if not available:
        return {"available": False, "message": "JSON 대기 중: 새 빌드의 게임을 실행하세요. 출력 경로가 다르면 --state로 지정하세요."}
    modified, path = max(available, key=lambda item: item[0])
    try:
        # Bound even if an unrelated writer changes the file between stat and open.
        with path.open("rb") as stream:
            raw = stream.read(MAX_SNAPSHOT + 1)
        if len(raw) > MAX_SNAPSHOT:
            raise ValueError("snapshot too large")
        def reject_constant(value):
            raise ValueError(f"invalid JSON number: {value}")
        state = json.loads(raw, parse_constant=reject_constant)
        if not isinstance(state, dict) or state.get("schemaVersion") != 1:
            raise ValueError("unsupported schemaVersion")
        if not all(isinstance(state.get(key), list) for key in ("npcs", "events", "regions", "rumors")):
            raise ValueError("invalid snapshot lists")
        age = max(0, time.time() - modified)
        return {"available": True, "stale": age > 5, "ageSeconds": round(age, 1),
                "dataFile": str(path.resolve()), "state": state}
    except (OSError, ValueError, RecursionError) as error:
        return {"available": False, "message": f"JSON 읽기 대기/오류: {error}"}


class Handler(BaseHTTPRequestHandler):
    protocol_version = "HTTP/1.0"

    def setup(self):
        super().setup()
        self.connection.settimeout(3)

    def send(self, code, payload, mime="application/json; charset=utf-8"):
        self.send_response(code)
        self.send_header("Content-Type", mime)
        self.send_header("Content-Length", str(len(payload)))
        self.send_header("Cache-Control", "no-store")
        self.send_header("X-Content-Type-Options", "nosniff")
        self.send_header("Referrer-Policy", "no-referrer")
        # Read-only page can be embedded in a local preview. Host/Origin/API restrictions stay in place.
        self.send_header("Content-Security-Policy", "default-src 'self'; script-src 'self'; style-src 'self'; connect-src 'self'; object-src 'none'")
        self.end_headers()
        try:
            self.wfile.write(payload)
        except (BrokenPipeError, ConnectionResetError):
            pass

    def do_GET(self):
        allowed = {f"127.0.0.1:{self.server.server_port}", f"localhost:{self.server.server_port}"}
        origin = self.headers.get("Origin")
        if self.headers.get("Host") not in allowed or (origin and origin not in {"http://" + h for h in allowed}):
            self.send(403, b'{"error":"loopback same-origin access only"}')
            return
        route = urlsplit(self.path).path
        if route == "/api/health":
            self.send(200, b'{"service":"dungeon-npc-monitor","schemaVersion":1}')
            return
        if route == "/api/state":
            data = json.dumps(snapshot(self.server.state_paths), ensure_ascii=False, allow_nan=False).encode("utf-8")
            self.send(200, data)
            return
        assets = {"/": ("index.html", "text/html"), "/index.html": ("index.html", "text/html"),
                  "/app.js": ("app.js", "text/javascript"), "/style.css": ("style.css", "text/css")}
        if route == "/favicon.ico":
            self.send(204, b"")
        elif route in assets:
            name, mime = assets[route]
            try:
                self.send(200, (WEB / name).read_bytes(), mime + "; charset=utf-8")
            except OSError:
                self.send(404, b'{"error":"dashboard asset missing"}')
        else:
            self.send(404, b'{"error":"not found"}')

    def log_message(self, *_):
        pass  # One-second polling must not grow logs indefinitely.


def main():
    parser = ArgumentParser(description=__doc__)
    parser.add_argument("--state", type=Path, help="Exact path to the game's MonitorData/state.json")
    parser.add_argument("--port", type=int, default=8790)
    parser.add_argument("--fallback-port", action="store_true", help="Use an OS-assigned port if the requested port is occupied")
    parser.add_argument("--open-browser", action="store_true", help="Open the actual bound URL in the default browser")
    parser.add_argument("--owner-pid", type=int, help="Exit when this game process ends (Windows)")
    parser.add_argument("--ready-file", type=Path, help="Write actual URL/PID for diagnostics")
    args = parser.parse_args()
    if not 1024 <= args.port <= 65535:
        parser.error("port must be 1024..65535")
    try:
        server = MonitorServer(("127.0.0.1", args.port), Handler)
    except OSError as error:
        if args.fallback_port:
            try:
                server = MonitorServer(("127.0.0.1", 0), Handler)
            except OSError as fallback_error:
                parser.exit(1, f"Cannot start loopback monitor: {fallback_error}\n")
        else:
            parser.exit(1, f"Cannot start monitor: {error}\nTry --port 8791 if the port is in use.\n")
    server.state_paths = candidates(args.state)
    url = f"http://127.0.0.1:{server.server_port}"
    print(f"NPC monitor: {url}", flush=True)
    print("Read-only. Ctrl+C stops this server. Start/rebuild the game separately.")
    print("JSON candidates:\n" + "\n".join(str(p) for p in server.state_paths))
    if args.ready_file:
        try:
            args.ready_file.parent.mkdir(parents=True, exist_ok=True)
            args.ready_file.write_text(json.dumps({"url": url, "pid": os.getpid(),
                "ownerPid": args.owner_pid, "state": str(args.state) if args.state else None}), encoding="utf-8")
        except OSError as error:
            print(f"Readiness file unavailable: {error}", flush=True)
    if args.owner_pid and os.name == "nt":
        def watch_owner():
            import ctypes
            from ctypes import wintypes
            kernel = ctypes.WinDLL("kernel32", use_last_error=True)
            kernel.OpenProcess.argtypes = [wintypes.DWORD, wintypes.BOOL, wintypes.DWORD]
            kernel.OpenProcess.restype = wintypes.HANDLE
            kernel.WaitForSingleObject.argtypes = [wintypes.HANDLE, wintypes.DWORD]
            kernel.CloseHandle.argtypes = [wintypes.HANDLE]
            owner = kernel.OpenProcess(0x00100000, False, args.owner_pid)  # SYNCHRONIZE only.
            if owner:
                kernel.WaitForSingleObject(owner, 0xffffffff)
                kernel.CloseHandle(owner)
                server.shutdown()
            else:
                server.shutdown()
        threading.Thread(target=watch_owner, daemon=True).start()
    if args.open_browser:
        def open_when_ready():
            # Listener is bound already; wait for serving loop before handing it to a browser.
            import urllib.request
            for _ in range(30):
                try:
                    opener = urllib.request.build_opener(urllib.request.ProxyHandler({}))
                    with opener.open(url + "/api/health", timeout=.5) as response:
                        if response.status == 200:
                            if not webbrowser.open_new_tab(url):
                                print(f"Default browser could not be opened. Open this URL: {url}", flush=True)
                            return
                except OSError:
                    time.sleep(.1)
            print("Browser open skipped: local health check did not succeed", flush=True)
        threading.Thread(target=open_when_ready, daemon=True).start()
    try:
        server.serve_forever(poll_interval=.5)
    except KeyboardInterrupt:
        pass
    finally:
        server.server_close()


if __name__ == "__main__":
    main()
