"""Lab server kit: the small HTTP server every kit lab's server is built on.

A lab server:

    from lab_server_kit import LabServer, json_response

    server = LabServer("lab22", "Voice effects")

    @server.route("GET", "/effects")
    def effects(request):
        return json_response({"effects": [...]})

    if __name__ == "__main__":
        server.main()

Every server gets GET /health, an optional panel page at GET / (server.panel_html),
a request log, and a run folder under artifacts/labs/<lab>/server/<stamp>/ for files
it keeps (server.run_dir). kit lab server <lab> starts it in the lab's own
virtual environment with the lab's requirements.txt; see kitfw/lab.py.
"""
from __future__ import annotations

import argparse
import json
import re
import socket
import threading
import time
import wave
from dataclasses import dataclass, field
from datetime import datetime, timezone
from http import HTTPStatus
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from io import BytesIO
from pathlib import Path
from typing import Callable
from urllib.parse import parse_qs, urlsplit

ROOT = Path(__file__).resolve().parents[3]
VERSION = "1.0.0"
MAX_BODY = 16 * 1024 * 1024
SAMPLE_RATE = 16000


@dataclass
class Request:
    method: str
    path: str
    query: dict[str, str]
    headers: dict[str, str]
    body: bytes
    params: dict[str, str] = field(default_factory=dict)
    client: str = ""

    def json(self) -> dict:
        return json.loads(self.body.decode("utf-8") or "{}")


@dataclass
class Response:
    status: int = 200
    body: bytes = b""
    content_type: str = "application/octet-stream"
    headers: dict[str, str] = field(default_factory=dict)


def json_response(data, status: int = 200) -> Response:
    return Response(status, json.dumps(data, indent=1).encode("utf-8"), "application/json")


def text_response(text: str, status: int = 200, content_type: str = "text/plain; charset=utf-8") -> Response:
    return Response(status, text.encode("utf-8"), content_type)


def error(status: int, message: str) -> Response:
    return json_response({"error": message}, status)


# --- audio: 16 kHz mono 16-bit, as the kits record -----------------------------------------

def pcm_to_wav(pcm: bytes, rate: int = SAMPLE_RATE) -> bytes:
    out = BytesIO()
    with wave.open(out, "wb") as wav:
        wav.setnchannels(1)
        wav.setsampwidth(2)
        wav.setframerate(rate)
        wav.writeframes(pcm)
    return out.getvalue()


def wav_to_pcm(data: bytes) -> tuple[bytes, int]:
    with wave.open(BytesIO(data), "rb") as wav:
        if wav.getnchannels() != 1 or wav.getsampwidth() != 2:
            raise ValueError("expected 16-bit mono WAV")
        return wav.readframes(wav.getnframes()), wav.getframerate()


def lan_address() -> str:
    """This computer's address on the network the kits use (the default route's interface)."""
    with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as probe:
        try:
            probe.connect(("10.255.255.255", 1))
            return probe.getsockname()[0]
        except OSError:
            return "127.0.0.1"


# --- the server ------------------------------------------------------------------------------

Handler = Callable[[Request], Response]


