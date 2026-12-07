"""PC renderer (kitfw/sim.py, kitfw/sim_diff.py): frame hashes, per-board baselines, before-and-after diffs."""
import json
import pathlib
import sys
import tempfile
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))

from kitfw import sim, sim_diff

OUTPUT = (
    "noise\n"
    "SIM_SHOT name=home file=/t/home.rgb565 width=320 height=240 hash=0a0b0c0d pool_used=9000 "
    "pool_biggest=200000 pool_frag=3\n"
    "SIM_SHOT name=settings file=/t/settings.rgb565 width=320 height=240 hash=11112222 pool_used=9100 "
    "pool_biggest=199000 pool_frag=4\n"
)


class FrameHashTests(unittest.TestCase):
    def test_frame_lines_keep_scene_hash_and_pool(self):
        lines = sim.frame_lines(OUTPUT)
        self.assertEqual(lines[0], "home hash=0a0b0c0d pool_used=9000 pool_biggest=200000 pool_frag=3")
        self.assertEqual(sim.hashes("\n".join(lines)), {"home": "0a0b0c0d", "settings": "11112222"})

    def test_changed_new_and_missing_scenes(self):
        baseline = "home hash=0a0b0c0d\nsettings hash=11112222\nabout hash=33334444\n"
        current = "home hash=0a0b0c0d\nsettings hash=99999999\nwifi hash=55556666\n"
        self.assertEqual(sim.changed_scenes(baseline, current),
                         [("about", "missing"), ("settings", "changed"), ("wifi", "new")])
        self.assertEqual(sim.changed_scenes(baseline, baseline), [])

    def test_baseline_is_per_board(self):
        folder = pathlib.Path("/p/app")
        self.assertEqual(sim.baseline_path(folder, "tab5"), folder / "sim" / "frames.tab5.txt")

    def test_a_project_folder_with_sim_is_found_by_path(self):
        with tempfile.TemporaryDirectory() as tmp:
            app = pathlib.Path(tmp) / "my-app"
            (app / "sim").mkdir(parents=True)
            (app / "sim" / "sim.cmake").write_text("", encoding="utf-8")
            self.assertEqual(sim.lab_folder(str(app)), app.resolve())
            self.assertFalse(sim.is_lab(app))

    def test_the_starter_lab_is_found_by_short_name(self):
        self.assertTrue(sim.is_lab(sim.lab_folder("lab00")))


class OverflowTests(unittest.TestCase):
    """A label that does not fit its parent or the screen fails the render, with or without a baseline."""

    def _finish(self, overflow: str) -> int:
        with tempfile.TemporaryDirectory() as tmp:
            out = pathlib.Path(tmp)
            (out / "frames.txt").write_text("home hash=0a0b0c0d\n", encoding="utf-8")
            (out / "overflow.txt").write_text(overflow, encoding="utf-8")
            return sim.finish(out, out, "", save=False, check=False, compare=None)

    def test_overflow_lines_are_read_from_the_renderer(self):
        line = 'SIM_OVERFLOW name=ready text="Count every" label=-21,105,176,122 inside=12,92,143,135'
        self.assertEqual(sim.OVERFLOW_RE.findall("noise\n" + line + "\n"), [line[len("SIM_OVERFLOW "):]])

    def test_overflow_fails_and_none_passes(self):
        self.assertEqual(self._finish('name=ready text="Count" label=-21,105,176,122 inside=12,92,143,135\n'), 1)
        self.assertEqual(self._finish(""), 0)


class DiffTests(unittest.TestCase):
    def setUp(self):
        from PIL import Image
        self.Image = Image
        self.tmp = tempfile.TemporaryDirectory()
        base = pathlib.Path(self.tmp.name)
        self.before, self.after = base / "before", base / "after"
        self.before.mkdir()
        self.after.mkdir()
        grey = Image.new("RGB", (32, 24), (50, 50, 50))
        for folder in (self.before, self.after):
            grey.save(folder / "same.png")
            grey.save(folder / "contact-sheet.png")  # never a scene
        grey.save(self.before / "moved.png")
        moved = grey.copy()
        for x in range(20, 25):
            moved.putpixel((x, 4), (255, 255, 255))
        moved.save(self.after / "moved.png")
        grey.save(self.before / "gone.png")
        grey.save(self.after / "added.png")

    def tearDown(self):
        self.tmp.cleanup()

    def test_statuses_box_and_pixels(self):
        results = {r.name: r for r in sim_diff.compare(self.before, self.after)}
        self.assertEqual({n: r.status for n, r in results.items()},
                         {"same": "same", "moved": "changed", "gone": "missing", "added": "new"})
        moved = results["moved"]
        self.assertEqual((moved.changed_pixels, moved.box, moved.total_pixels), (5, [20, 4, 25, 5], 32 * 24))
        self.assertEqual(moved.picture, "compare-moved.png")

    def test_report_files(self):
        sim_diff.compare(self.before, self.after)
        out = self.after / "diff"
        picture = self.Image.open(out / "compare-moved.png")
        self.assertGreater(picture.size[0], 3 * 32)  # before | after | diff
        summary = json.loads((out / "summary.json").read_text(encoding="utf-8"))
        self.assertEqual(len(summary["scenes"]), 4)
        page = (out / "report.html").read_text(encoding="utf-8")
        self.assertIn("compare-moved.png", page)
        self.assertIn("1 changed", page)

    def test_diff_marks_changed_pixels(self):
        old = self.Image.open(self.before / "moved.png")
        new = self.Image.open(self.after / "moved.png")
        changed, box, picture = sim_diff.diff_images(old, new)
        self.assertEqual(picture.getpixel((22, 4)), sim_diff.MARK)
        self.assertNotEqual(picture.getpixel((0, 0)), sim_diff.MARK)

    def test_check_fails_on_any_difference(self):
        self.assertEqual(sim_diff.main([str(self.before), str(self.after), "--check"]), 1)
        self.assertEqual(sim_diff.main([str(self.before), str(self.before), "--check",
                                        "--out", str(self.after / "same-out")]), 0)

    def test_scene_names_are_escaped_in_the_report(self):
        self.Image.new("RGB", (4, 4)).save(self.after / "a&b.png")
        sim_diff.compare(self.before, self.after)
        page = (self.after / "diff" / "report.html").read_text(encoding="utf-8")
        self.assertIn("a&amp;b", page)


if __name__ == "__main__":
    unittest.main()
