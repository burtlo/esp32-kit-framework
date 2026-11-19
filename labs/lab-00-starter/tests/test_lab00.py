"""LAB-00 host tests: kit lab test lab00. A new lab gets a copy of these and grows them.

They check the lab's own rules without hardware. Device behavior is checked by
kit lab run lab00 --board <board>, which runs the scripted walk on a board.
"""
import pathlib
import re
import unittest

import yaml

LAB = pathlib.Path(__file__).resolve().parents[1]
MAIN = LAB / "main"


def sources() -> dict[str, str]:
    return {path.name: path.read_text(encoding="utf-8") for path in MAIN.glob("*.[ch]pp")}


class LabRulesTests(unittest.TestCase):
    def test_lab_yaml_names_this_lab_for_both_boards(self):
        data = yaml.safe_load((LAB / "lab.yaml").read_text(encoding="utf-8"))
        self.assertEqual(data["document"], "kit-lab/v1")
        self.assertEqual(data["name"], "lab00")
        self.assertEqual(set(data["boards"]), {"box3", "tab5"})
        self.assertIn(f'options.lab = "{data["name"]}"', sources()["app_main.cpp"])

    def test_the_lab_uses_the_kits_and_copies_none_of_them(self):
        cmake = (LAB / "CMakeLists.txt").read_text(encoding="utf-8")
        self.assertIn("cmake/kit_project.cmake", cmake)
        components = yaml.safe_load((MAIN / "idf_component.yml").read_text(encoding="utf-8"))["dependencies"]
        self.assertEqual(components["kit_lab"]["path"], "../../../kits/kit_lab")
        for name in sources():
            self.assertFalse(name.startswith(("board", "kit_")), f"{name} looks like a copy of kit code")

    def test_the_walk_ends_with_done_and_checkpoint_names_are_unique(self):
        text = "\n".join(sources().values())
        self.assertIn("kit_lab::wait_for_walk(", text)
        self.assertIn("kit_lab::done()", text)
        names = re.findall(r'"((?:[a-z0-9]+-)*[a-z0-9]+)"', sources()["app_main.cpp"])
        checkpoints = [n for n in names if n == "ready" or n.startswith("pressed")]
        self.assertEqual(len(checkpoints), len(set(checkpoints)))

    def test_shown_text_comes_from_the_copy_header(self):
        """lv_label_set_text gets copy constants, not string literals."""
        for name, text in sources().items():
            for match in re.finditer(r'lv_label_set_text(?:_fmt)?\([^,]+,\s*"', text):
                self.fail(f"{name}: literal text in {match.group(0)}...; put it in the copy header")

    def test_copy_has_no_contractions(self):
        for path in MAIN.glob("*_copy.hpp"):
            for literal in re.findall(r'"([^"]*)"', path.read_text(encoding="utf-8")):
                self.assertNotRegex(literal, r"[A-Za-z]'[A-Za-z]", f"{path.name}: contraction in {literal!r}")

    def test_buttons_are_sized_from_the_touch_minimum(self):
        for name, text in sources().items():
            if "lv_button_create" in text:
                self.assertIn("kit_lab::min_touch()", text, f"{name} makes buttons without kit_lab::min_touch()")


if __name__ == "__main__":
    unittest.main()
