"""Boards, ports and ESP-IDF for the kit tool.

Two words, kept apart:
- a board *type* (box3, tab5) is a folder under boards/ with a board.yaml: its chip, display
  size and the kit_board component for it;
- a *board* is one physical unit on this computer, listed in config/local.yaml with its type:

    idf:
      path: ~/esp/esp-idf
      version: v5.4.2
    wifi:
      home: {ssid: "My network", password: "..."}
    boards:
      - name: box-a
        type: box3
        usb_serial: "AA:BB:CC:DD:EE:FF"
        wifi: home

--board (BOARD= through make) takes either. A type is enough to build; flashing needs a unit,
named or the only connected one of that type. A board is found by its USB serial, never by
port name alone: ports move between reboots and hubs, and flashing the wrong board loses its
state. `kit devices` shows which boards are connected.
"""
from __future__ import annotations

import os
import shutil
import socket
import subprocess
from dataclasses import dataclass
from pathlib import Path

import yaml

ROOT = Path(__file__).resolve().parents[2]
BOARDS_DIR = ROOT / "boards"


def _local_path() -> Path:
    """KIT_LOCAL_CONFIG, else the project's config/local.yaml (KIT_PROJECT, set by an app's launcher), else ours."""
    if os.environ.get("KIT_LOCAL_CONFIG"):
        return Path(os.environ["KIT_LOCAL_CONFIG"])
    project = os.environ.get("KIT_PROJECT", "").strip()
    if project and (Path(project) / "config/local.yaml").is_file():
        return Path(project) / "config/local.yaml"
    return ROOT / "config/local.yaml"


LOCAL = _local_path()


class HostError(Exception):
    pass


@dataclass(frozen=True)
class BoardType:
    type: str
    title: str
    short: str
    target: str
    width: int
    height: int
    folder: Path


def board_types(boards_dir: Path | None = None) -> dict[str, BoardType]:
    """Every boards/<type>/board.yaml, by type."""
    found = {}
    for manifest in sorted((boards_dir or BOARDS_DIR).glob("*/board.yaml")):
        data = yaml.safe_load(manifest.read_text(encoding="utf-8")) or {}
        kind = str(data.get("type", ""))
        if kind != manifest.parent.name:
            raise HostError(f"{manifest}: type must be {manifest.parent.name}")
        display = data.get("display") or {}
        found[kind] = BoardType(kind, str(data.get("title", kind)), str(data.get("short", kind)),
                                str(data["target"]), int(display.get("width", 0)), int(display.get("height", 0)),
                                manifest.parent)
    return found


def board_type(name: str) -> BoardType:
    types = board_types()
    if name not in types:
        raise HostError(f"No board type {name} (types: {', '.join(types) or 'none'}; see boards/)")
    return types[name]


@dataclass(frozen=True)
class Board:
    name: str
    type: str
    usb_serial: str
    wifi: str = ""

    @property
    def target(self) -> str:
        return board_type(self.type).target


@dataclass(frozen=True)
class Port:
    device: str
    serial: str


@dataclass(frozen=True)
class Connected:
    board: Board
    device: str

    @property
    def type(self) -> str:
        return self.board.type

    @property
    def target(self) -> str:
        return self.board.target


def load_local(path: Path | None = None) -> dict:
    path = path or LOCAL
    if not path.is_file():
        raise HostError(f"{path} is missing; copy config/local.example.yaml and fill in your boards")
    return yaml.safe_load(path.read_text(encoding="utf-8")) or {}


def boards(data: dict | None = None) -> list[Board]:
    data = load_local() if data is None else data
    types = board_types()
    found = []
    for item in data.get("boards") or []:
        kind = str(item.get("type", ""))
        if kind not in types:
            raise HostError(f"board {item.get('name')}: type must be one of {', '.join(types)}")
        found.append(Board(str(item["name"]), kind, str(item.get("usb_serial", "")), str(item.get("wifi", ""))))
    names = [b.name for b in found]
    if len(names) != len(set(names)):
        raise HostError("config/local.yaml: board names must be unique")
    clash = [n for n in names if n in types]
    if clash:
        raise HostError(f"config/local.yaml: a board may not be named like a board type ({', '.join(clash)})")
    return found


