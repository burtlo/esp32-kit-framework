# Relay

A small server that puts a board and browser pages in the same room. The board joins over a
WebSocket with `kit_link`; pages join from a browser. Whatever a page sends goes to the board, and
whatever the board sends goes to every page. Python standard library only: no packages to install.

`kit new relay <folder>` copies this folder into a project. A demo then adds its own behaviour in
`relay.py` (more routes) or through `Hub.on_message` (see every message: record it, answer it, pass
it on), and keeps the rooms as they are.

## Run it

```sh
python relay.py token board-1        # make the room and print its board token (once)
python relay.py serve --port 8791    # prints each room's test page address
python fake_board.py --room board-1  # a stand-in board, while no real one is plugged in
```

Open the test page it prints (`http://localhost:8791/link/board-1?key=...`): ping the board, send
JSON, send a small file as binary.

The tokens and the page key live in `relay-rooms.json`, which is in `.gitignore`. A board gets its
token at build time (never in the repository); the app passes it to `kit_link::start()`.

## The board's side

```cpp
kit_link::Options link;
link.relay = "http://192.168.1.20:8791"; // or url = "wss://relay.example.com/link/board-1/board"
link.room = "board-1";
link.token = board_token_from_the_build;
link.onMessage = on_message; // runs on the LVGL task
kit_link::start(link);       // with the display lock held, after Wi-Fi is up
```

## Routes and messages

| Route | What |
|---|---|
| `GET /link/<room>/board` | WebSocket for the board, `Authorization: Bearer <board token>` |
| `GET /link/<room>/page?key=<page key>` | WebSocket for a page |
| `GET /link/<room>?key=<page key>` | the test page (`page.html`) |
| `GET /health` | who is in each room, messages relayed and dropped |

The relay's own messages have a `type` starting with `room`: pages get
`{"type":"room","board":true,"pages":2}` on every join or leave, and
`{"type":"room_error","error":"no_board"}` when they send with no board in the room; the board gets
`{"type":"room","pages":2}`.

Limits: 8 pages a room; a page sends at most 2,560 bytes a message (what `kit_link` takes), a board
up to 16 KB. A board that sends nothing for 30 s is dropped; `kit_link` pings every 10 s and sends
`{"type":"alive"}` when quiet. A page that stops reading (a laptop gone to sleep) is dropped once a
message to it has waited 5 s, so it never holds up the board or the other pages. One board a room: a board that joins again replaces the old link.

## On the internet

The relay speaks plain `ws://`. Put TLS in front of it (a tunnel or a reverse proxy) before it
leaves the local network; boards then use `wss://` and check the certificate.

## Checks

```sh
python -m unittest test_relay
```
