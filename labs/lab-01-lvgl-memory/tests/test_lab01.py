"""LAB-01 host tests: kit lab test lab01.

They check the lab's own rules and its variants without hardware. Device behavior is
checked by kit lab matrix lab01 --board <board>.
"""
import pathlib
import re
import sys
import unittest

import yaml

LAB = pathlib.Path(__file__).resolve().parents[1]
MAIN = LAB / "main"
ROOT = LAB.parents[1]

# What each variant must set: LVGL's malloc choice and the lab's matching allocator.
EXPECTED = {
    "builtin-int": ("CONFIG_LV_USE_BUILTIN_MALLOC=y", "CONFIG_LAB01_ALLOC_BUILTIN=y"),
    "pool-psram": ("CONFIG_LV_USE_CUSTOM_MALLOC=y", "CONFIG_LAB01_ALLOC_POOL_PSRAM=y"),
    "psram-first": ("CONFIG_LV_USE_CUSTOM_MALLOC=y", "CONFIG_LAB01_ALLOC_PSRAM_FIRST=y"),
    "clib": ("CONFIG_LV_USE_CLIB_MALLOC=y", "CONFIG_LAB01_ALLOC_CLIB=y"),
}


def sources() -> dict[str, str]:
    return {path.name: path.read_text(encoding="utf-8") for path in MAIN.glob("*.[ch]pp")}


def manifest() -> dict:
    return yaml.safe_load((LAB / "lab.yaml").read_text(encoding="utf-8"))


class LabRulesTests(unittest.TestCase):
    def test_lab_yaml_names_this_lab_for_the_box3(self):
        data = manifest()
        self.assertEqual(data["document"], "kit-lab/v1")
        self.assertEqual(data["name"], "lab01")
        self.assertEqual(data["boards"], ["box3"])
        self.assertIn(f'options.lab = "{data["name"]}"', sources()["app_main.cpp"])

    def test_the_runner_loads_the_lab_and_its_variants(self):
        sys.path.insert(0, str(ROOT / "tools"))
        from kitfw import lab as kit_lab
        lab = kit_lab.load_lab(LAB / "lab.yaml")
        self.assertEqual(lab.variants, tuple(EXPECTED))
        self.assertNotEqual(lab.build_dir("box3", "clib"), lab.build_dir("box3", "pool-psram"))
        with self.assertRaises(kit_lab.KitLabError):
            lab.variant_defaults("no-such-variant")

    def test_each_variant_sets_one_allocator_and_its_lvgl_choice(self):
        for variant, needed in EXPECTED.items():
            text = (LAB / "variants" / f"{variant}.defaults").read_text(encoding="utf-8")
            for line in needed:
                self.assertIn(line, text, f"{variant} lacks {line}")
            chosen = re.findall(r"^CONFIG_LAB01_ALLOC_\w+=y", text, re.MULTILINE)
            self.assertEqual(len(chosen), 1, f"{variant} picks {chosen}")

    def test_the_plain_build_is_the_box3_baseline(self):
        """Without VARIANT the lab builds the BOX-3 baseline the results compare against
        (the board's defaults, then the lab's)."""
        lab = (ROOT / "boards/box3/sdkconfig.defaults").read_text(encoding="utf-8") +             (LAB / "sdkconfig.defaults").read_text(encoding="utf-8")
        for line in ("CONFIG_LAB01_ALLOC_BUILTIN=y", "CONFIG_LV_MEM_SIZE=32768", "CONFIG_SPIRAM_SPEED_80M=y",
                     "CONFIG_SPIRAM_MALLOC_RESERVE_INTERNAL=65536"):
            self.assertIn(line, lab)

    def test_draw_buffers_are_the_baseline(self):
        main = sources()["app_main.cpp"]
        self.assertIn("options.drawLines = 40;", main)
        self.assertIn("options.doubleBuffer = true;", main)

    def test_custom_hooks_cover_everything_lvgl_calls(self):
        text = sources()["lab01_alloc.cpp"]
        for hook in ("lv_mem_init", "lv_mem_deinit", "lv_mem_add_pool", "lv_mem_remove_pool", "lv_malloc_core",
                     "lv_realloc_core", "lv_free_core", "lv_mem_monitor_core", "lv_mem_test_core"):
            self.assertRegex(text, rf"\b{hook}\(", f"lab01_alloc.cpp does not define {hook}")
        self.assertIn("WHOLE_ARCHIVE", (MAIN / "CMakeLists.txt").read_text(encoding="utf-8"))

    def test_the_lab_uses_the_kits_and_copies_none_of_them(self):
        cmake = (LAB / "CMakeLists.txt").read_text(encoding="utf-8")
        self.assertIn("cmake/kit_project.cmake", cmake)
        components = yaml.safe_load((MAIN / "idf_component.yml").read_text(encoding="utf-8"))["dependencies"]
        self.assertTrue({"kit_lab", "kit_ui", "kit_board", "kit_probe"} <= set(components))
        for name in sources():
            self.assertFalse(name.startswith(("board", "kit_")),
                             f"{name} looks like a copy of kit code")

    def test_walk_ends_with_done_and_step_names_are_unique(self):
        main = sources()["app_main.cpp"]
        self.assertIn("kit_lab::wait_for_walk(", main)
        self.assertIn("kit_lab::done()", main)
        steps = re.findall(r'(?:finish_step|cross_fade\([^;]*?,|go\([^;]*?,)\s*\(?"([a-z-]+)"', main)
        self.assertGreaterEqual(len(steps), 8, steps)
        self.assertEqual(len(steps), len(set(steps)), "step names become checkpoint names; keep them unique")

    def test_no_transform_layers(self):
        """Only the card zoom measures a transform layer, on purpose, and only where the pool can hold it."""
        for name, text in sources().items():
            if name == "lab01_transitions.cpp":
                continue
            self.assertNotRegex(text, r"transform_(scale|rotation|width|height)", f"{name} uses a transform layer")

    def test_metric_lines_match_the_runner(self):
        sys.path.insert(0, str(ROOT / "tools"))
        from kitfw import lab as kit_lab
        text = "\n".join(sources().values())
        lines = re.findall(r'"(LAB_METRIC [^"]*)"', text)
        self.assertTrue(lines)
        for line in lines:
            sample = re.sub(r"%[-0-9]*(?:ll|l)?[dusf]", "7", line).replace("%s", "end")
            self.assertRegex(sample, kit_lab.METRIC_RE, f"kit_lab would not read {line!r}")

    def test_shown_text_comes_from_the_copy_header(self):
        for name, text in sources().items():
            for match in re.finditer(r'lv_label_set_text(?:_static|_fmt)?\([^,]+,\s*"', text):
                self.fail(f"{name}: literal text in {match.group(0)}...; put it in lab01_copy.hpp")

    def test_copy_has_no_contractions(self):
        for literal in re.findall(r'"([^"]*)"', (MAIN / "lab01_copy.hpp").read_text(encoding="utf-8")):
            self.assertNotRegex(literal, r"[A-Za-z]'[A-Za-z]", f"contraction in {literal!r}")


if __name__ == "__main__":
    unittest.main()
