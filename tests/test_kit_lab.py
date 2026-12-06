"""Lab tooling (kitfw/lab.py): discovery, kit new lab, run processing, summaries."""
import json
import pathlib
import subprocess
import sys
import tempfile
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
sys.path.insert(0, str(ROOT / "tests"))

from kitfw import host as kit_host
from kitfw import lab as kit_lab
from kitfw.host_build import build_host_tests, host_test_binary

MEM_LINE = ("I (1200) lab_mem: KIT_MEM phase={phase} detail=0 t=1200 lv_total=32768 lv_free=23142 lv_big=23040 "
            "lv_max_used=8499 lv_used_pct=29 lv_frag_pct=1 dma_total=1 dma_free=1 dma_big=1 int_total=1 "
            "int_free=276480 int_big=1 int_min=276000 psram_total=1 psram_free=16772000 task=main stack_hw=4000")


class DiscoveryTests(unittest.TestCase):
    def test_starter_is_a_kit_lab_for_both_kits(self):
        labs = kit_lab.discover()
        self.assertIn("lab00", labs)
        self.assertEqual(labs["lab00"].boards, ("box3", "tab5"))
        self.assertTrue(kit_lab.is_kit_lab("lab00"))
        self.assertFalse(kit_lab.is_kit_lab("lab99"))


class NewLabTests(unittest.TestCase):
    def test_new_lab_copies_and_renames_the_starter(self):
        with tempfile.TemporaryDirectory() as tmp:
            labs = pathlib.Path(tmp)
            dest = kit_lab.new_lab("lab-42-voice-effects", "Voice effects", labs_dir=labs)
            lab = kit_lab.load_lab(dest / "lab.yaml")
            self.assertEqual((lab.name, lab.lab_id, lab.title), ("lab42", "LAB-42", "Voice effects"))
            self.assertIn("project(lab42_voice_effects)", (dest / "CMakeLists.txt").read_text(encoding="utf-8"))
            self.assertIn('options.lab = "lab42"', (dest / "main/app_main.cpp").read_text(encoding="utf-8"))
            readme = (dest / "README.md").read_text(encoding="utf-8")
            self.assertIn("# LAB-42 Voice effects", readme)
            self.assertNotIn("Starting a new lab", readme)
            self.assertFalse((dest / "build").exists())
            self.assertTrue((dest / "tests/test_lab42.py").is_file())
            self.assertIn('"name"], "lab42"', (dest / "tests/test_lab42.py").read_text(encoding="utf-8"))
            # The renderer's sources follow the renamed files (sim/lab42_sim.cpp).
            sim = (dest / "sim/sim.cmake").read_text(encoding="utf-8")
            self.assertTrue((dest / "sim/lab42_sim.cpp").is_file())
            self.assertIn("/lab42_sim.cpp", sim)
            self.assertNotIn("lab00", sim)

    def test_new_lab_refuses_bad_names_and_taken_numbers(self):
        with tempfile.TemporaryDirectory() as tmp:
            labs = pathlib.Path(tmp)
            with self.assertRaises(kit_lab.KitLabError):
                kit_lab.new_lab("voice-effects", labs_dir=labs)
            kit_lab.new_lab("lab-42-one", labs_dir=labs)
            with self.assertRaises(kit_lab.KitLabError):
                kit_lab.new_lab("lab-42-two", labs_dir=labs)


class LinkLabTests(unittest.TestCase):
    """Labs whose server is the relay (lab.yaml server.link: true) get the board's room and token."""

    def test_link_lab_builds_get_room_and_token(self):
        lab = kit_lab.discover()["lab02"]
        board = kit_host.Board("box-a", "box3", "AA", "home")
        config = {"wifi": {"home": {"ssid": "Net", "password": "pw"}}}
        with tempfile.TemporaryDirectory() as tmp:
            rooms = pathlib.Path(tmp) / "rooms.json"
            saved = kit_lab.LINK_ROOMS
            kit_lab.LINK_ROOMS = rooms
            try:
                lines = kit_lab.network_lines(lab, config, board)
                again = kit_lab.network_lines(lab, config, board)
            finally:
                kit_lab.LINK_ROOMS = saved
            token = kit_lab.link_token("box-a", rooms)
        self.assertIn('CONFIG_LAB_LINK_ROOM="box-a"', lines)
        self.assertIn(f'CONFIG_LAB_LINK_TOKEN="{token}"', lines)
        self.assertEqual(lines, again)  # made once, then kept

    def test_other_network_labs_get_no_link_lines(self):
        lab = kit_lab.discover()["lab02"]
        plain = kit_lab.KitLab(**{**lab.__dict__, "server": {"port": 8790}})
        board = kit_host.Board("box-a", "box3", "AA", "home")
        lines = kit_lab.network_lines(plain, {"wifi": {"home": {"ssid": "N", "password": "p"}}}, board)
        self.assertFalse(any("LAB_LINK" in line for line in lines))