def serial_key(value: str) -> str:
    return value.strip().upper().replace(":", "").replace("-", "")


def ports() -> list[Port]:
    try:
        from serial.tools import list_ports
    except ImportError as exc:
        raise HostError("pyserial is missing; run kit install") from exc
    return [Port(p.device, p.serial_number or "") for p in list_ports.comports()]


def connected(data: dict | None = None, available: list[Port] | None = None) -> list[Connected]:
    """Registered boards that are plugged in now, matched by USB serial."""
    available = ports() if available is None else available
    by_serial = {serial_key(p.serial): p for p in available if p.serial}
    return [Connected(b, by_serial[serial_key(b.usb_serial)].device)
            for b in boards(data) if b.usb_serial and serial_key(b.usb_serial) in by_serial]


def resolve(name: str = "", port: str = "", data: dict | None = None,
            available: list[Port] | None = None) -> Connected:
    """One connected board: by name or type (--board), by port (--port), or the only one plugged in."""
    found = connected(data, available)
    if name and name in board_types():
        of_type = [c for c in found if c.board.type == name and (not port or c.device == port)]
        if len(of_type) != 1:
            names = ", ".join(c.board.name for c in of_type) or "none"
            raise HostError(f"--board {name} needs exactly one connected {name} (connected: {names}); "
                            "name one from config/local.yaml")
        return of_type[0]
    if name:
        matches = [c for c in found if c.board.name == name]
        if not matches:
            known = [b.name for b in boards(data)]
            if name not in known:
                raise HostError(f"No board named {name} in config/local.yaml (boards: {', '.join(known) or 'none'}; "
                                f"types: {', '.join(board_types())})")
            raise HostError(f"{name} is not connected (kit devices)")
        chosen = matches[0]
        if port and port != chosen.device:
            raise HostError(f"--port {port} is not {name}'s port ({chosen.device})")
        return chosen
    if port:
        matches = [c for c in found if c.device == port]
        if len(matches) != 1:
            raise HostError(f"--port {port} is not a registered board (kit devices)")
        return matches[0]
    if len(found) != 1:
        names = ", ".join(c.board.name for c in found) or "none"
        raise HostError(f"Name a board with --board (BOARD= in make) (connected: {names})")
    return found[0]


def build_type(name: str, data: dict | None = None) -> str:
    """The board type to build for: a type as given, or a named board's type."""
    if name in board_types():
        return name
    if data is None:
        try:
            data = load_local()
        except HostError:
            data = {}
    for board in boards(data):
        if board.name == name:
            return board.type
    raise HostError(f"--board {name} is neither a board type ({', '.join(board_types())}) "
                    "nor a board in config/local.yaml")


# Kits that bring the network (keep in step with KIT_NETWORK_KITS in cmake/kit_project.cmake).
NETWORK_KITS = ("kit_lab_net", "kit_link")


def uses_network(project: Path) -> bool:
    """True when the project lists a network kit in main/idf_component.yml, as cmake decides it."""
    manifest = project / "main" / "idf_component.yml"
    text = manifest.read_text(encoding="utf-8") if manifest.is_file() else ""
    return any(kit in text for kit in NETWORK_KITS)


def defaults_read(project: Path, board: str, extra: list[Path] | tuple = ()) -> list[Path]:
    """Every file a build's sdkconfig comes from, in cmake/kit_project.cmake's order, plus the
    project's Kconfig.projbuild (a new option is not always added to an existing sdkconfig)."""
    network = [BOARDS_DIR / board / "sdkconfig.network.defaults"] if uses_network(project) else []
    files = [BOARDS_DIR / board / "sdkconfig.defaults", *network, project / "sdkconfig.defaults",
             project / f"sdkconfig.defaults.{board}", *extra, project / "main" / "Kconfig.projbuild"]
    return [p for p in files if p.is_file()]


