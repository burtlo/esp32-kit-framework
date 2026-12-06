"""The relay template (templates/relay): its own checks, and kit new relay copies it whole."""
import pathlib
import sys
import tempfile
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]
RELAY = ROOT / "templates/relay"
sys.path.insert(0, str(ROOT / "tools"))
sys.path.insert(0, str(RELAY))

from kitfw import new_project  # noqa: E402
from test_relay import RelayTests, RoomsFileTests  # noqa: E402,F401  (run here as part of kit test)


class NewRelayTests(unittest.TestCase):
    def test_new_relay_copies_the_template(self):
        with tempfile.TemporaryDirectory() as tmp:
            dest = new_project.new_relay(pathlib.Path(tmp) / "relay")
            for name in ("relay.py", "rooms.py", "websocket.py", "fake_board.py", "page.html", "test_relay.py",
                         "README.md", ".gitignore"):
                self.assertTrue((dest / name).is_file(), name)
            self.assertIn("relay-rooms.json", (dest / ".gitignore").read_text(encoding="utf-8"))
            with self.assertRaises(new_project.ProjectError):
                new_project.new_relay(dest)

    def test_relay_and_kit_link_agree_on_limits_and_paths(self):
        """The board's end of a room and the largest page message match kit_link_core.hpp."""
        core = (ROOT / "kits/kit_link/include/kit_link_core.hpp").read_text(encoding="utf-8")
        import rooms
        self.assertIn(f"kMaxPayload = {rooms.MAX_TO_BOARD};", core)
        self.assertIn('"/board"', core)
        self.assertIn("/link/<room>/board", rooms.__doc__)


if __name__ == "__main__":
    unittest.main()