class RunProcessingTests(unittest.TestCase):
    def _frame_lines(self) -> list[str]:
        build_host_tests(self)
        frame = subprocess.run([host_test_binary("kit_probe_test"), "frame"], cwd=ROOT, text=True,
                               stdout=subprocess.PIPE, check=True).stdout.splitlines()
        return [line for line in frame if not line.startswith("EXPECT")]

    def _run_dir(self, root: pathlib.Path) -> pathlib.Path:
        frame = self._frame_lines()
        lines = ["I (900) kit_lab: LAB_READY lab=lab00 build=abc board=box3 width=320 height=240",
                 MEM_LINE.format(phase="ready"),
                 "KIT_SHOT INFO seq=0 controller=lab00 label=ready board=box3 build=abc uptime_ms=1",
                 # A log line from another task can share a line with frame text.
                 frame[0], "I (1) other: noise " + frame[1], *frame[2:],
                 "I (1300) kit_lab: LAB_CHECKPOINT name=ready",
                 MEM_LINE.format(phase="pressed-1"),
                 "I (1400) kit_lab: LAB_CHECKPOINT name=pressed-1 screenshot=missed",
                 "I (1500) kit_lab: LAB_DONE lab=lab00"]
        run_dir = root / "lab00" / "20261110-000000-box-a"
        run_dir.mkdir(parents=True)
        (run_dir / "serial.log").write_text("\n".join(lines) + "\n", encoding="utf-8")
        info = {"lab": "lab00", "lab_id": "LAB-00", "title": "Lab starter", "run_id": run_dir.name, "board": "box-a",
                "type": "box3", "target": "esp32s3", "commit": "abc", "started_utc": "2026-11-10T00:00:00+00:00",
                "finished": True}
        info.update(kit_lab.process_run(run_dir))
        (run_dir / "run.json").write_text(json.dumps(info), encoding="utf-8")
        return run_dir

    def test_frames_memory_and_checkpoints_come_out_of_the_log(self):
        with tempfile.TemporaryDirectory() as tmp:
            run_dir = self._run_dir(pathlib.Path(tmp))
            info = json.loads((run_dir / "run.json").read_text(encoding="utf-8"))
            self.assertEqual(info["shots"], ["ready.png"])
            self.assertEqual(info["shot_failures"], [])
            self.assertEqual(info["mem_samples"], 2)
            self.assertEqual(info["checkpoints"], ["ready", "pressed-1"])
            self.assertTrue((run_dir / "shots/ready.png").is_file())
            mem = (run_dir / "mem.csv").read_text(encoding="utf-8").splitlines()
            self.assertEqual(len(mem), 3)

    def test_summary_and_promote(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = pathlib.Path(tmp)
            run_dir = self._run_dir(root / "runs")
            text = kit_lab.summary_text(run_dir)
            self.assertIn("| ready | 270.0 | 269.5 | 16378.9 | 22.6 | 22.5 | 8.3 |", text)
            self.assertIn("Lowest internal free: 270.0 KB.", text)
            lab = kit_lab.discover()["lab00"]
            path = kit_lab.promote(lab, notes="Looks fine.", runs_dir=root / "runs", evidence_dir=root / "evidence")
            self.assertEqual(path, root / "evidence/lab-00/summaries/20261110-000000-box-a.md")
            promoted = path.read_text(encoding="utf-8")
            self.assertIn("![ready](20261110-000000-box-a/ready.png)", promoted)
            self.assertIn("Looks fine.", promoted)
            self.assertTrue((path.parent / "20261110-000000-box-a/ready.png").is_file())

    def test_a_missing_lvgl_pool_reads_as_empty(self):
        with tempfile.TemporaryDirectory() as tmp:
            run_dir = self._run_dir(pathlib.Path(tmp))
            csv_path = run_dir / "mem.csv"
            csv_path.write_text(csv_path.read_text(encoding="utf-8").replace(",32768,", ",0,"), encoding="utf-8")
            text = kit_lab.summary_text(run_dir)
            self.assertIn("| ready | 270.0 | 269.5 | 16378.9 | - | - | - |", text)
            self.assertIn("no LVGL pool", text)

    def test_power_lines_become_a_csv_and_summary_tables(self):
        with tempfile.TemporaryDirectory() as tmp:
            run_dir = self._run_dir(pathlib.Path(tmp))
            log = run_dir / "serial.log"
            power = ["I (10) lab23: KIT_POWER step=screen-80 source=ina226 ma=410 ma_min=400 ma_max=420 mv=7800 n=80 "
                     "pack=1 saved=1",
                     "I (20) lab23: KIT_POWER step=screen-80 source=ina226 ma=3 ma_min=0 ma_max=6 mv=7800 n=80 pack=0 "
                     "saved=0",
                     "I (30) lab23: KIT_POWER step=wifi-none skipped=wifi saved=0",
                     "I (40) lab23: KIT_POWER step=cpu-80 source=none saved=0"]
            log.write_text(log.read_text(encoding="utf-8") + "".join(line + chr(10) for line in power),
                           encoding="utf-8")
            info = kit_lab.process_run(run_dir)
            self.assertEqual(info["power_steps"], 4)
            info.update({"lab": "lab23", "lab_id": "LAB-23", "title": "Power draw", "run_id": run_dir.name,
                         "board": "tab-a", "type": "tab5", "target": "esp32p4", "commit": "abc",
                         "started_utc": "2026-11-14T00:00:00+00:00", "finished": True})
            (run_dir / "run.json").write_text(json.dumps(info), encoding="utf-8")
            text = kit_lab.summary_text(run_dir)
            self.assertIn("## Power, saved on the board (last unplugged run)", text)
            self.assertIn("| screen-80 | 410 | 400 | 420 | 7800 |  |", text)
            self.assertIn("| screen-80 | 3 | 0 | 6 | 7800 | pack not the supply (on USB?) |", text)
            self.assertIn("| wifi-none | - | - | - | - | skipped (wifi) |", text)
            self.assertIn("| cpu-80 | - | - | - | - | no meter on this board: read a USB meter |", text)

    def test_runs_without_power_lines_have_no_power_section(self):
        with tempfile.TemporaryDirectory() as tmp:
            run_dir = self._run_dir(pathlib.Path(tmp))
            self.assertFalse((run_dir / "power.csv").exists())
            self.assertNotIn("## Power", kit_lab.summary_text(run_dir))


def _write_variant_run(base: pathlib.Path, variant: str, commit: str, frame_avg_us: int, int_free: int) -> pathlib.Path:
    """A finished run of one variant, as kit_lab.run leaves it, without a board."""
    count = len(list((base / "lab01").glob("*"))) if (base / "lab01").is_dir() else 0
    run_dir = base / "lab01" / f"20261115-1200{count:02d}-box-a-{variant}"
    run_dir.mkdir(parents=True)
    log = "\n".join([
        MEM_LINE.format(phase="carousel-swipe").replace("int_free=276480", f"int_free={int_free}"),
        f"I (1) lab01: KIT_FRAME mark=carousel-swipe cycle=1 window_ms=3000 frames=10 slow=1 frame_avg_us={frame_avg_us} "
        "frame_max_us=40000 frame_max_wait_us=1000 wait_avg_us=500 gap_max_us=30000 flushes=30 pixels=100000",
        "I (1) lab01: KIT_FRAME mark=_between cycle=1 window_ms=900 frames=50 slow=40 frame_avg_us=90000 "
        "frame_max_us=90000 frame_max_wait_us=1000 wait_avg_us=500 gap_max_us=30000 flushes=1 pixels=1",
        "I (2) lab01: LAB_METRIC name=alloc_ns_per_op value=850 unit=ns",
        "I (3) lab01_alloc: LAB_METRIC name=lvgl_peak_end value=40960 unit=bytes",
        "I (4) lab01: LAB_CHECKPOINT name=carousel-swipe",
    ]) + "\n"
    (run_dir / "serial.log").write_text(log, encoding="utf-8")
    info = {"lab": "lab01", "lab_id": "LAB-01", "title": "LVGL memory placement", "run_id": run_dir.name,
            "board": "box-a", "type": "box3", "target": "esp32s3", "commit": commit,
            "started_utc": "2026-11-15T12:00:00+00:00", "finished": True, "variant": variant}
    info.update(kit_lab.process_run(run_dir))
    (run_dir / "run.json").write_text(json.dumps(info), encoding="utf-8")
    return run_dir


class VariantTests(unittest.TestCase):
    def test_lab01_lists_its_variants_and_each_builds_apart(self):
        lab = kit_lab.get("lab01")
        self.assertEqual(lab.variants, ("builtin-int", "pool-psram", "psram-first", "clib"))
        self.assertEqual(lab.build_dir("box3").name, "box3")
        self.assertEqual(lab.build_dir("box3", "clib").name, "box3-clib")
        self.assertTrue(lab.variant_defaults("clib").is_file())
        self.assertIsNone(lab.variant_defaults(""))
        with self.assertRaises(kit_lab.KitLabError):
            lab.variant_defaults("nope")

    def test_a_variant_needs_its_defaults_file(self):
        with tempfile.TemporaryDirectory() as tmp:
            folder = pathlib.Path(tmp) / "lab-99-x"
            folder.mkdir()
            (folder / "lab.yaml").write_text("document: kit-lab/v1\nname: lab99\nvariants: [fast]\n",
                                             encoding="utf-8")
            with self.assertRaises(kit_lab.KitLabError):
                kit_lab.load_lab(folder / "lab.yaml")
            (folder / "variants").mkdir()
            (folder / "variants/fast.defaults").write_text("CONFIG_X=y\n", encoding="utf-8")
            self.assertEqual(kit_lab.load_lab(folder / "lab.yaml").variants, ("fast",))

    def test_metrics_frames_and_the_matrix_table(self):
        lab = kit_lab.get("lab01")
        with tempfile.TemporaryDirectory() as tmp:
            base = pathlib.Path(tmp)
            _write_variant_run(base, "builtin-int", "abc1234", 30000, 100000)
            fast = _write_variant_run(base, "psram-first", "abc1234", 32000, 140000)
            info = json.loads((fast / "run.json").read_text(encoding="utf-8"))
            self.assertEqual([m["name"] for m in info["metrics"]], ["alloc_ns_per_op", "lvgl_peak_end"])
            frames = json.loads((fast / "frames.json").read_text(encoding="utf-8"))
            self.assertEqual(list(frames["marks"]), ["carousel-swipe"], "_ marks only reset the window")
            summary = kit_lab.summary_text(fast)
            self.assertIn("- Variant: psram-first", summary)
            self.assertIn("| alloc_ns_per_op | 850 | ns |", summary)
            runs = kit_lab.latest_variant_runs(lab, base)
            self.assertEqual(list(runs), ["builtin-int", "psram-first"])
            table = kit_lab.matrix_table(lab, runs)
            self.assertIn("| | builtin-int | psram-first |", table)
            self.assertIn("| carousel-swipe | 30.0 (1) | 32.0 (1) |", table)
            self.assertIn("| Internal free, lowest | 97.7 | 136.7 |", table)
            self.assertIn("| lvgl_peak_end | 40960 bytes | 40960 bytes |", table)
            self.assertNotIn("different commits", table)
            _write_variant_run(base, "clib", "def5678", 31000, 90000)
            self.assertIn("different commits", kit_lab.matrix_table(lab, kit_lab.latest_variant_runs(lab, base)))


if __name__ == "__main__":
    unittest.main()
