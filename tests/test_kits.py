"""Kit tests: each kit's host checks on real LVGL (32-bit), and the rules every kit keeps.

Rules:
- each kit is one ESP-IDF component, kits/kit_<name>/, with a semantic version in idf_component.yml
  and a CHANGELOG.md entry for it;
- kits are layered (LAYERS, lowest first): a kit requires only kits below it, and its
  idf_component.yml lists each kit it requires as a path: dependency, so it works on its own;
- a kit includes another kit's header only when it requires that kit, and never lab or app code;
- each board type is boards/<type>/ with board.yaml, sdkconfig.defaults and kit_board_<type>;
- the plain C++ kits (core, sound) include no ESP-IDF, FreeRTOS or LVGL header in their main header.
"""
import base64
import pathlib
import re
import subprocess
import sys
import unittest

import yaml

ROOT = pathlib.Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))

from kitfw.host_build import build_host_tests, host_test_binary  # noqa: E402
from kitfw import shot as kit_shot  # noqa: E402

KITS = ROOT / "kits"
BOARDS = ROOT / "boards"
INCLUDE = re.compile(r'^\s*#\s*include\s*[<"]([^>"]+)[>"]', re.MULTILINE)
SOURCE_SUFFIXES = {".hpp", ".h", ".cpp", ".c"}
# Lowest first. A kit may require only kits to its left; board components sit with kit_board.
LAYERS = ["kit_core", "kit_sound", "kit_net", "kit_ui", "kit_link", "kit_board", "kit_probe", "kit_lab", "kit_lab_net"]


def kits() -> list[pathlib.Path]:
    """kits/kit_<name>/ folders (those with an idf_component.yml)."""
    return sorted(p.parent for p in KITS.glob("kit_*/idf_component.yml"))


def board_components() -> list[pathlib.Path]:
    return sorted(p.parent for p in BOARDS.glob("*/kit_board_*/idf_component.yml"))


def components() -> list[pathlib.Path]:
    return kits() + board_components()


def layer(name: str) -> float:
    """A board component sits just above kit_board: it implements kit_board's header."""
    return LAYERS.index("kit_board") + 0.5 if name.startswith("kit_board_") else LAYERS.index(name)


def required_kits(component: pathlib.Path) -> set[str]:
    """Kits named in the component's CMakeLists (REQUIRES / PRIV_REQUIRES), not the board placeholder."""
    cmake = re.sub(r"#.*", "", (component / "CMakeLists.txt").read_text(encoding="utf-8"))
    return {name for name in re.findall(r"\b(kit_[a-z0-9_]+)\b", cmake)
            if (KITS / name).is_dir() and name != component.name}


def manifest(component: pathlib.Path) -> dict:
    return yaml.safe_load((component / "idf_component.yml").read_text(encoding="utf-8"))


def headers_of(component: pathlib.Path) -> set[str]:
    return {p.name for p in (component / "include").glob("*.h*")}


class KitHostTests(unittest.TestCase):
    def run_binary(self, name, *args):
        build_host_tests(self)
        return subprocess.run([host_test_binary(name), *args], cwd=ROOT, text=True,
                              stdout=subprocess.PIPE, stderr=subprocess.STDOUT)

    def test_core(self):
        result = self.run_binary("kit_core_test")
        self.assertEqual(result.returncode, 0, result.stdout)

    def test_ui_on_real_lvgl(self):
        result = self.run_binary("kit_ui_test")
        self.assertEqual(result.returncode, 0, result.stdout)

    def test_sound(self):
        result = self.run_binary("kit_sound_test")
        self.assertEqual(result.returncode, 0, result.stdout)

    def test_link_core(self):
        result = self.run_binary("kit_link_test")
        self.assertEqual(result.returncode, 0, result.stdout)
        self.assertIn("kit_link_test ok", result.stdout)

    def test_probe_codec(self):
        result = self.run_binary("kit_probe_test")
        self.assertEqual(result.returncode, 0, result.stdout)

    def test_host_decoder_reads_board_frames(self):
        """A frame encoded by the board's code decodes in kitfw/shot.py to the same pixels."""
        output = self.run_binary("kit_probe_test", "frame").stdout.splitlines()
        expect = next(line for line in output if line.startswith("EXPECT "))
        width, height, data = kit_shot.decode_frame(output)
        self.assertEqual((width, height), (301, 6))
        self.assertEqual(data, base64.b64decode(expect.split(" ", 1)[1]))


