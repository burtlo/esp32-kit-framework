"""Minimal RFC 6455 WebSocket, standard library only: the server side over a socket that
http.server accepted, and a small client for the fake board and tests.

No extensions, no compression. Each socket is served on its own ThreadingHTTPServer thread, so
the relay needs no event loop and no second port.
"""
from __future__ import annotations

import base64
import hashlib
import json
import os
import socket
import struct
import sys
import threading
from urllib.parse import urlsplit

WS_GUID = "258EAFA5-E914-47DA-95CA-C5AB0DC85B11"
OP_CONT, OP_TEXT, OP_BINARY, OP_CLOSE, OP_PING, OP_PONG = 0x0, 0x1, 0x2, 0x8, 0x9, 0xA


def accept_key(client_key: str) -> str:
    digest = hashlib.sha1((client_key + WS_GUID).encode("ascii")).digest()
    return base64.b64encode(digest).decode("ascii")


def is_upgrade(headers) -> bool:
    return (headers.get("Upgrade", "").lower() == "websocket"
            and "upgrade" in headers.get("Connection", "").lower())


def limit_sends(sock: socket.socket, seconds: float) -> None:
    """Makes a send that cannot finish within seconds fail, while reads on the socket still wait
    with no limit. Socket timeouts cover both, so this sets the operating system's send timeout."""
    if sys.platform == "win32":
        sock.setsockopt(socket.SOL_SOCKET, socket.SO_SNDTIMEO, int(seconds * 1000))
    else:
        whole = int(seconds)
        sock.setsockopt(socket.SOL_SOCKET, socket.SO_SNDTIMEO,
                        struct.pack("ll", whole, int((seconds - whole) * 1_000_000)))


class WebSocketClosed(Exception):
    pass


class WebSocket:
    """The server side over a connected socket."""

    def __init__(self, rfile, sock: socket.socket) -> None:
        self.rfile = rfile
        self.sock = sock
        self.send_lock = threading.Lock()
        self.closed = False

    def _read_exact(self, count: int) -> bytes:
        data = self.rfile.read(count)
        if data is None or len(data) != count:
            raise WebSocketClosed()
        return data

    def receive(self, max_bytes: int = 4096) -> tuple[int, bytes]:
        """(opcode, payload) for one whole message; answers pings itself. A message over max_bytes
        closes the socket."""
        message = b""
        message_op = None
        while True:
            first, second = self._read_exact(2)
            fin = bool(first & 0x80)
            opcode = first & 0x0F
            if not second & 0x80:
                raise WebSocketClosed()  # clients must mask
            length = second & 0x7F
            if length == 126:
                length = struct.unpack("!H", self._read_exact(2))[0]
            elif length == 127:
                length = struct.unpack("!Q", self._read_exact(8))[0]
            if length > max_bytes:
                raise WebSocketClosed()
            mask = self._read_exact(4)
            raw = self._read_exact(length)
            payload = bytes(b ^ mask[i & 3] for i, b in enumerate(raw))
            if opcode == OP_CLOSE:
                self.close()
                raise WebSocketClosed()
            if opcode == OP_PING:
                self.send(OP_PONG, payload)
                continue
            if opcode == OP_PONG:
                continue
            if opcode != OP_CONT:
                message_op = opcode
                message = payload
            else:
                message += payload
            if len(message) > max_bytes:
                raise WebSocketClosed()
            if fin and message_op is not None:
                return message_op, message

    def send(self, opcode: int, payload: bytes) -> None:
        length = len(payload)
        if length < 126:
            header = struct.pack("!BB", 0x80 | opcode, length)
        elif length < 65536:
            header = struct.pack("!BBH", 0x80 | opcode, 126, length)
        else:
            header = struct.pack("!BBQ", 0x80 | opcode, 127, length)
        with self.send_lock:
            if self.closed and opcode != OP_CLOSE:
                raise WebSocketClosed()
            try:
                self.sock.sendall(header + payload)
            except OSError as error:
                # A send that failed or ran out of time leaves the stream broken part way through a
                # frame: shut the socket, so the thread reading it ends and the room lets it go.
                self.closed = True
                try:
                    self.sock.shutdown(socket.SHUT_RDWR)
                except OSError:
                    pass
                raise WebSocketClosed() from error

    def send_text(self, text: str) -> None:
        self.send(OP_TEXT, text.encode("utf-8"))

    def send_binary(self, payload: bytes) -> None:
        self.send(OP_BINARY, payload)

    def close(self) -> None:
        if self.closed:
            return
        try:
            self.send(OP_CLOSE, struct.pack("!H", 1000))
        except WebSocketClosed:
            pass
        self.closed = True


