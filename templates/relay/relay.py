"""The relay: link rooms between boards and browser pages, standard library only.

    python relay.py [serve] [--port 8791] [--rooms relay-rooms.json]
    python relay.py token <room> [--rooms relay-rooms.json]     the board token (made on first use)
    python relay.py key [--rooms relay-rooms.json]              the page key

Routes:
    GET /link/<room>/board      WebSocket, Authorization: Bearer <board token>   (kit_link joins here)
    GET /link/<room>/page       WebSocket, ?key=<page key>
    GET /link/<room>?key=...    the test page for that room (page.html)
    GET /health                 {"ok":true,"rooms":{...}}: who is in each room, messages relayed

The rooms file holds secrets; it is in .gitignore. A relay on the open internet needs TLS in front
(a tunnel or a reverse proxy): boards then use wss:// and kit_link checks the certificate.
"""
from __future__ import annotations

import argparse
import json
import os
import sys
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from urllib.parse import urlsplit

from rooms import Hub, board_token, refuse
from websocket import is_upgrade

HERE = Path(__file__).resolve().parent
# RELAY_ROOMS names another rooms file (a lab runner keeps one outside the folder).
DEFAULT_ROOMS = Path(os.environ.get("RELAY_ROOMS") or HERE / "relay-rooms.json")


def make_handler(hub: Hub, log=print):
    page = (HERE / "page.html").read_bytes()

    class Handler(BaseHTTPRequestHandler):
        protocol_version = "HTTP/1.1"

        def log_message(self, format, *args):  # noqa: A002 (http.server's name)
            pass  # the hub logs what matters; per-request lines would hide it

        def do_GET(self):  # noqa: N802 (http.server's name)
            path = urlsplit(self.path).path.rstrip("/")
            if is_upgrade(self.headers):
                hub.handle_upgrade(self)
                return
            if path == "/health":
                body = json.dumps({"ok": True, "rooms": hub.stats()}).encode("utf-8")
                self._send(200, "application/json", body)
            elif path.startswith("/link/") and path.count("/") == 2:
                self._send(200, "text/html; charset=utf-8", page)
            else:
                refuse(self, 404, "not found")

        def _send(self, status: int, kind: str, body: bytes) -> None:
            self.send_response(status)
            self.send_header("Content-Type", kind)
            self.send_header("Content-Length", str(len(body)))
            self.send_header("Cache-Control", "no-store")
            self.end_headers()
            self.wfile.write(body)

    return Handler


def make_server(hub: Hub, host: str = "0.0.0.0", port: int = 8791) -> ThreadingHTTPServer:
    server = ThreadingHTTPServer((host, port), make_handler(hub))
    server.daemon_threads = True
    return server


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(prog="relay.py", description=__doc__.split("\n")[0])
    sub = parser.add_subparsers(dest="command", required=True)
    serve = sub.add_parser("serve", help="run the relay")
    serve.add_argument("--host", default="0.0.0.0")
    serve.add_argument("--port", type=int, default=8791)
    serve.add_argument("--rooms", type=Path, default=DEFAULT_ROOMS)
    token = sub.add_parser("token", help="print a room's board token, made on first use")
    token.add_argument("room")
    token.add_argument("--rooms", type=Path, default=DEFAULT_ROOMS)
    key = sub.add_parser("key", help="print the page key")
    key.add_argument("--rooms", type=Path, default=DEFAULT_ROOMS)
    argv = list(sys.argv[1:] if argv is None else argv)
    if not argv or argv[0].startswith("-") and argv[0] not in ("-h", "--help"):
        argv.insert(0, "serve")  # relay.py --port 8791 is serve
    args = parser.parse_args(argv)

    if args.command == "token":
        print(board_token(args.room, args.rooms))
        return 0
    if not args.rooms.is_file():
        print(f"No rooms file at {args.rooms}. Make one with: python relay.py token <room>", file=sys.stderr)
        return 1
    hub = Hub.from_file(args.rooms)
    if args.command == "key":
        print(hub.page_key)
        return 0
    server = make_server(hub, args.host, args.port)
    print(f"Relay on port {args.port}; rooms: {', '.join(hub.rooms) or 'none yet'}", flush=True)
    for room in hub.rooms:
        print(f"  test page: http://localhost:{args.port}/link/{room}?key={hub.page_key}", flush=True)
    try:
        server.serve_forever()
    except KeyboardInterrupt:
        pass
    finally:
        server.server_close()
    return 0


if __name__ == "__main__":
    sys.exit(main())
