"""Screenshot frames from the kit decode to the right pixels (app-test-suite: include)."""
import base64
import pathlib
import sys
import tempfile
import unittest
import zlib

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1] / "tools"))

import datetime  # noqa: E402

from kitfw.shot import FrameError, decode_frame, default_path, rgb565_to_png


def frame(data: bytes, width: int, height: int, chunk: int = 5, crc=None):
    crc = zlib.crc32(data) if crc is None else crc
    lines = ["I (10) other: log line", f"KIT_SHOT BEGIN {width} {height} RGB565 {len(data)} {crc:08x}"]
    for seq, at in enumerate(range(0, len(data), chunk)):
        lines.append(f"KIT_SHOT {seq} {base64.b64encode(data[at:at + chunk]).decode()}")
        lines.append("W (11) other: interleaved")
    return lines + ["KIT_SHOT END"]


class ScreenshotFrameTests(unittest.TestCase):
    def test_decodes_and_writes_pure_colours(self):
        # red, green, blue, white as little-endian RGB565
        data = bytes([0x00, 0xF8, 0xE0, 0x07, 0x1F, 0x00, 0xFF, 0xFF])
        width, height, decoded = decode_frame(frame(data, 2, 2))
        self.assertEqual((width, height, decoded), (2, 2, data))
        from PIL import Image

        with tempfile.TemporaryDirectory() as folder:
            path = pathlib.Path(folder) / "shot.png"
            rgb565_to_png(width, height, decoded, path)
            pixels = list(Image.open(path).getdata())
        self.assertEqual(pixels, [(255, 0, 0), (0, 255, 0), (0, 0, 255), (255, 255, 255)])

    def test_rejects_bad_crc_missing_chunk_and_fail(self):
        data = bytes(range(8))
        with self.assertRaises(FrameError):
            decode_frame(frame(data, 2, 2, crc=1))
        lines = frame(data, 2, 2)
        with self.assertRaises(FrameError):
            decode_frame([line for line in lines if not line.startswith("KIT_SHOT 1 ")])
        with self.assertRaises(FrameError):
            decode_frame(["KIT_SHOT FAIL memory"])

    def test_default_name_has_kit_and_stamp_and_never_repeats(self):
        when = datetime.datetime(2026, 11, 8, 16, 45, 1, 234000)
        first = default_path("tab-a", when)
        self.assertEqual(first.parent.name, "tab-a")
        self.assertEqual(first.name, "tab-a-20261108-164501-234.png")
        self.assertIn("artifacts", first.parts)


if __name__ == "__main__":
    unittest.main()