class Client:
    """A client (masked frames) for the fake board and tests. ws:// only."""

    def __init__(self, url: str, headers: dict[str, str] | None = None, timeout: float | None = 5.0) -> None:
        parts = urlsplit(url)
        if parts.scheme not in ("ws", "http"):
            raise ValueError(f"{url}: only ws:// (use a TLS front such as a tunnel for wss://)")
        self.sock = socket.create_connection((parts.hostname, parts.port or 80), timeout=timeout)
        key = base64.b64encode(os.urandom(16)).decode("ascii")
        target = parts.path + (f"?{parts.query}" if parts.query else "")
        lines = [f"GET {target} HTTP/1.1", f"Host: {parts.hostname}:{parts.port or 80}", "Upgrade: websocket",
                 "Connection: Upgrade", f"Sec-WebSocket-Key: {key}", "Sec-WebSocket-Version: 13"]
        lines += [f"{k}: {v}" for k, v in (headers or {}).items()]
        self.sock.sendall(("\r\n".join(lines) + "\r\n\r\n").encode("ascii"))
        self.rfile = self.sock.makefile("rb")
        status_line = self.rfile.readline().decode("ascii", "replace")
        self.status = int(status_line.split()[1]) if len(status_line.split()) > 1 else 0
        while self.rfile.readline() not in (b"\r\n", b"\n", b""):
            pass
        if self.status != 101:
            self.sock.close()
            raise ConnectionRefusedError(f"refused: {self.status}")
        self.send_lock = threading.Lock()

    def send(self, opcode: int, payload: bytes) -> None:
        mask = os.urandom(4)
        length = len(payload)
        if length < 126:
            header = struct.pack("!BB", 0x80 | opcode, 0x80 | length)
        elif length < 65536:
            header = struct.pack("!BBH", 0x80 | opcode, 0x80 | 126, length)
        else:
            header = struct.pack("!BBQ", 0x80 | opcode, 0x80 | 127, length)
        with self.send_lock:
            self.sock.sendall(header + mask + bytes(b ^ mask[i & 3] for i, b in enumerate(payload)))

    def send_json(self, message: dict) -> None:
        self.send(OP_TEXT, json.dumps(message).encode("utf-8"))

    def send_binary(self, payload: bytes) -> None:
        self.send(OP_BINARY, payload)

    def receive(self) -> tuple[int, bytes]:
        """One message (server frames are unmasked and whole). Raises WebSocketClosed on close."""
        while True:
            head = self.rfile.read(2)
            if len(head) != 2:
                raise WebSocketClosed()
            opcode, length = head[0] & 0x0F, head[1] & 0x7F
            if length == 126:
                length = struct.unpack("!H", self.rfile.read(2))[0]
            elif length == 127:
                length = struct.unpack("!Q", self.rfile.read(8))[0]
            payload = self.rfile.read(length)
            if opcode == OP_CLOSE:
                raise WebSocketClosed()
            if opcode == OP_PING:
                self.send(OP_PONG, payload)
                continue
            if opcode == OP_PONG:
                continue
            return opcode, payload

    def receive_json(self) -> dict:
        while True:
            opcode, payload = self.receive()
            if opcode == OP_TEXT:
                return json.loads(payload.decode("utf-8"))

    def close(self) -> None:
        try:
            self.send(OP_CLOSE, struct.pack("!H", 1000))
        except OSError:
            pass
        self.sock.close()
