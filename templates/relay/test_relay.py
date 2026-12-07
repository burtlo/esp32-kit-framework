"""Relay checks with no board: a fake board and pages join real sockets on a local port.

    python -m unittest test_relay        (from this folder)
"""
from __future__ import annotations

import json
import socket
import sys
import tempfile
import threading
import time
import unittest
import urllib.error
import urllib.request
from pathlib import Path

HERE = Path(__file__).resolve().parent
if str(HERE) not in sys.path:
    sys.path.insert(0, str(HERE))

import fake_board  # noqa: E402
import relay  # noqa: E402
import rooms  # noqa: E402
from rooms import MAX_FROM_BOARD, MAX_PAGES, MAX_TO_BOARD, Hub, board_token  # noqa: E402
from websocket import OP_BINARY, Client, WebSocketClosed  # noqa: E402


class RelayTests(unittest.TestCase):
    def setUp(self):
        self.logs: list[str] = []
        self.hub = Hub({"board-1": "secret-1", "board-2": "secret-2"}, page_key="page-key", log=self.logs.append)
        self.server = relay.make_server(self.hub, "127.0.0.1", 0)
        self.port = self.server.server_address[1]
        threading.Thread(target=self.server.serve_forever, daemon=True).start()
        self.clients: list[Client] = []

    def tearDown(self):
        for client in self.clients:
            client.close()
        self.server.shutdown()
        self.server.server_close()

    def url(self, path: str) -> str:
        return f"ws://127.0.0.1:{self.port}{path}"

    def board(self, room="board-1", token="secret-1") -> Client:
        client = Client(self.url(f"/link/{room}/board"), {"Authorization": f"Bearer {token}"})
        self.clients.append(client)
        return client

    def page(self, room="board-1", key="page-key") -> Client:
        client = Client(self.url(f"/link/{room}/page?key={key}"))
        self.clients.append(client)
        return client

    def next_of(self, client: Client, kind: str) -> dict:
        while True:
            message = client.receive_json()
            if message.get("type") == kind:
                return message

    def test_board_and_page_reach_each_other(self):
        board = self.board()
        self.assertEqual(board.receive_json(), {"type": "room", "pages": 0})
        page = self.page()
        self.assertEqual(self.next_of(page, "room"), {"type": "room", "board": True, "pages": 1})
        page.send_json({"type": "hello"})
        self.assertEqual(self.next_of(board, "hello"), {"type": "hello"})
        board.send_json({"type": "state", "n": 3})
        self.assertEqual(self.next_of(page, "state"), {"type": "state", "n": 3})
        page.send_binary(b"\x01\x02\x03")
        while True:
            opcode, payload = board.receive()
            if opcode == OP_BINARY:
                break
        self.assertEqual(payload, b"\x01\x02\x03")

    def test_board_messages_reach_every_page(self):
        board = self.board()
        pages = [self.page(), self.page()]
        board.send_json({"type": "tick"})
        for page in pages:
            self.assertEqual(self.next_of(page, "tick"), {"type": "tick"})

    def test_page_without_a_board_is_told(self):
        page = self.page()
        self.assertEqual(self.next_of(page, "room"), {"type": "room", "board": False, "pages": 1})
        page.send_json({"type": "hello"})
        self.assertEqual(self.next_of(page, "room_error"), {"type": "room_error", "error": "no_board"})

    def test_wrong_token_key_room_or_path_is_refused(self):
        for path, headers, status in (
                ("/link/board-1/board", {"Authorization": "Bearer wrong"}, 403),
                ("/link/board-1/board", {}, 403),
                ("/link/board-1/page?key=wrong", {}, 403),
                ("/link/nobody/page?key=page-key", {}, 403),
                ("/link/board-1/other", {}, 404)):
            with self.assertRaisesRegex(ConnectionRefusedError, str(status)):
                Client(self.url(path), headers)
        # A token is good for its own room only.
        with self.assertRaisesRegex(ConnectionRefusedError, "403"):
            self.board("board-2", "secret-1")

    def test_a_board_joining_again_replaces_the_old_one(self):
        old = self.board()
        old.receive_json()
        new = self.board()
        new.receive_json()
        with self.assertRaises((WebSocketClosed, OSError)):
            while True:
                old.receive()
        page = self.page()
        page.send_json({"type": "hello"})
        self.assertEqual(self.next_of(new, "hello"), {"type": "hello"})

    def test_room_is_full_at_max_pages(self):
        for _ in range(MAX_PAGES):
            self.page()
        with self.assertRaisesRegex(ConnectionRefusedError, "429"):
            Client(self.url("/link/board-1/page?key=page-key"))

    def test_a_page_message_over_the_board_limit_closes_the_page(self):
        board = self.board()
        page = self.page()
        page.send_binary(b"x" * (MAX_TO_BOARD + 1))
        with self.assertRaises((WebSocketClosed, OSError)):
            while True:
                page.receive()
        self.assertEqual(self.next_of(board, "room"), {"type": "room", "pages": 0})

    def test_a_page_that_stops_reading_is_dropped_and_the_others_still_get_messages(self):
        rooms.SEND_TIMEOUT_S = 0.5
        self.addCleanup(setattr, rooms, "SEND_TIMEOUT_S", 5.0)
        board = self.board()
        stuck = self.page()  # never reads again
        stuck.sock.setsockopt(socket.SOL_SOCKET, socket.SO_RCVBUF, 4096)
        reader = self.page()
        while self.next_of(reader, "room")["pages"] != 2:
            pass
        piece = b"x" * (MAX_FROM_BOARD - 256)
        deadline = time.monotonic() + 30
        while self.hub.stats()["board-1"]["pages"] == 2:
            self.assertLess(time.monotonic(), deadline, "the stuck page was never dropped")
            board.send_binary(piece)
            while reader.receive()[0] != OP_BINARY:  # keep this page reading
                pass
        board.send_json({"type": "after"})
        self.assertEqual(self.next_of(reader, "after"), {"type": "after"})

    def test_on_message_sees_every_message(self):
        seen = []
        self.hub.on_message = lambda room, role, opcode, payload: seen.append((room.name, role, payload))
        board = self.board()
        page = self.page()
        page.send_json({"type": "a"})
        self.next_of(board, "a")
        self.assertEqual(seen, [("board-1", "page", b'{"type": "a"}')])

    def test_health_and_test_page(self):
        self.board()
        with urllib.request.urlopen(f"http://127.0.0.1:{self.port}/health") as response:
            health = json.loads(response.read())
        self.assertTrue(health["ok"])
        self.assertTrue(health["rooms"]["board-1"]["board"])
        with urllib.request.urlopen(f"http://127.0.0.1:{self.port}/link/board-1?key=page-key") as response:
            self.assertIn(b"/link/${room}/page", response.read())
        with self.assertRaises(urllib.error.HTTPError) as caught:
            urllib.request.urlopen(f"http://127.0.0.1:{self.port}/elsewhere")
        self.assertEqual(caught.exception.code, 404)
        caught.exception.close()

    def test_fake_board_answers(self):
        stop = threading.Event()
        thread = threading.Thread(target=fake_board.run,
                                  args=(f"http://127.0.0.1:{self.port}", "board-1", "secret-1", stop), daemon=True)
        thread.start()
        page = self.page()
        while not self.hub.stats()["board-1"]["board"]:
            page.receive_json()
        page.send_json({"type": "ping", "t": 7})
        self.assertEqual(self.next_of(page, "pong"), {"type": "pong", "t": 7})
        page.send_json({"type": "hello"})
        self.assertEqual(self.next_of(page, "hello")["board"], "fake")
        page.send_binary(b"abc")
        self.assertEqual(self.next_of(page, "ack"), {"type": "ack", "bytes": 3})
        stop.set()


class RoomsFileTests(unittest.TestCase):
    def test_tokens_are_made_once_and_rooms_found_later(self):
        with tempfile.TemporaryDirectory() as folder:
            path = Path(folder) / "relay-rooms.json"
            first = board_token("board-1", path)
            self.assertEqual(board_token("board-1", path), first)
            hub = Hub.from_file(path, log=lambda _: None)
            # A board added after the relay started is found in the file.
            second = board_token("board-2", path)
            self.assertIsNotNone(hub.check_board("board-2", f"Bearer {second}"))
            self.assertIsNone(hub.check_board("board-2", f"Bearer {first}"))

    def test_a_damaged_file_is_never_rewritten(self):
        with tempfile.TemporaryDirectory() as folder:
            path = Path(folder) / "relay-rooms.json"
            path.write_text("{not json", encoding="utf-8")
            with self.assertRaises(ValueError):
                board_token("board-1", path)
            self.assertEqual(path.read_text(encoding="utf-8"), "{not json")


if __name__ == "__main__":
    unittest.main()
