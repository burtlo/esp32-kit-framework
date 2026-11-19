"""kit new app (kitfw/new_project.py): the template becomes a named app that points at this framework."""
import pathlib
import sys
import tempfile
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))

from kitfw import new_project as project_new


class ProjectNewTests(unittest.TestCase):
    def test_new_project_is_named_and_points_here(self):
        with tempfile.TemporaryDirectory() as tmp:
            dest = project_new.new_project(pathlib.Path(tmp) / "my-clock", title="My clock", git=False)
            cmake = (dest / "CMakeLists.txt").read_text(encoding="utf-8")
            self.assertIn("project(my_clock)", cmake)
            self.assertIn("kit_project_finish()", cmake)
            # The framework path is written relative (or absolute across drives) and resolves here.
            rel = project_new.framework_path(dest, ROOT)
            self.assertIn(f'"{rel}"', cmake)
            self.assertEqual((dest / rel).resolve(), ROOT.resolve())
            manifest = (dest / "main/idf_component.yml").read_text(encoding="utf-8")
            from_main = project_new.framework_path(dest / "main", ROOT)
            self.assertIn(f'path: "{from_main}/kits/kit_ui"', manifest)
            self.assertTrue((dest / "kit.cmd").is_file() and (dest / "kit.sh").is_file())
            self.assertIn("KIT_PROJECT", (dest / "kit.cmd").read_text(encoding="utf-8"))
            self.assertIn('"My clock"', (dest / "main/app_copy.hpp").read_text(encoding="utf-8"))
            self.assertTrue((dest / ".gitignore").is_file())
            for path in dest.rglob("*"):
                if path.is_file():
                    text = path.read_text(encoding="utf-8")
                    for placeholder in ("KIT_FRAMEWORK_PATH", "KIT_FRAMEWORK_FROM_MAIN", "KIT_FRAMEWORK_CMD", "KIT_FRAMEWORK_SH", "APP_NAME", "APP_TITLE"):
                        self.assertNotIn(placeholder, text, f"{path.name} keeps {placeholder}")

    def test_refuses_a_folder_with_files_and_bad_names(self):
        with tempfile.TemporaryDirectory() as tmp:
            (pathlib.Path(tmp) / "x.txt").write_text("x", encoding="utf-8")
            with self.assertRaises(project_new.ProjectError):
                project_new.new_project(pathlib.Path(tmp), git=False)
            with self.assertRaises(project_new.ProjectError):
                project_new.new_project(pathlib.Path(tmp) / "ok", name="9bad", git=False)


if __name__ == "__main__":
    unittest.main()
