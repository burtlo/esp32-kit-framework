"""Relay rooms: one board and up to MAX_PAGES browser pages per room, over WebSocket.

A room is named after the board it belongs to. The board joins with its token; pages join with
the relay's page key. Whatever a page sends goes to the board; whatever the board sends goes to
every page. The relay never reads message bodies, except to log a JSON message's "type".

    GET /link/<room>/board   Upgrade: websocket, Authorization: Bearer <board token>
    GET /link/<room>/page    Upgrade: websocket, ?key=<page key>

Relay messages (JSON text, "type" starts with "room"):
  to pages  {"type":"room","board":true|false,"pages":n}   on every join or leave
            {"type":"room_error","error":"no_board"}       a page sent while no board was in
  to board  {"type":"room","pages":n}                      on every join or leave

One board per room: a board that joins again (a reconnect) replaces the one already there.
A board that sends nothing for IDLE_TIMEOUT_S is dropped (kit_link pings every 10 s and sends
{"type":"alive"} when it has been quiet).
"""
from __future__ import annotations

import hmac
import json
import os
import secrets
import threading
from dataclasses import dataclass, field
from pathlib import Path
from typing import Callable
from urllib.parse import parse_qs, urlsplit

from websocket import OP_BINARY, OP_TEXT, WebSocket, WebSocketClosed, accept_key, limit_sends

# kit_link takes messages of up to 2.5 KB (kit_link_core::kMaxPayload); a page sends at most that.
MAX_TO_BOARD = 2560
# A board may send larger pieces (a screen picture in parts, stats).
MAX_FROM_BOARD = 16 * 1024 + 256
MAX_PAGES = 8
IDLE_TIMEOUT_S = 30.0
# A page that stops reading (a laptop gone to sleep) is dropped once one send to it has waited this
# long, so it never holds up the board's messages to the other pages or keeps its place in the room.
SEND_TIMEOUT_S = 5.0


def message_type(opcode: int, payload: bytes) -> str:
    if opcode == OP_BINARY:
        return "binary"
    try:
        message = json.loads(payload.decode("utf-8"))
    except (UnicodeDecodeError, json.JSONDecodeError):
        return "text"
    kind = message.get("type") if isinstance(message, dict) else None
    return str(kind)[:24] if kind else "text"


@dataclass
class Room:
    name: str
    board_token: str
    board: WebSocket | None = None
    pages: list[WebSocket] = field(default_factory=list)
    relayed: int = 0
    dropped: int = 0