def reset_stale_sdkconfig(out: Path, project: Path, board: str, extra: list[Path] | tuple = ()) -> bool:
    """Removes out/sdkconfig when any file it came from changed since the last build, so the new
    defaults apply. ESP-IDF keeps an existing sdkconfig's values over changed defaults, which
    otherwise builds silently with the old settings. True when it reset."""
    stamp = "\n".join(f"{p}\n{p.read_text(encoding='utf-8', errors='replace')}"
                      for p in defaults_read(project, board, extra))
    stamp_file = out / "defaults.stamp"
    if stamp_file.is_file() and stamp_file.read_text(encoding="utf-8", errors="replace") == stamp:
        return False
    out.mkdir(parents=True, exist_ok=True)
    (out / "sdkconfig").unlink(missing_ok=True)
    stamp_file.write_text(stamp, encoding="utf-8")
    return True


def wifi_for(board: Board, data: dict | None = None) -> tuple[str, str]:
    data = load_local() if data is None else data
    profile = (data.get("wifi") or {}).get(board.wifi) if board.wifi else None
    if not profile or not profile.get("ssid"):
        raise HostError(f"{board.name}: no Wi-Fi in config/local.yaml (boards[].wifi names a wifi: entry)")
    return str(profile["ssid"]), str(profile.get("password", ""))


def lan_address() -> str:
    """This computer's address on the network the boards use (the default route's interface)."""
    with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as probe:
        try:
            probe.connect(("10.255.255.255", 1))
            return probe.getsockname()[0]
        except OSError:
            return "127.0.0.1"


def quiet_serial(serial_module, device: str):
    """A serial port set up so opening it does not reset the chip."""
    connection = serial_module.Serial()
    connection.port = device
    connection.baudrate = 115200
    connection.timeout = 0.25
    # Deasserted before open, so attaching does not reset the chip.
    connection.dtr = False
    connection.rts = False
    return connection


# --- ESP-IDF ---------------------------------------------------------------------------------

def _windows_env(mapping):
    """Uppercase keys so PATH from cmd `set` (`Path=`) overwrites the inherited PATH."""
    return {str(key).upper(): value for key, value in mapping.items()}


def _idf_python_env_prefix(version: str) -> str:
    parts = [part for part in str(version).strip().lstrip("v").split(".") if part]
    if len(parts) < 2:
        raise HostError(f"Unsupported ESP-IDF version: {version}")
    return f"idf{parts[0]}.{parts[1]}"


def _existing_idf_python_home(env, version):
    root = Path(env.get("IDF_TOOLS_PATH") or (Path.home() / ".espressif")) / "python_env"
    if not root.is_dir():
        return None
    scripts, python = ("Scripts", "python.exe") if os.name == "nt" else ("bin", "python")
    for home in sorted(root.glob(f"{_idf_python_env_prefix(version)}_*_env"), reverse=True):
        if (home / scripts / python).is_file():
            return home
    return None


def _prepare_windows_export(env, version):
    # Git Bash sets MSYSTEM; export.bat refuses to run with it. Git's own python
    # is also on PATH and makes export.bat pick a missing idf*_py3.13_env; point it at ours.
    for key in ("MSYSTEM", "MSYS", "MSYS2"):
        env.pop(key, None)
    home = _existing_idf_python_home(env, version)
    if home is not None:
        env["IDF_PYTHON_ENV_PATH"] = str(home)
        env["PATH"] = str(home / "Scripts") + os.pathsep + env.get("PATH", "")
    return env


