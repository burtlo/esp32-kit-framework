"""Memory report (kitfw/mem_report.py): lowest points, and the lowest-point leak rule."""
import contextlib
import io
import pathlib
import sys
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))

from kitfw import mem_report


def line(phase, cycle, int_free, psram_free=8000000, lv_free=20000):
    return (f"I (1) app: KIT_MEM phase={phase} detail={cycle} t=1 lv_total=32768 lv_free={lv_free} lv_big=1 "
            f"int_free={int_free} int_big=1 int_min=1 dma_free=1 psram_free={psram_free} task=main stack_hw=900")


def log(lows):
    """Two samples per cycle: a dip (the low) and a recovered end value."""
    out = []
    for cycle, low in enumerate(lows):
        out += [line("busy", cycle, low), line("end", cycle, low + 20000)]
    return "\n".join(out)


class MemReportTests(unittest.TestCase):
    def test_lowest_per_phase(self):
        data = mem_report.report(mem_report.parse(log([100000, 90000])))
        self.assertEqual(data["phases"]["busy"]["int_free"], 90000)
        self.assertEqual(data["phases"]["end"]["int_free"], 110000)
        self.assertTrue(data["lv_pool"])

    def test_steady_lows_do_not_leak(self):
        data = mem_report.report(mem_report.parse(log([100000, 99000, 100000, 99800, 100100, 99900])))
        self.assertFalse(data["leaks"]["int_free"]["leaking"])

    def test_lows_that_keep_falling_leak(self):
        data = mem_report.report(mem_report.parse(log([100000, 99000, 98000, 96000, 94000, 92000])))
        self.assertTrue(data["leaks"]["int_free"]["leaking"])
        self.assertLess(data["leaks"]["int_free"]["slope"], -512)

    def test_one_deep_dip_is_not_a_leak(self):
        data = mem_report.report(mem_report.parse(log([100000, 100000, 100000, 60000, 100000, 100000])))
        self.assertFalse(data["leaks"]["int_free"]["leaking"])

    def test_markdown_and_exit_code(self):
        path = ROOT / "build" / "test-mem.log"
        path.parent.mkdir(exist_ok=True)
        path.write_text(log([100000, 99000, 98000, 96000, 94000, 92000]), encoding="utf-8")
        with contextlib.redirect_stdout(io.StringIO()) as out:
            self.assertEqual(mem_report.main([str(path)]), 1)
        self.assertIn("| int_free | -2000.0 | yes |", out.getvalue())
        path.write_text(log([100000, 100000, 100000, 100000]), encoding="utf-8")
        with contextlib.redirect_stdout(io.StringIO()):
            self.assertEqual(mem_report.main([str(path)]), 0)


if __name__ == "__main__":
    unittest.main()