class Hub:
    """Every room on one relay. Thread-safe: each socket is served on its own HTTP thread."""

    def __init__(self, board_tokens: dict[str, str], page_key: str | None = None,
                 log: Callable[[str], None] = print) -> None:
        self.rooms = {name: Room(name, token) for name, token in board_tokens.items() if token}
        self.page_key = page_key or secrets.token_urlsafe(12)
        self.log = log
        self._lock = threading.Lock()
        self.rooms_path: Path | None = None
        # Optional: called with (room, role, opcode, payload) for every message, before it is relayed.
        # A demo adds its own behaviour here (record, transform, forward) without changing the rooms.
        self.on_message: Callable[[Room, str, int, bytes], None] | None = None

    @classmethod
    def from_file(cls, path: Path, log: Callable[[str], None] = print) -> "Hub":
        """Reads {"rooms": {"<room>": "<board token>"}, "page_key": "..."}. The file holds tokens: keep
        it out of git. A room the hub does not know is looked up in the file again, so a board added
        after the relay started (board_token()) can still join."""
        data = json.loads(Path(path).read_text(encoding="utf-8"))
        hub = cls(dict(data.get("rooms") or {}), data.get("page_key") or None, log)
        hub.rooms_path = Path(path)
        return hub

    def _find(self, room: str) -> Room | None:
        found = self.rooms.get(room)
        if found is not None or self.rooms_path is None:
            return found
        try:
            data = json.loads(self.rooms_path.read_text(encoding="utf-8"))
        except (OSError, json.JSONDecodeError):
            return None
        token = (data.get("rooms") or {}).get(room)
        if not token:
            return None
        with self._lock:
            found = self.rooms.setdefault(room, Room(room, str(token)))
        self.log(f"room {room} added from {self.rooms_path.name}")
        return found

    def check_board(self, room: str, authorization: str) -> Room | None:
        found = self._find(room)
        if found is None or not authorization.startswith("Bearer "):
            return None
        token = authorization[len("Bearer "):].strip()
        return found if hmac.compare_digest(token.encode(), found.board_token.encode()) else None

    def check_page(self, room: str, key: str) -> Room | None:
        found = self._find(room)
        if found is None or not hmac.compare_digest(key.encode(), self.page_key.encode()):
            return None
        return found

    @staticmethod
    def _send_quiet(ws: WebSocket, text: str) -> bool:
        try:
            ws.send_text(text)
            return True
        except (WebSocketClosed, OSError):
            return False

    def _announce(self, room: Room) -> None:
        with self._lock:
            board, pages = room.board, list(room.pages)
        to_pages = json.dumps({"type": "room", "board": board is not None, "pages": len(pages)})
        for page in pages:
            self._send_quiet(page, to_pages)
        if board is not None:
            self._send_quiet(board, json.dumps({"type": "room", "pages": len(pages)}))

    def stats(self) -> dict:
        with self._lock:
            return {name: {"board": room.board is not None, "pages": len(room.pages),
                           "relayed": room.relayed, "dropped": room.dropped}
                    for name, room in self.rooms.items()}

    def send_to_board(self, room_name: str, opcode: int, payload: bytes) -> bool:
        """Sends from the relay itself (a demo's own logic) to a room's board."""
        with self._lock:
            room = self.rooms.get(room_name)
            board = room.board if room else None
        if board is None:
            return False
        try:
            board.send(opcode, payload)
            return True
        except (WebSocketClosed, OSError):
            return False

    def join_board(self, room: Room, ws: WebSocket) -> None:
        with self._lock:
            old, room.board = room.board, ws
        if old is not None:
            self.log(f"room {room.name} board replaced by a new join")
            old.close()
        self.log(f"room {room.name} board joined")
        self._announce(room)

    def join_page(self, room: Room, ws: WebSocket) -> bool:
        with self._lock:
            if len(room.pages) >= MAX_PAGES:
                return False
            room.pages.append(ws)
            count = len(room.pages)
        self.log(f"room {room.name} page joined ({count} pages)")
        self._announce(room)
        return True

    def leave(self, room: Room, ws: WebSocket, role: str) -> None:
        with self._lock:
            if role == "board":
                if room.board is not ws:
                    return  # already replaced by a newer board
                room.board = None
            elif ws in room.pages:
                room.pages.remove(ws)
            else:
                return
        ws.close()
        self.log(f"room {room.name} {role} left")
        self._announce(room)

    def relay(self, room: Room, ws: WebSocket, role: str, opcode: int, payload: bytes) -> None:
        if self.on_message is not None:
            self.on_message(room, role, opcode, payload)
        with self._lock:
            targets = list(room.pages) if role == "board" else ([room.board] if room.board else [])
        kind = message_type(opcode, payload)
        if role == "page" and not targets:
            self._send_quiet(ws, json.dumps({"type": "room_error", "error": "no_board"}))
            self.log(f"room {room.name} page->board {kind} {len(payload)} B: no board")
            return
        sent = 0
        failed = []
        for target in targets:
            try:
                target.send(opcode, payload)
                sent += 1
            except (WebSocketClosed, OSError):
                failed.append(target)
        with self._lock:
            room.relayed += sent
            room.dropped += len(targets) - sent
        # A page that could not take a message (gone, or stopped reading for SEND_TIMEOUT_S) leaves
        # the room now: its own reader thread may not wake until the page's connection ends.
        if role == "board":
            for page in failed:
                self.leave(room, page, "page")
        direction = "board->pages" if role == "board" else "page->board"
        if kind != "alive":
            self.log(f"room {room.name} {direction} {kind} {len(payload)} B to {sent}/{len(targets)}")

    def serve(self, room: Room, ws: WebSocket, role: str) -> None:
        """Reads one socket until it closes, relaying each whole message."""
        limit = MAX_FROM_BOARD if role == "board" else MAX_TO_BOARD
        try:
            while True:
                opcode, payload = ws.receive(max_bytes=limit)
                if opcode in (OP_TEXT, OP_BINARY):
                    self.relay(room, ws, role, opcode, payload)
        except (WebSocketClosed, OSError, ValueError):
            pass
        finally:
            self.leave(room, ws, role)

    def handle_upgrade(self, handler) -> int:
        """Answers a WebSocket upgrade on a BaseHTTPRequestHandler and serves it on this thread.
        Returns the HTTP status sent (101 when the socket was served)."""
        parts = urlsplit(handler.path).path.strip("/").split("/")
        query = {k: v[-1] for k, v in parse_qs(urlsplit(handler.path).query).items()}
        if len(parts) != 3 or parts[0] != "link" or parts[2] not in ("board", "page"):
            return refuse(handler, 404, "not found")
        room_name, role = parts[1], parts[2]
        if role == "board":
            room = self.check_board(room_name, handler.headers.get("Authorization", ""))
        else:
            room = self.check_page(room_name, query.get("key", ""))
        if room is None:
            self.log(f"room {room_name} {role} refused: bad token or room")
            return refuse(handler, 403, "forbidden")
        key = handler.headers.get("Sec-WebSocket-Key", "")
        if not key:
            return refuse(handler, 400, "missing Sec-WebSocket-Key")
        if role == "page":
            with self._lock:
                full = len(room.pages) >= MAX_PAGES
            if full:
                return refuse(handler, 429, "room full")
        handler.send_response(101, "Switching Protocols")
        handler.send_header("Upgrade", "websocket")
        handler.send_header("Connection", "Upgrade")
        handler.send_header("Sec-WebSocket-Accept", accept_key(key))
        handler.end_headers()
        handler.wfile.flush()
        handler.close_connection = True
        # Browsers never ping, so only the board has a read timeout.
        handler.connection.settimeout(IDLE_TIMEOUT_S if role == "board" else None)
        if role == "page":
            limit_sends(handler.connection, SEND_TIMEOUT_S)
        ws = WebSocket(handler.rfile, handler.connection)
        if role == "board":
            self.join_board(room, ws)
        elif not self.join_page(room, ws):
            ws.close()
            return 101
        self.serve(room, ws, role)
        return 101


