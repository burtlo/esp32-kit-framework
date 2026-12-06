"""LAB-02 host tests: kit lab test lab02. A new lab gets a copy of these and grows them.

They check the lab's own rules without hardware. Device behavior is checked by
kit lab run lab02 --board <board>, which runs the scripted walk on a board.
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
        self.assertEqual(data["name"], "lab02")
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
        checkpoints = [n for n in names if n in ("joining", "linked", "not-linked", "no-wifi", "no-link")]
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


class LinkTests(unittest.TestCase):
    def test_the_board_answers_what_the_fake_board_answers(self):
        """Pages written against templates/relay/fake_board.py work with this lab on a board."""
        relay = LAB.parents[1] / "templates/relay"
        fake = (relay / "fake_board.py").read_text(encoding="utf-8")
        app = sources()["app_main.cpp"]
        for kind in ("pong", "hello", "ack", "echo"):
            self.assertIn(f'"type": "{kind}"', fake)
            self.assertIn(f'{{"type":"{kind}"', app)

    def test_room_and_token_come_from_the_build(self):
        data = yaml.safe_load((LAB / "lab.yaml").read_text(encoding="utf-8"))
        self.assertTrue(data["server"]["link"])
        self.assertEqual(data["server"]["path"], "templates/relay/relay.py")
        kconfig = (MAIN / "Kconfig.projbuild").read_text(encoding="utf-8")
        for name in ("LAB_LINK_ROOM", "LAB_LINK_TOKEN"):
            self.assertIn(f"config {name}", kconfig)
            self.assertIn(f"CONFIG_{name}", sources()["app_main.cpp"])


if __name__ == "__main__":
    unittest.main()
