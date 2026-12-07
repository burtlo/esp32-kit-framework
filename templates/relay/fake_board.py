"""A stand-in board for a relay room, so the relay and its pages can be built with no board plugged in.

    python fake_board.py --room board-1 [--relay http://127.0.0.1:8791] [--rooms relay-rooms.json]

Joins as the board (the token comes from the rooms file, or --token), then:
    {"type":"ping","t":...}   ->  {"type":"pong","t":...}
    {"type":"hello"}          ->  {"type":"hello","board":"fake","max_bytes":2560}
    binary                    ->  {"type":"ack","bytes":n}
    any other JSON            ->  {"type":"echo","message":...}
and sends {"type":"alive"} every 10 s, as kit_link does.
"""
from __future__ import annotations

import argparse
import json
import sys
import threading
from pathlib import Path

from rooms import MAX_TO_BOARD, board_token
from websocket import OP_BINARY, Client, WebSocketClosed

HERE = Path(__file__).resolve().parent


def answer(message: dict) -> dict | None:
    kind = message.get("type")
    if kind == "ping":
        return {"type": "pong", "t": message.get("t")}
    if kind == "hello":
        return {"type": "hello", "board": "fake", "max_bytes": MAX_TO_BOARD}
    if kind in ("room", "room_error"):
        return None
    return {"type": "echo", "message": message}


def run(relay: str, room: str, token: str, stop: threading.Event | None = None) -> int:
    url = relay.rstrip("/").replace("http://", "ws://", 1) + f"/link/{room}/board"
    client = Client(url, {"Authorization": f"Bearer {token}"}, timeout=None)
    stop = stop or threading.Event()
    print(f"fake board in room {room}", flush=True)

    def keep_alive() -> None:
        while not stop.wait(10.0):
            try:
                client.send_json({"type": "alive"})
            except OSError:
                return

    threading.Thread(target=keep_alive, daemon=True).start()
    try:
        while not stop.is_set():
            opcode, payload = client.receive()
            if opcode == OP_BINARY:
                client.send_json({"type": "ack", "bytes": len(payload)})
                continue
            try:
                message = json.loads(payload.decode("utf-8"))
            except (UnicodeDecodeError, json.JSONDecodeError):
                continue
            reply = answer(message) if isinstance(message, dict) else None
            if reply is not None:
                client.send_json(reply)
    except (WebSocketClosed, KeyboardInterrupt, OSError):
        return 0
    finally:
        stop.set()
        client.close()
    return 0


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(prog="fake_board.py", description="A stand-in board for a relay room")
    parser.add_argument("--relay", default="http://127.0.0.1:8791")
    parser.add_argument("--room", required=True)
    parser.add_argument("--token", default="", help="default: the room's token in the rooms file")
    parser.add_argument("--rooms", type=Path, default=HERE / "relay-rooms.json")
    args = parser.parse_args(argv)
    return run(args.relay, args.room, args.token or board_token(args.room, args.rooms))


if __name__ == "__main__":
    sys.exit(main())