def board_token(room: str, path: Path) -> str:
    """The room's board token in the rooms file, made on first use (the file is made too)."""
    path = Path(path)
    try:
        data = json.loads(path.read_text(encoding="utf-8"))
    except FileNotFoundError:
        data = {}
    except json.JSONDecodeError as exc:
        # Never rewrite a damaged file: every flashed board's token and the page key are in it.
        raise ValueError(f"{path} is not valid JSON ({exc}); fix or delete it, then reflash the boards") from exc
    rooms = data.setdefault("rooms", {})
    data.setdefault("page_key", secrets.token_urlsafe(12))
    if not rooms.get(room):
        rooms[room] = secrets.token_urlsafe(24)
        path.parent.mkdir(parents=True, exist_ok=True)
        part = path.with_name(path.name + f".{os.getpid()}.part")
        part.write_text(json.dumps(data, indent=2) + "\n", encoding="utf-8")
        os.replace(part, path)  # the whole file or none
    return str(rooms[room])


def refuse(handler, status: int, message: str) -> int:
    body = json.dumps({"error": message}).encode("utf-8")
    handler.send_response(status)
    handler.send_header("Content-Type", "application/json")
    handler.send_header("Content-Length", str(len(body)))
    handler.end_headers()
    handler.wfile.write(body)
    handler.close_connection = True
    return status