def _idf_python(env) -> str:
    home = env.get("IDF_PYTHON_ENV_PATH")
    if home:
        scripts, name = ("Scripts", "python.exe") if os.name == "nt" else ("bin", "python")
        candidate = Path(home) / scripts / name
        if candidate.is_file():
            return str(candidate)
    python = shutil.which("python", path=env.get("PATH"))
    if python:
        return python
    raise HostError("ESP-IDF Python is unavailable; run ESP-IDF's install script")


def idf_settings(data: dict | None = None) -> tuple[Path, str]:
    try:
        data = load_local() if data is None else data
    except HostError:
        data = {}
    idf = data.get("idf") or {}
    path = Path(os.path.expanduser(str(idf.get("path") or os.environ.get("IDF_PATH") or "~/esp/esp-idf")))
    return path, str(idf.get("version") or "v5.4.2")


def idf_environment(data: dict | None = None) -> tuple[dict, list[str]]:
    """The environment ESP-IDF's export script sets up, and the idf.py command to run in it.

    The checkout must sit exactly on the configured tag: builds from another IDF fail in
    ways that look like code problems (component pins, Kconfig defaults)."""
    idf, version = idf_settings(data)
    if not (idf / "tools/idf.py").is_file():
        raise HostError(f"No ESP-IDF at {idf}; set idf.path in config/local.yaml")
    env = dict(os.environ, IDF_PATH=str(idf))
    if os.name == "nt":
        env = _prepare_windows_export(_windows_env(env), version)
        export = idf / "export.bat"
        if any(ch in str(export) for ch in '"\n%'):
            raise HostError("Unsupported character in the ESP-IDF path")
        command = f'call "{export}" && echo __KIT_IDF_ENV__ && set'
        # cmd /s needs outer quotes around the whole command.
        result = subprocess.run(f'cmd /d /s /c "{command}"', env=env, capture_output=True, text=True, timeout=120)
        if result.returncode or "__KIT_IDF_ENV__" not in result.stdout:
            raise HostError(f"ESP-IDF activation failed:\n{result.stderr}")
        exported = {}
        for line in result.stdout.split("__KIT_IDF_ENV__", 1)[1].splitlines():
            key, sep, value = line.partition("=")
            if sep and key:
                exported[key] = value
        env.update(_windows_env(exported))
        if not env.get("IDF_PYTHON_ENV_PATH"):
            raise HostError(f"ESP-IDF activation failed:\n{(result.stderr or '').strip() or 'no IDF_PYTHON_ENV_PATH'}")
    else:
        result = subprocess.run(["bash", "-c", f'source "{idf / "export.sh"}" >/dev/null && env -0'],
                                env=env, capture_output=True, check=True, timeout=120)
        for entry in result.stdout.decode().split("\0"):
            key, sep, value = entry.partition("=")
            if sep:
                env[key] = value
    tag = subprocess.run(["git", "describe", "--tags", "--exact-match"], cwd=idf,
                         capture_output=True, text=True, timeout=30).stdout.strip()
    if tag != version:
        raise HostError(f"ESP-IDF at {idf} must be on tag {version}; found {tag or 'no exact tag'}")
    return env, [_idf_python(env), str(idf / "tools" / "idf.py")]


def devices_text(data: dict | None = None, available: list[Port] | None = None) -> str:
    available = ports() if available is None else available
    known = {serial_key(b.usb_serial): b for b in boards(data) if b.usb_serial}
    lines = ["Registered boards:"]
    plugged = {serial_key(p.serial): p.device for p in available if p.serial}
    for board in boards(data):
        where = plugged.get(serial_key(board.usb_serial), "not connected")
        lines.append(f"  {board.name:10} {board_type(board.type).short:6} {where}")
    others = [p for p in available if serial_key(p.serial) not in known]
    if others:
        lines.append("Other serial ports (add a board to config/local.yaml by its USB serial):")
        lines += [f"  {p.device:10} serial={p.serial or '-'}" for p in others]
    return "\n".join(lines)
