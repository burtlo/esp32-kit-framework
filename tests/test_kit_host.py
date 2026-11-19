"""Board lookup (kitfw/host.py): board types come from boards/; boards are found by USB serial, never by port alone."""
import pathlib
import sys
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))

from kitfw import host as kit_host
from kitfw.host import HostError, Port

CONFIG = {
    "wifi": {"home": {"ssid": "Net", "password": "pw"}},
    "boards": [
        {"name": "box-a", "type": "box3", "usb_serial": "AA:BB:CC:DD:EE:01", "wifi": "home"},
        {"name": "tab-a", "type": "tab5", "usb_serial": "aa-bb-cc-dd-ee-02"},
    ],
}


class ResolveTests(unittest.TestCase):
    def test_by_name_matches_serial_in_any_spelling(self):
        ports = [Port("COM7", "AABBCCDDEE01"), Port("COM9", "AA:BB:CC:DD:EE:02")]
        found = kit_host.resolve("tab-a", "", CONFIG, ports)
        self.assertEqual((found.board.name, found.device, found.target), ("tab-a", "COM9", "esp32p4"))

    def test_the_only_connected_board_needs_no_name(self):
        found = kit_host.resolve("", "", CONFIG, [Port("COM3", "AABBCCDDEE01"), Port("COM4", "")])
        self.assertEqual(found.board.name, "box-a")

    def test_two_connected_boards_need_a_name(self):
        with self.assertRaisesRegex(HostError, "--board"):
            kit_host.resolve("", "", CONFIG, [Port("COM3", "AABBCCDDEE01"), Port("COM4", "AABBCCDDEE02")])

    def test_a_port_that_is_not_the_named_board_is_refused(self):
        ports = [Port("COM3", "AABBCCDDEE01"), Port("COM4", "AABBCCDDEE02")]
        with self.assertRaisesRegex(HostError, "not box-a"):
            kit_host.resolve("box-a", "COM4", CONFIG, ports)

    def test_unknown_and_unplugged_boards_say_which(self):
        with self.assertRaisesRegex(HostError, "No board named"):
            kit_host.resolve("box-z", "", CONFIG, [])
        with self.assertRaisesRegex(HostError, "not connected"):
            kit_host.resolve("box-a", "", CONFIG, [])

    def test_unknown_type_is_refused(self):
        with self.assertRaises(HostError):
            kit_host.boards({"boards": [{"name": "x", "type": "esp32"}]})

    def test_a_type_picks_the_only_connected_board_of_that_type(self):
        ports = [Port("COM3", "AABBCCDDEE01"), Port("COM4", "AABBCCDDEE02")]
        self.assertEqual(kit_host.resolve("tab5", "", CONFIG, ports).board.name, "tab-a")
        two = {"boards": [*CONFIG["boards"], {"name": "tab-b", "type": "tab5", "usb_serial": "03"}]}
        with self.assertRaisesRegex(HostError, "exactly one"):
            kit_host.resolve("tab5", "", two, [*ports, Port("COM5", "03")])

    def test_build_type_takes_a_type_or_a_named_board(self):
        self.assertEqual(kit_host.build_type("tab5", CONFIG), "tab5")
        self.assertEqual(kit_host.build_type("box-a", CONFIG), "box3")
        with self.assertRaises(HostError):
            kit_host.build_type("nothing", CONFIG)

    def test_a_board_may_not_be_named_like_a_type(self):
        with self.assertRaisesRegex(HostError, "named like a board type"):
            kit_host.boards({"boards": [{"name": "box3", "type": "box3"}]})

    def test_board_types_come_from_boards_folder(self):
        types = kit_host.board_types()
        self.assertEqual(types["box3"].target, "esp32s3")
        self.assertEqual((types["tab5"].target, types["tab5"].width, types["tab5"].height), ("esp32p4", 1280, 720))

    def test_wifi_comes_from_the_named_profile(self):
        boards = {b.name: b for b in kit_host.boards(CONFIG)}
        self.assertEqual(kit_host.wifi_for(boards["box-a"], CONFIG), ("Net", "pw"))
        with self.assertRaisesRegex(HostError, "no Wi-Fi"):
            kit_host.wifi_for(boards["tab-a"], CONFIG)

    def test_devices_lists_unregistered_ports(self):
        text = kit_host.devices_text(CONFIG, [Port("COM3", "AABBCCDDEE01"), Port("COM8", "FFFF")])
        self.assertIn("box-a", text)
        self.assertIn("COM3", text)
        self.assertIn("serial=FFFF", text)


if __name__ == "__main__":
    unittest.main()