class LabServer:
    def __init__(self, lab: str, title: str):
        self.lab = lab
        self.title = title
        self.panel_html = ""
        self.run_dir: Path | None = None
        self._routes: list[tuple[str, re.Pattern, Handler]] = []
        self._log_lock = threading.Lock()
        self._log_path: Path | None = None
        self.route("GET", "/health")(self._health)
        self.route("GET", "/")(self._panel)

    def route(self, method: str, pattern: str):
        """Registers a handler. Pattern segments like <id> become request.params['id']."""
        regex = re.compile("^" + re.sub(r"<([a-z_]+)>", r"(?P<\1>[A-Za-z0-9_.-]+)", pattern) + "$")

        def register(handler: Handler) -> Handler:
            # A later registration of the same route replaces the earlier one (labs override the panel).
            self._routes = [r for r in self._routes if not (r[0] == method and r[1].pattern == regex.pattern)]
            self._routes.append((method, regex, handler))
            return handler
        return register

    def _health(self, request: Request) -> Response:
        return json_response({"ok": True, "lab": self.lab, "title": self.title, "kit_version": VERSION})

    def _panel(self, request: Request) -> Response:
        if not self.panel_html:
            return text_response(f"{self.title} lab server. GET /health for status.")
        return text_response(self.panel_html, content_type="text/html; charset=utf-8")

    def handle(self, request: Request) -> Response:
        allowed = False
        for method, regex, handler in self._routes:
            match = regex.match(request.path)
            if not match:
                continue
            allowed = True
            if method != request.method:
                continue
            request.params = match.groupdict()
            try:
                return handler(request)
            except (ValueError, KeyError) as exc:
                return error(400, str(exc))
        return error(405 if allowed else 404, "method not allowed" if allowed else "not found")

    def log(self, line: str) -> None:
        stamp = datetime.now().strftime("%H:%M:%S.%f")[:-3]
        text = f"{stamp} {line}"
        print(text, flush=True)
        if self._log_path is not None:
            with self._log_lock, self._log_path.open("a", encoding="utf-8") as handle:
                handle.write(text + "\n")

    def start_run(self, run_dir: Path | None = None) -> Path:
        stamp = datetime.now(timezone.utc).strftime("%Y%m%d-%H%M%S")
        self.run_dir = run_dir or ROOT / "artifacts/labs" / self.lab / "server" / stamp
        self.run_dir.mkdir(parents=True, exist_ok=True)
        self._log_path = self.run_dir / "server.log"
        return self.run_dir

    def make_http_server(self, bind: str, port: int) -> ThreadingHTTPServer:
        lab = self

        class RequestHandler(BaseHTTPRequestHandler):
            protocol_version = "HTTP/1.1"

            def _serve(self) -> None:
                started = time.monotonic()
                parts = urlsplit(self.path)
                length = int(self.headers.get("Content-Length") or 0)
                if length > MAX_BODY:
                    response = error(413, "body too large")
                    self.rfile.read(length)
                else:
                    body = self.rfile.read(length) if length else b""
                    request = Request(self.command, parts.path,
                                      {k: v[-1] for k, v in parse_qs(parts.query).items()},
                                      {k.lower(): v for k, v in self.headers.items()}, body,
                                      client=self.client_address[0])
                    response = lab.handle(request)
                self.send_response(response.status)
                self.send_header("Content-Type", response.content_type)
                self.send_header("Content-Length", str(len(response.body)))
                self.send_header("Cache-Control", "no-store")
                for key, value in response.headers.items():
                    self.send_header(key, value)
                self.end_headers()
                if self.command != "HEAD":
                    self.wfile.write(response.body)
                ms = (time.monotonic() - started) * 1000
                lab.log(f"{self.client_address[0]} {self.command} {self.path} {response.status} "
                        f"in={length} out={len(response.body)} ms={ms:.0f}")

            do_GET = do_POST = do_PUT = do_DELETE = do_HEAD = _serve

            def log_message(self, format, *args):  # noqa: A002 - BaseHTTPRequestHandler's name
                pass

        return ThreadingHTTPServer((bind, port), RequestHandler)

    def main(self, argv: list[str] | None = None, default_port: int = 8790) -> int:
        parser = argparse.ArgumentParser(description=f"{self.title} lab server")
        parser.add_argument("--bind", default="0.0.0.0")
        parser.add_argument("--port", type=int, default=default_port)
        parser.add_argument("--run-dir", default="")
        args = parser.parse_args(argv)
        run_dir = self.start_run(Path(args.run_dir) if args.run_dir else None)
        server = self.make_http_server(args.bind, args.port)
        address = lan_address()
        self.log(f"{self.title} lab server on http://{address}:{args.port}/ (panel), files in {run_dir}")
        try:
            server.serve_forever()
        except KeyboardInterrupt:
            pass
        finally:
            server.server_close()
        return 0


__all__ = ["LabServer", "Request", "Response", "json_response", "text_response", "error", "pcm_to_wav",
           "wav_to_pcm", "lan_address", "SAMPLE_RATE", "HTTPStatus", "VERSION"]