class KitRuleTests(unittest.TestCase):
    def test_kits_are_found(self):
        self.assertEqual({c.name for c in kits()}, set(LAYERS))
        self.assertEqual({c.name for c in board_components()}, {"kit_board_box3", "kit_board_tab5"})

    def test_manifests_are_valid_yaml(self):
        """ESP-IDF refuses the whole build on one bad manifest (an unquoted colon is enough)."""
        for path in [*KITS.glob("*/idf_component.yml"), *BOARDS.glob("*/*/idf_component.yml"),
                     *BOARDS.glob("*/board.yaml"), *ROOT.glob("labs/*/main/idf_component.yml"),
                     *ROOT.glob("templates/*/main/idf_component.yml"), *ROOT.glob("components/*/idf_component.yml")]:
            self.assertIsInstance(yaml.safe_load(path.read_text(encoding="utf-8")), dict, path)

    def test_every_version_is_semver_with_a_changelog_entry(self):
        for component in components():
            version = str(manifest(component).get("version", ""))
            self.assertRegex(version, r"^\d+\.\d+\.\d+$", f"{component.name} version")
            changelog = component / "CHANGELOG.md"
            self.assertTrue(changelog.is_file(), f"{component.name} has no CHANGELOG.md")
            self.assertIn(f"## {version}", changelog.read_text(encoding="utf-8"))

    def test_kits_require_only_kits_below_them(self):
        for component in components():
            for kit in required_kits(component):
                self.assertLess(layer(kit), layer(component.name),
                                f"{component.name} requires {kit}, which is not below it in LAYERS")

    def test_required_kits_are_path_dependencies(self):
        """A kit used alone still brings the kits it needs: each one is in its idf_component.yml."""
        for component in components():
            deps = manifest(component).get("dependencies") or {}
            for kit in required_kits(component):
                self.assertIn(kit, deps, f"{component.name}/idf_component.yml does not list {kit}")
                target = (component / deps[kit]["path"]).resolve()
                self.assertEqual(target, (KITS / kit).resolve(), f"{component.name}: {kit} path")

    def test_project_dependencies_point_at_kits(self):
        for path in [*ROOT.glob("labs/*/main/idf_component.yml"), *BOARDS.glob("*/*/idf_component.yml")]:
            deps = yaml.safe_load(path.read_text(encoding="utf-8"))["dependencies"] or {}
            for name, spec in deps.items():
                if isinstance(spec, dict) and "path" in spec:
                    target = (path.parent / spec["path"]).resolve()
                    self.assertTrue((target / "idf_component.yml").is_file(), f"{path}: {name} -> {target}")
                    self.assertEqual(target.name, name, f"{path}: {name} points at {target.name}")

    def test_kits_include_only_kits_they_require(self):
        owner = {}
        for component in components():
            for header in headers_of(component):
                owner[header] = component.name
        for component in components():
            needs = required_kits(component)
            for source in component.rglob("*"):
                if source.suffix not in SOURCE_SUFFIXES or "test_host" in source.parts:
                    continue
                for header in INCLUDE.findall(source.read_text(encoding="utf-8")):
                    kit = owner.get(pathlib.PurePosixPath(header).name)
                    if kit is None or kit == component.name:
                        continue
                    self.assertIn(kit, needs, f"{source.relative_to(ROOT)} includes {header} but "
                                              f"{component.name} does not require {kit}")

    def test_kits_include_no_lab_or_app_code(self):
        for component in components():
            for source in component.rglob("*"):
                if source.suffix in SOURCE_SUFFIXES:
                    for header in INCLUDE.findall(source.read_text(encoding="utf-8")):
                        self.assertFalse(header.startswith(("lab", "app_", "home_", "starter_")),
                                         f"{source.relative_to(ROOT)} includes {header}")

    def test_plain_cpp_kits_stay_plain(self):
        for header in (KITS / "kit_core/include/kit_core.hpp", KITS / "kit_sound/include/kit_sound.hpp"):
            for name in INCLUDE.findall(header.read_text(encoding="utf-8")):
                self.assertFalse(name.startswith(("esp_", "freertos/", "lvgl", "driver/")),
                                 f"{header.name} includes {name}")

    def test_each_board_type_is_complete(self):
        self.assertIn("kit_board_${kit_board_type}",
                      (KITS / "kit_board/CMakeLists.txt").read_text(encoding="utf-8"))
        folders = sorted(p for p in BOARDS.iterdir() if p.is_dir())
        self.assertEqual([p.name for p in folders], ["box3", "tab5"])
        for folder in folders:
            text = (folder / "board.yaml").read_text(encoding="utf-8")
            data = yaml.safe_load(text)
            self.assertEqual(data["type"], folder.name)
            # cmake/kit_project.cmake reads target with a line regex; keep it on one plain line.
            self.assertRegex(text, rf"(?m)^target: {data['target']}\b")
            defaults = (folder / "sdkconfig.defaults").read_text(encoding="utf-8")
            self.assertIn(f'CONFIG_IDF_TARGET="{data["target"]}"', defaults)
            component = folder / f"kit_board_{folder.name}"
            self.assertIn("kit_board", required_kits(component))
            self.assertTrue(list((component / "src").glob("*.cpp")), f"{component} has no source")
            self.assertTrue((ROOT / data["hardware"]).is_dir(), f"{folder.name}: hardware docs")

    def test_projects_take_board_settings_from_the_board(self):
        """Chip and board settings live in boards/<type>/sdkconfig.defaults, not in each project."""
        for path in [*ROOT.glob("labs/*/sdkconfig.defaults*"), *ROOT.glob("templates/*/sdkconfig.defaults*")]:
            text = path.read_text(encoding="utf-8")
            self.assertNotIn("CONFIG_IDF_TARGET", text, path)
            self.assertNotRegex(text, r"(?m)^CONFIG_SPIRAM=", path)
        for path in [*ROOT.glob("labs/*/CMakeLists.txt"), *ROOT.glob("templates/*/CMakeLists.txt")]:
            text = path.read_text(encoding="utf-8")
            self.assertIn("kit_project.cmake", text, path)
            self.assertIn("kit_project_finish()", text, path)
            self.assertNotIn("EXTRA_COMPONENT_DIRS", text, path)

    def test_no_transform_layers_in_kits(self):
        """Transform layers allocate a full-size layer from the LVGL heap; on the BOX-3 one crashed."""
        for source in [*KITS.rglob("*.cpp"), *BOARDS.rglob("*.cpp")]:
            text = source.read_text(encoding="utf-8")
            self.assertNotRegex(text, r"lv_obj_set_style_transform_(scale|rotation|zoom)",
                                f"{source.relative_to(ROOT)} sets a transform style")


if __name__ == "__main__":
    unittest.main()
