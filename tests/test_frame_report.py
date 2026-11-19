import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))

from kitfw import frame_report

LOG = """\
I (100) kit_frame: KIT_FRAME mark=inbox_playing cycle=1 window_ms=3000 frames=10 slow=2 frame_avg_us=20000 frame_max_us=60000 frame_max_wait_us=9000 wait_avg_us=3000 gap_max_us=40000 flushes=20 pixels=200000
I (100) kit_frame: KIT_FRAME_SLOW mark=inbox_playing cycle=1 rank=1 frame_us=60000 wait_us=9000 layout_us=1200 at_ms=420 pixels=76800 flushes=3 areas=2 box=0,0,319,239 big1=0,40,319,199 big2=6,7,125,126
I (100) kit_frame: KIT_FRAME_SLOW mark=inbox_playing cycle=1 rank=2 frame_us=35000 wait_us=4000 layout_us=300 at_ms=900 pixels=14400 flushes=1 areas=1 box=6,7,125,126 big1=6,7,125,126 big2=0,0,0,0
I (200) kit_frame: KIT_FRAME mark=roster cycle=1 window_ms=1000 frames=5 slow=0 frame_avg_us=8000 frame_max_us=9000 frame_max_wait_us=1000 wait_avg_us=500 gap_max_us=30000 flushes=5 pixels=50000
"""


class FrameReportTests(unittest.TestCase):
    def test_slow_lines_do_not_count_as_windows(self):
        report = frame_report.parse(LOG)
        self.assertEqual(len(report["windows"]), 2)
        self.assertEqual(report["marks"]["inbox_playing"]["slow"], 2)

    def test_slow_frames_parse_slowest_first(self):
        slow = frame_report.parse(LOG)["slow"]
        self.assertEqual([f["frame_us"] for f in slow], [60000, 35000])
        first = slow[0]
        self.assertEqual(first["layout_us"], 1200)
        self.assertEqual(first["areas"], 2)
        self.assertEqual(first["big1"], [0, 40, 319, 199])

    def test_markdown_lists_slowest_frames(self):
        text = frame_report.markdown(frame_report.parse(LOG))
        self.assertIn("### Slowest frames", text)
        self.assertIn("| inbox_playing | 60.0 | 9.0 | 1.2 | 420 | 76800 | 3 | 2 | 320x160 at 0,40 | 320x240 at 0,0 |", text)

    def test_old_logs_without_slow_lines_still_parse(self):
        text = "\n".join(line for line in LOG.splitlines() if "KIT_FRAME_SLOW" not in line)
        report = frame_report.parse(text)
        self.assertEqual(report["slow"], [])
        self.assertNotIn("Slowest frames", frame_report.markdown(report))


if __name__ == "__main__":
    unittest.main()
