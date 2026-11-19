# Find boards by USB serial

**Rule:** name every board in `config/local.yaml` with its USB serial, and flash only the board whose serial matches. Never pick a board by port name or by "the other one plugged in".

## What happened

With two boards plugged in, one was flashed all day as the other, because the second board was assumed to be the one wanted. Each board kept a different identity in flash, so every result that day was from the wrong board.

## How to apply

- `kit devices` lists connected ports with their serials and which registered board each is.
- `--board <name>` resolves through the serial. `--port` alone works only when that port is a registered board, and a `--port` that does not match `--board` is refused.
