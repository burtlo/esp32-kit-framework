"""Save a board's current screen as a PNG over USB serial.

The board must run firmware that started kit_shot (every kit lab does; an app turns it
on behind its own setting). The port is opened without resetting the chip, so the
screen is whatever the board shows right now. Frame format: kits/kit_probe/include/kit_shot.hpp.

    kit shot --board <board> [--out path.png]
"""
from __future__ import annotations

import os
import base64
import datetime
import sys
import time
import zlib
from pathlib import Path


from kitfw import host as kit_host
from kitfw.host import ROOT, HostError

TIMEOUT_SECONDS = 90


class FrameError(Exception):
    pass


def decode_rle(data: bytes, pixels: int) -> bytes:
    """RGB565RLE: [count 1..255][pixel low][pixel high] runs -> packed RGB565 little-endian bytes."""
    if len(data) % 3:
        raise FrameError("run-length data is not whole runs")
    out = bytearray()
    for at in range(0, len(data), 3):
        count = data[at]
        if count == 0:
            raise FrameError("run of length 0")
        out += data[at + 1:at + 3] * count
    if len(out) != pixels * 2:
        raise FrameError(f"runs give {len(out) // 2} of {pixels} pixels")
    return bytes(out)


def decode_frame(lines) -> tuple[int, int, bytes]:
    """Turns KIT_SHOT lines into (width, height, packed RGB565 little-endian bytes)."""
    header = None
    chunks: dict[int, bytes] = {}
    for line in lines:
        parts = line.split(" ")
        if len(parts) < 2 or parts[0] != "KIT_SHOT":
            continue
        if parts[1] == "FAIL":
            raise FrameError("kit could not take the screenshot: " + " ".join(parts[2:]))
        if parts[1] == "BEGIN":
            width, height, fmt, size, crc = parts[2:7]
            if fmt not in ("RGB565", "RGB565RLE"):
                raise FrameError(f"unknown format {fmt}")
            header = (int(width), int(height), int(size), int(crc, 16), fmt)
            chunks = {}
        elif parts[1] == "END":
            break
        elif header is not None and len(parts) == 3 and parts[1].isdigit():
            try:
                chunks[int(parts[1])] = base64.b64decode(parts[2])
            except ValueError as exc:  # binascii.Error: a log line landed inside the chunk
                raise FrameError(f"chunk {parts[1]} is damaged: {exc}") from exc
    if header is None:
        raise FrameError("no KIT_SHOT BEGIN line")
    width, height, size, crc, fmt = header
    missing = [i for i in range(len(chunks)) if i not in chunks]
    data = b"".join(chunks[i] for i in sorted(chunks))
    if missing or len(data) != size:
        raise FrameError(f"got {len(data)} of {size} bytes")
    if fmt == "RGB565RLE":
        data = decode_rle(data, width * height)
    if zlib.crc32(data) & 0xFFFFFFFF != crc:
        raise FrameError("CRC mismatch")
    return width, height, data


def rgb565_to_png(width: int, height: int, data: bytes, path: Path) -> None:
    from PIL import Image

    rgb = bytearray(width * height * 3)
    for i in range(width * height):
        value = data[2 * i] | (data[2 * i + 1] << 8)
        r, g, b = (value >> 11) & 0x1F, (value >> 5) & 0x3F, value & 0x1F
        rgb[3 * i] = (r << 3) | (r >> 2)
        rgb[3 * i + 1] = (g << 2) | (g >> 4)
        rgb[3 * i + 2] = (b << 3) | (b >> 2)
    path.parent.mkdir(parents=True, exist_ok=True)
    Image.frombytes("RGB", (width, height), bytes(rgb)).save(path)


def default_path(kit: str, now=None) -> Path:
    """artifacts/shots/<board>/<board>-<stamp>.png (git ignores artifacts/); never reuses a name."""
    now = now or datetime.datetime.now()
    folder = ROOT / "artifacts" / "shots" / kit
    stamp = now.strftime("%Y%m%d-%H%M%S-") + f"{now.microsecond // 1000:03d}"
    path = folder / f"{kit}-{stamp}.png"
    count = 2
    while path.exists():
        path = folder / f"{kit}-{stamp}-{count}.png"
        count += 1
    return path


def capture(device: str) -> list[str]:
    import serial

    connection = kit_host.quiet_serial(serial, device)
    connection.open()
    try:
        connection.reset_input_buffer()
        connection.write(b"\nKIT_SHOT\n")
        connection.flush()
        lines: list[str] = []
        pending = b""
        deadline = time.monotonic() + TIMEOUT_SECONDS
        while time.monotonic() < deadline:
            pending += connection.read(65536)
            *complete, pending = pending.split(b"\n")
            for raw in complete:
                line = raw.decode(errors="replace").strip()
                # Another task's log text can share the line ahead of the frame text.
                at = line.find("KIT_SHOT ")
                if at >= 0:
                    line = line[at:]
                    lines.append(line)
                    if line in ("KIT_SHOT END",) or line.startswith("KIT_SHOT FAIL"):
                        return lines
        raise FrameError("no answer; is the board running firmware that started kit_shot?")
    finally:
        connection.close()


def main(board: str = "", port: str = "", out: str = "") -> int:
    try:
        found = kit_host.resolve(board, port)
        started = time.monotonic()
        width, height, data = decode_frame(capture(found.device))
        path = Path(out) if out else default_path(found.board.name)
        rgb565_to_png(width, height, data, path)
        print(f"Saved {width}x{height} in {time.monotonic() - started:.1f} s: {path}")
        return 0
    except (HostError, FrameError, OSError) as exc:
        print(f"ERROR: {exc}", file=sys.stderr)
        return 1
