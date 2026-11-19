"""The kit command (kitfw/cli.py): help, board types, and refusing what it does not know."""
import contextlib
import io
import pathlib
import sys
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))

from kitfw import cli  # noqa: E402


def run(*argv):
    out, err = io.StringIO(), io.StringIO()
    with contextlib.redirect_stdout(out), contextlib.redirect_stderr(err):
        code = cli.main(list(argv))
    return code, out.getvalue(), err.getvalue()


class CliTests(unittest.TestCase):
    def test_help_lists_every_group(self):
        code, out, _ = run("help")
        self.assertEqual(code, 0)
        for words in ("kit devices", "kit test", "kit build", "kit new app", "kit lab run", "kit lab sim"):
            self.assertIn(words, out)

    def test_make_help_names_every_make_target(self):
        makefile = (ROOT / "Makefile").read_text(encoding="utf-8")
        _, out, _ = run("help", "make")
        for target in ("install", "devices", "test.kits", "shot", "report.mem", "project.new", "lab.list"):
            self.assertRegex(makefile, rf"(?m)^[^\n]*\b{target.replace('.', r'[.]')}\b[^\n]*:")
            self.assertIn(target, out)

    def test_boards_lists_the_types(self):
        code, out, _ = run("boards")
        self.assertEqual(code, 0)
        self.assertIn("box3", out)
        self.assertIn("1280x720", out)

    def test_unknown_commands_are_refused(self):
        self.assertEqual(run("nonsense")[0], 2)
        self.assertEqual(run("test", "everything")[0], 2)
        self.assertEqual(run("report")[0], 2)


if __name__ == "__main__":
    unittest.main()
