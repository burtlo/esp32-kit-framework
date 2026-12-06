"""Labs: measured experiments on the kits, for any board type in boards/.

A lab is a folder under labs/ with a lab.yaml (document kit-lab/v1). Copying a lab folder
registers it; there is no separate registry entry. Commands (kit lab help lists them):

  kit lab new lab-22-voice-effects [--title "Voice effects"]   copy the starter
  kit lab run <lab> --board <board>      build, flash, and run the scripted walk
  kit lab build <lab> [--board <b>]      build only (every board type the lab lists by default)
  kit lab flash <lab> --board <board>    build if needed and flash
  kit lab shot <lab> --board <board>     save the board's screen now
  kit lab runs <lab>                     list local runs
  kit lab summary <lab> [--run <id>]     print a run's summary (latest by default)
  kit lab promote <lab> [--run <id>]     save the summary under docs/labs/evidence for commit
  kit lab clean-runs <lab>               delete local runs
  kit lab server <lab>                   start the lab's own server
  kit lab matrix <lab> --board <board>   run every variant in lab.yaml, then print one table
  kit lab matrix-table <lab>             the table again, from the latest run of each variant

A lab with variants (lab.yaml variants:, files variants/<name>.defaults) takes --variant <name> on
run, build and flash. Each variant builds in its own folder.

Raw runs go to artifacts/labs/<name>/<run>/ (ignored by git): serial.log, mem.csv,
shots/<checkpoint>.png, frames.json (KIT_FRAME lines, read by frame_report.py) and run.json.
Only promoted summaries are committed. LAB_METRIC name=<n> value=<number> unit=<u> lines become
a metrics table.
"""
from __future__ import annotations

import argparse
import csv
import json
import os
import re
import shutil
import subprocess
import sys
import time
from dataclasses import dataclass
from datetime import datetime, timezone
from pathlib import Path

import yaml

ROOT = Path(__file__).resolve().parents[2]

from kitfw import host as kit_host

LABS_DIR = ROOT / "labs"
STARTER = LABS_DIR / "lab-00-starter"
RUNS_DIR = ROOT / "artifacts/labs"
EVIDENCE_DIR = ROOT / "docs/labs/evidence"
DOCUMENT = "kit-lab/v1"

MEM_FIELDS = ("phase", "t", "lv_total", "int_free", "int_min", "int_big", "dma_free", "psram_free", "lv_free", "lv_big",
              "lv_max_used", "lv_used_pct", "lv_frag_pct", "stack_hw")


POWER_FIELDS = ("step", "saved", "source", "skipped", "ma", "ma_min", "ma_max", "mv", "n", "pack")


class KitLabError(Exception):
    pass


@dataclass(frozen=True)
class KitLab:
    name: str
    lab_id: str
    title: str
    folder: Path
    boards: tuple[str, ...]
    run_seconds: int
    server: dict
    variants: tuple[str, ...] = ()

    def build_dir(self, board: str, variant: str = "") -> Path:
        base = ROOT / "build/labs" / self.folder.name
        return base / f"{board}-{variant}" if variant else base / board

    def variant_defaults(self, variant: str) -> Path | None:
        """The sdkconfig overlay for a variant; None for the plain build. Unknown names fail."""
        if not variant:
            return None
        if variant not in self.variants:
            raise KitLabError(f"{self.name} has no variant {variant!r} (variants: {', '.join(self.variants) or 'none'})")
        return self.folder / "variants" / f"{variant}.defaults"


# --- discovery -------------------------------------------------------------------------------

def load_lab(manifest: Path) -> KitLab:
    data = yaml.safe_load(manifest.read_text(encoding="utf-8")) or {}
    if data.get("document") != DOCUMENT:
        raise KitLabError(f"{manifest}: document must be {DOCUMENT}")
    name = str(data.get("name", ""))
    if not re.fullmatch(r"lab\d{2}[a-z0-9]*", name):
        raise KitLabError(f"{manifest}: name must look like lab22")
    types = kit_host.board_types()
    boards = tuple(str(b) for b in (data.get("boards") or types))
    unknown = [b for b in boards if b not in types]
    if unknown:
        raise KitLabError(f"{manifest}: unknown board types {unknown} (boards/ has {', '.join(types)})")
    run = data.get("run") or {}
    variants = tuple(str(v) for v in (data.get("variants") or ()))
    for variant in variants:
        if not re.fullmatch(r"[a-z0-9]+(?:-[a-z0-9]+)*", variant):
            raise KitLabError(f"{manifest}: variant {variant!r} must be lower-case words joined by -")
        if not (manifest.parent / "variants" / f"{variant}.defaults").is_file():
            raise KitLabError(f"{manifest}: variant {variant} has no variants/{variant}.defaults")
    return KitLab(name=name, lab_id=str(data.get("lab_id", "")), title=str(data.get("title", name)),
                  folder=manifest.parent, boards=boards, run_seconds=int(run.get("seconds", 60)),
                  server=dict(data.get("server") or {}), variants=variants)


def discover(labs_dir: Path = LABS_DIR) -> dict[str, KitLab]:
    labs: dict[str, KitLab] = {}
    for manifest in sorted(labs_dir.glob("*/lab.yaml")):
        lab = load_lab(manifest)
        if lab.name in labs:
            raise KitLabError(f"{lab.name} is in both {labs[lab.name].folder.name} and {lab.folder.name}")
        labs[lab.name] = lab
    return labs


def is_kit_lab(name: str) -> bool:
    try:
        return name in discover()
    except KitLabError:
        return False


def get(name: str) -> KitLab:
    labs = discover()
    if name not in labs:
        raise KitLabError(f"No lab named {name}. Labs: {', '.join(labs) or 'none'}")
    return labs[name]


# --- kit lab new ---------------------------------------------------------------------------------

def new_lab(folder_name: str, title: str = "", labs_dir: Path = LABS_DIR, starter: Path = STARTER) -> Path:
    """Copies the starter into labs_dir/folder_name and renames it. folder_name: lab-22-voice-effects."""
    match = re.fullmatch(r"lab-(\d{2})-([a-z0-9]+(?:-[a-z0-9]+)*)", folder_name)
    if not match:
        raise KitLabError("NAME must look like lab-22-voice-effects")
    number, slug = match.groups()
    name = f"lab{number}"
    dest = labs_dir / folder_name
    if dest.exists():
        raise KitLabError(f"{dest} already exists")
    taken = [p.name for p in labs_dir.glob(f"lab-{number}-*")]
    if taken:
        raise KitLabError(f"LAB-{number} is taken by {', '.join(taken)}")
    if name in discover(labs_dir):
        raise KitLabError(f"{name} is already a lab")
    title = title or slug.replace("-", " ").capitalize()
    ignore = shutil.ignore_patterns("build", "managed_components", "sdkconfig", "sdkconfig.old",
                                    "dependencies.lock*", "__pycache__")
    shutil.copytree(starter, dest, ignore=ignore)
    replacements = {
        "lab00_starter": f"{name}_{slug.replace('-', '_')}",
        "LAB-00": f"LAB-{number}",
        "lab00": name,
        "Lab starter": title,
    }
    for path in sorted(dest.rglob("*lab00*"), reverse=True):
        path.rename(path.with_name(path.name.replace("lab00", name)))
    for path in dest.rglob("*"):
        if path.is_file() and path.suffix in (".txt", ".yaml", ".yml", ".md", ".cpp", ".hpp", ".h", ".c", ".py", ".cmake"):
            text = path.read_text(encoding="utf-8")
            for old, new in replacements.items():
                text = text.replace(old, new)
            path.write_text(text, encoding="utf-8", newline="\n")
    readme = dest / "README.md"
    text = readme.read_text(encoding="utf-8")
    marker = "<!-- starter-only -->"
    if marker in text:
        readme.write_text(text.split(marker)[0].rstrip() + "\n", encoding="utf-8", newline="\n")
    return dest


# --- build and flash -------------------------------------------------------------------------

def _config() -> dict:
    return kit_host.load_local()


def resolve_board(config: dict, board: str, port: str = "") -> tuple[kit_host.Connected, str]:
    """The connected board named by --board (a name or a type), --port, or the only one plugged in; and its type."""
    found = kit_host.resolve(board, port, config)
    return found, found.type


def uses_network(lab: KitLab) -> bool:
    files = [lab.folder / "main/CMakeLists.txt", lab.folder / "main/idf_component.yml"]
    return bool(lab.server) or any(f.is_file() and "kit_lab_net" in f.read_text(encoding="utf-8") for f in files)


def server_url(lab: KitLab) -> str:
    """Where kits reach the lab server: LAB_SERVER, or this computer's LAN address and the lab's port."""
    explicit = os.environ.get("LAB_SERVER", "").strip().rstrip("/")
    if explicit:
        return explicit
    if not lab.server:
        return ""
    return f"http://{kit_host.lan_address()}:{int(lab.server.get('port', 8790))}"


def _quoted(value: str) -> str:
    return '"' + value.replace("\\", "\\\\").replace('"', '\\"') + '"'


# Relay rooms for labs whose server is the relay template (lab.yaml server.link: true): one room per
# board, named after it. Tokens, so under build/ (never committed); kit lab server hands it to the relay.
LINK_ROOMS = ROOT / "build/labs/relay-rooms.json"


def link_token(room: str, path: Path | None = None) -> str:
    """The board's token in the relay rooms file, made on first use (templates/relay/rooms.py)."""
    return _relay_rooms().board_token(room, path or LINK_ROOMS)


def _relay_rooms():
    """templates/relay/rooms.py, loaded once under its own module name (it imports websocket.py beside it)."""
    import importlib.util
    name = "kit_relay_rooms"
    if name in sys.modules:
        return sys.modules[name]
    relay_dir = ROOT / "templates/relay"
    spec = importlib.util.spec_from_file_location(name, relay_dir / "rooms.py")
    module = importlib.util.module_from_spec(spec)
    sys.modules[name] = module  # dataclasses look their module up while the file runs
    added = str(relay_dir) not in sys.path
    if added:
        sys.path.insert(0, str(relay_dir))
    try:
        spec.loader.exec_module(module)
    except Exception:
        del sys.modules[name]
        raise
    finally:
        if added:
            sys.path.remove(str(relay_dir))
    return module


def network_lines(lab: KitLab, config: dict, board: kit_host.Board) -> list[str]:
    """sdkconfig lines with the board's Wi-Fi and the lab server URL, and for a link lab the board's
    relay room and token. Kept in build/, never the repo."""
    ssid, password = kit_host.wifi_for(board, config)
    lines = [f"CONFIG_KIT_LAB_WIFI_SSID={_quoted(ssid)}",
             f"CONFIG_KIT_LAB_WIFI_PASSWORD={_quoted(password)}",
             f"CONFIG_KIT_LAB_SERVER_URL={_quoted(server_url(lab))}"]
    if lab.server.get("link"):
        lines += [f"CONFIG_LAB_LINK_ROOM={_quoted(board.name)}",
                  f"CONFIG_LAB_LINK_TOKEN={_quoted(link_token(board.name))}"]
    return lines


def build(lab: KitLab, board: str, config=None, run_target=None, variant: str = "") -> Path:
    """Builds for one board type. With run_target (a resolved board), a lab that uses the network gets
    that board's Wi-Fi and the lab server URL from a defaults file beside the build folder."""
    if board not in lab.boards:
        raise KitLabError(f"{lab.name} does not build for {board} (boards: {', '.join(lab.boards)})")
    if config is None:
        try:
            config = _config()
        except kit_host.HostError:
            config = {}  # a plain build needs no boards; ESP-IDF falls back to IDF_PATH
    kind = kit_host.board_type(board)
    env, idf = kit_host.idf_environment(config)
    out = lab.build_dir(board, variant)
    out.mkdir(parents=True, exist_ok=True)
    extra = []
    overlay_variant = lab.variant_defaults(variant)
    if run_target is not None and uses_network(lab):
        overlay = out.parent / f"{board}.network.defaults"
        text = "\n".join(network_lines(lab, config, run_target.board)) + "\n"
        if not overlay.is_file() or overlay.read_text(encoding="utf-8") != text:
            overlay.write_text(text, encoding="utf-8")
        extra.append(overlay)
        print(f"Lab server for {run_target.board.name}: {server_url(lab)}")
    if overlay_variant is not None:
        # Last, so the variant's values win. Its own build folder keeps its sdkconfig apart.
        extra.append(overlay_variant)
    # sdkconfig keeps old values over new defaults; start it again when any defaults file changed.
    kit_host.reset_stale_sdkconfig(out, lab.folder, board, extra)
    # cmake/kit_project.cmake reads the board's defaults, then the lab's, then these overlays.
    cmd = [*idf, "-C", str(lab.folder), "-B", str(out), f"-DKIT_BOARD={board}", f"-DIDF_TARGET={kind.target}",
           f"-DSDKCONFIG={out / 'sdkconfig'}", "-DKIT_SDKCONFIG_EXTRA=" + ";".join(p.as_posix() for p in extra),
           "build"]
    shown = f" variant {variant}" if variant else ""
    print(f"Building {lab.name}{shown} for {kind.title} ({board}, {kind.target}) in {out.relative_to(ROOT)}")
    result = subprocess.run([str(part) for part in cmd], cwd=ROOT, env=env)
    if result.returncode:
        raise KitLabError(f"build failed for {board}")
    return out


def flash(lab: KitLab, board: str, port: str = "", config=None, rebuild: bool = True, variant: str = ""):
    config = config or _config()
    run_target, kind = resolve_board(config, board, port)
    chip = run_target.target
    out = build(lab, kind, config, run_target, variant) \
        if rebuild or not (lab.build_dir(kind, variant) / "flasher_args.json").is_file() else lab.build_dir(kind, variant)
    meta = json.loads((out / "flasher_args.json").read_text(encoding="utf-8"))
    settings = meta["flash_settings"]
    cmd = [sys.executable, "-m", "esptool", "--chip", chip, "--port", run_target.device, "write-flash",
           "--flash-mode", settings["flash_mode"], "--flash-freq", settings["flash_freq"],
           "--flash-size", settings["flash_size"]]
    for offset, filename in meta["flash_files"].items():
        cmd.extend([offset, str(out / filename)])
    print(f"Flashing {lab.name} to {run_target.board.name} on {run_target.device}")
    subprocess.run(cmd, check=True, timeout=300)
    return run_target, kind


# --- runs ------------------------------------------------------------------------------------

def _git_commit() -> str:
    result = subprocess.run(["git", "rev-parse", "--short", "HEAD"], cwd=ROOT, text=True, stdout=subprocess.PIPE)
    return result.stdout.strip() or "-"


def _open_serial(device: str, wait_seconds: float = 15.0):
    """Opens the board's serial port without resetting it, retrying while USB comes back after a reset."""
    import serial
    deadline = time.monotonic() + wait_seconds
    while True:
        connection = kit_host.quiet_serial(serial, device)
        try:
            connection.open()
            return connection
        except serial.SerialException:
            if time.monotonic() > deadline:
                raise
            time.sleep(0.2)


def capture_until_done(device: str, log_path: Path, seconds: int, lab_name: str) -> bool:
    """Records serial lines until LAB_DONE or the time runs out. True when the walk finished."""
    log_path.parent.mkdir(parents=True, exist_ok=True)
    connection = _open_serial(device)
    done = False
    deadline = time.monotonic() + seconds
    pending = b""
    started = False
    next_ask = 0.0
    print(f"Recording {device} until LAB_DONE (at most {seconds} s)")
    try:
        with log_path.open("wb") as log:
            while time.monotonic() < deadline and not done:
                # The lab waits a few seconds after boot for LAB_WALK; ask until it starts.
                if not started and time.monotonic() >= next_ask:
                    connection.write(b"LAB_WALK\n")
                    next_ask = time.monotonic() + 0.5
                chunk = connection.read(65536)
                log.write(chunk)
                pending = (pending + chunk)[-4096:]
                started = started or f"LAB_WALK started lab={lab_name}".encode() in pending
                done = f"LAB_DONE lab={lab_name}".encode() in pending
    finally:
        connection.close()
    return done


def split_frames(lines: list[str]) -> list[tuple[str, list[str]]]:
    """Groups KIT_SHOT lines into (label, frame lines) per screenshot, in order."""
    frames: list[tuple[str, list[str]]] = []
    label = ""
    current: list[str] | None = None
    for raw in lines:
        at = raw.find("KIT_SHOT ")
        if at < 0:
            continue
        line = raw[at:].strip()
        if line.startswith("KIT_SHOT INFO"):
            found = re.search(r"\blabel=(\S+)", line)
            label = found.group(1) if found else ""
        elif line.startswith("KIT_SHOT BEGIN"):
            current = [line]
        elif current is not None:
            current.append(line)
            if line == "KIT_SHOT END" or line.startswith("KIT_SHOT FAIL"):
                frames.append((label or f"frame-{len(frames) + 1}", current))
                current = None
                label = ""
    return frames


def parse_mem(lines: list[str]) -> list[dict]:
    rows = []
    for line in lines:
        at = line.find("KIT_MEM ")
        if at < 0:
            continue
        fields = dict(part.split("=", 1) for part in line[at + 8:].split() if "=" in part)
        rows.append({key: fields.get(key, "") for key in MEM_FIELDS})
    return rows


def parse_power(lines: list[str]) -> list[dict]:
    """KIT_POWER lines (a lab that measures power): one row per step."""
    rows = []
    for line in lines:
        at = line.find("KIT_POWER ")
        if at < 0:
            continue
        fields = dict(part.split("=", 1) for part in line[at + 10:].split() if "=" in part)
        if "step" in fields:
            rows.append({key: fields.get(key, "") for key in POWER_FIELDS})
    return rows


METRIC_RE = re.compile(r"LAB_METRIC name=(\S+) value=(-?\d+(?:\.\d+)?)(?: unit=(\S+))?")


def parse_metrics(lines: list[str]) -> list[dict]:
    """LAB_METRIC lines, in order: a lab's own numbers (timings, counts) for the summary."""
    rows = []
    for line in lines:
        found = METRIC_RE.search(line)
        if found:
            rows.append({"name": found[1], "value": float(found[2]), "unit": found[3] or ""})
    return rows


def _safe_name(label: str) -> str:
    return re.sub(r"[^A-Za-z0-9_.-]", "_", label) or "frame"


def process_run(run_dir: Path) -> dict:
    """Turns serial.log into shots/*.png and mem.csv. Returns counts for run.json."""
    from kitfw import shot as kit_shot
    lines = (run_dir / "serial.log").read_bytes().decode(errors="replace").splitlines()
    shots_dir = run_dir / "shots"
    shots, failed = [], []
    for label, frame in split_frames(lines):
        name = _safe_name(label)
        try:
            width, height, data = kit_shot.decode_frame(frame)
        except kit_shot.FrameError as exc:
            failed.append(f"{name}: {exc}")
            continue
        path = shots_dir / f"{name}.png"
        kit_shot.rgb565_to_png(width, height, data, path)
        shots.append(path.name)
    mem = parse_mem(lines)
    with (run_dir / "mem.csv").open("w", newline="", encoding="utf-8") as handle:
        writer = csv.DictWriter(handle, fieldnames=MEM_FIELDS)
        writer.writeheader()
        writer.writerows(mem)
    power = parse_power(lines)
    if power:
        with (run_dir / "power.csv").open("w", newline="", encoding="utf-8") as handle:
            writer = csv.DictWriter(handle, fieldnames=POWER_FIELDS)
            writer.writeheader()
            writer.writerows(power)
    from kitfw import frame_report
    frames = frame_report.parse("\n".join(lines))
    if frames["windows"]:
        (run_dir / "frames.json").write_text(json.dumps(frames, indent=2) + "\n", encoding="utf-8")
    metrics = parse_metrics(lines)
    checkpoints = [m.group(1) for line in lines if (m := re.search(r"LAB_CHECKPOINT name=(\S+)", line))]
    failures = [line[line.find("LAB_FAILED"):].strip() for line in lines if "LAB_FAILED" in line]
    return {"shots": shots, "shot_failures": failed, "mem_samples": len(mem), "checkpoints": checkpoints,
            "lab_failures": failures, "power_steps": len(power), "frame_windows": frames["windows"],
            "metrics": metrics}


def run(lab: KitLab, board: str, port: str = "", seconds: int = 0, flash_first: bool = True, config=None,
        variant: str = "") -> Path:
    config = config or _config()
    lab.variant_defaults(variant)  # an unknown variant fails before anything is flashed
    if flash_first:
        run_target, kind = flash(lab, board, port, config, variant=variant)
    else:
        run_target, kind = resolve_board(config, board, port)
    stamp = datetime.now(timezone.utc)
    run_id = f"{stamp:%Y%m%d-%H%M%S}-{run_target.board.name}" + (f"-{variant}" if variant else "")
    run_dir = RUNS_DIR / lab.name / run_id
    done = capture_until_done(run_target.device, run_dir / "serial.log", seconds or lab.run_seconds, lab.name)
    info = {"lab": lab.name, "lab_id": lab.lab_id, "title": lab.title, "run_id": run_id,
            "board": run_target.board.name, "type": kind, "target": run_target.target, "commit": _git_commit(),
            "started_utc": stamp.isoformat(timespec="seconds"), "finished": done, "variant": variant}
    info.update(process_run(run_dir))
    (run_dir / "run.json").write_text(json.dumps(info, indent=2) + "\n", encoding="utf-8")
    print(summary_text(run_dir))
    print(f"Run saved in {run_dir.relative_to(ROOT)} (not committed). kit lab promote {lab.name} saves a summary.")
    if not done:
        raise KitLabError("the walk did not reach LAB_DONE; see serial.log")
    return run_dir


def shot(lab: KitLab, board: str, port: str = "", config=None) -> Path:
    from kitfw import shot as kit_shot
    config = config or _config()
    run_target, _ = resolve_board(config, board, port)
    width, height, data = kit_shot.decode_frame(kit_shot.capture(run_target.device))
    path = RUNS_DIR / lab.name / "shots" / f"{datetime.now():%Y%m%d-%H%M%S}-{run_target.board.name}.png"
    kit_shot.rgb565_to_png(width, height, data, path)
    print(f"Saved {width}x{height}: {path.relative_to(ROOT)}")
    return path


# --- lab servers -------------------------------------------------------------------------------

def server_paths(lab: KitLab) -> tuple[Path, Path, Path]:
    """(server script, its requirements.txt, the lab's own virtual environment under build/)."""
    if not lab.server.get("path"):
        raise KitLabError(f"{lab.name} has no server (lab.yaml server.path)")
    script = ROOT / lab.server["path"]
    return script, script.parent / "requirements.txt", ROOT / "build/labs" / lab.folder.name / "server-venv"


def venv_python(venv: Path) -> Path:
    return venv / ("Scripts/python.exe" if os.name == "nt" else "bin/python")


def prepare_server_env(lab: KitLab) -> Path:
    """Creates the lab's virtual environment and installs its requirements when they change.
    The packages stay out of the repo's shared environment. Returns its Python."""
    _, requirements, venv = server_paths(lab)
    python = venv_python(venv)
    if not python.is_file():
        print(f"Creating {venv.relative_to(ROOT)}")
        subprocess.run([sys.executable, "-m", "venv", str(venv)], check=True)
    if requirements.is_file():
        stamp = venv / "requirements.installed"
        wanted = requirements.read_text(encoding="utf-8")
        if not stamp.is_file() or stamp.read_text(encoding="utf-8") != wanted:
            print(f"Installing {requirements.relative_to(ROOT)}")
            subprocess.run([str(python), "-m", "pip", "install", "-q", "--disable-pip-version-check", "-r",
                            str(requirements)], check=True)
            stamp.write_text(wanted, encoding="utf-8")
    return python


def serve(lab: KitLab, port: int = 0) -> int:
    script, _, _ = server_paths(lab)
    python = prepare_server_env(lab)
    env = dict(os.environ)
    env["PYTHONPATH"] = os.pathsep.join(filter(None, [str(ROOT / "tools"), env.get("PYTHONPATH", "")]))
    if lab.server.get("link"):
        env["RELAY_ROOMS"] = str(LINK_ROOMS)
        if not LINK_ROOMS.is_file():
            print("No board has a room yet: kit lab build or run this lab for a board first.")
    port = port or int(lab.server.get("port", 8790))
    return subprocess.run([str(python), str(script), "--port", str(port)], cwd=ROOT, env=env).returncode


# --- summaries -------------------------------------------------------------------------------

def list_runs(lab_name: str, runs_dir: Path = RUNS_DIR) -> list[Path]:
    base = runs_dir / lab_name
    return sorted((p for p in base.iterdir() if (p / "run.json").is_file()), key=lambda p: p.name) \
        if base.is_dir() else []


def find_run(lab_name: str, run_id: str = "", runs_dir: Path = RUNS_DIR) -> Path:
    runs = list_runs(lab_name, runs_dir)
    if not runs:
        raise KitLabError(f"No local runs for {lab_name}; run kit lab run {lab_name} --board <board> first")
    if not run_id:
        return runs[-1]
    for path in runs:
        if path.name == run_id:
            return path
    raise KitLabError(f"No run {run_id} for {lab_name}")


def _kb(value: str, pool: str = "1") -> str:
    """KB with one decimal. pool is lv_total for LVGL columns: 0 means no LVGL pool to report."""
    if not value.isdigit() or (pool.isdigit() and int(pool) == 0):
        return "-"
    return f"{int(value) / 1024:.1f}"


def _power_lines(run_dir: Path) -> list[str]:
    """Power tables from power.csv: steps saved on the board from an unplugged run, then this run's."""
    path = run_dir / "power.csv"
    if not path.is_file():
        return []
    with path.open(encoding="utf-8") as handle:
        rows = list(csv.DictReader(handle))
    out = []
    for saved, heading in (("1", "Power, saved on the board (last unplugged run)"), ("0", "Power, this run")):
        group = [row for row in rows if (row["saved"] or "0") == saved]
        if not group:
            continue
        out += [f"## {heading}", "", "| Step | mA | Min | Max | mV | Note |", "|---|---|---|---|---|---|"]
        for row in group:
            if row["skipped"]:
                note = f"skipped ({row['skipped']})"
            elif row["source"] != "ina226":
                note = "no meter on this board: read a USB meter"
            elif row["pack"] != "1":
                note = "pack not the supply (on USB?)"
            else:
                note = ""
            values = [row[key] or "-" for key in ("ma", "ma_min", "ma_max", "mv")]
            out.append(f"| {row['step']} | {' | '.join(values)} | {note} |")
        out.append("")
    return out


def _metric_value(value: float) -> str:
    return str(int(value)) if float(value).is_integer() else f"{value:.1f}"


def _metric_lines(info: dict) -> list[str]:
    metrics = info.get("metrics") or []
    if not metrics:
        return []
    out = ["## Metrics", "", "| Metric | Value | Unit |", "|---|---|---|"]
    out += [f"| {m['name']} | {_metric_value(m['value'])} | {m['unit']} |" for m in metrics]
    return out + [""]


def summary_text(run_dir: Path, shot_links: str = "") -> str:
    """Markdown summary of one run. shot_links, when set, is the folder the shots are linked from."""
    info = json.loads((run_dir / "run.json").read_text(encoding="utf-8"))
    with (run_dir / "mem.csv").open(encoding="utf-8") as handle:
        mem = list(csv.DictReader(handle))
    lines = [f"# {info['lab_id']} {info['title']}: run {info['run_id']}", "",
             f"- Board: {info['board']} ({info['type']}, {info['target']})",
             *([f"- Variant: {info['variant']}"] if info.get("variant") else []),
             f"- Commit: {info['commit']}",
             f"- Started: {info['started_utc']}",
             f"- Result: {'walk finished' if info['finished'] else 'walk did not finish'}",
             f"- Checkpoints: {', '.join(info['checkpoints']) or 'none'}",
             "- Memory: kit firmware (32-bit)", ""]
    if info.get("lab_failures"):
        lines += ["## Failures", "", *[f"- `{item}`" for item in info["lab_failures"]], ""]
    if mem:
        lines += ["## Memory (KB)", "",
                  "| Checkpoint | Internal free | Internal low | PSRAM free | LVGL free | LVGL largest | LVGL most used |",
                  "|---|---|---|---|---|---|---|"]
        for row in mem:
            lines.append(f"| {row['phase']} | {_kb(row['int_free'])} | {_kb(row['int_min'])} | "
                         f"{_kb(row['psram_free'])} | {_kb(row['lv_free'], row['lv_total'])} | "
                         f"{_kb(row['lv_big'], row['lv_total'])} | {_kb(row['lv_max_used'], row['lv_total'])} |")
        if not any(row.get("lv_total", "").isdigit() and int(row["lv_total"]) > 0 for row in mem):
            lines += ["", "LVGL uses the system allocator on this board (no LVGL pool), so its columns are empty."]
        lowest = min((int(r["int_free"]) for r in mem if r["int_free"].isdigit()), default=None)
        if lowest is not None:
            lines += ["", f"Lowest internal free: {lowest / 1024:.1f} KB."]
        lines.append("")
    lines += _power_lines(run_dir)
    lines += _metric_lines(info)
    if (run_dir / "frames.json").is_file():
        from kitfw import frame_report
        lines += [frame_report.markdown(json.loads((run_dir / "frames.json").read_text(encoding="utf-8")))]
    if info["shots"]:
        lines += ["## Screenshots", ""]
        for name in info["shots"]:
            lines.append(f"![{Path(name).stem}]({shot_links}/{name})" if shot_links else f"- {name}")
        lines.append("")
    if info.get("shot_failures"):
        lines += ["Screenshots that did not decode:", "", *[f"- {item}" for item in info["shot_failures"]], ""]
    return "\n".join(lines)


def promote(lab: KitLab, run_id: str = "", notes: str = "", runs_dir: Path = RUNS_DIR,
            evidence_dir: Path = EVIDENCE_DIR) -> Path:
    """Saves a run's summary and screenshots under docs/labs/evidence/<lab>/summaries/ for commit."""
    run_dir = find_run(lab.name, run_id, runs_dir)
    slug = f"lab-{lab.lab_id.split('-')[-1]}" if lab.lab_id else lab.name
    dest = evidence_dir / slug / "summaries"
    shots_dest = dest / run_dir.name
    dest.mkdir(parents=True, exist_ok=True)
    if (run_dir / "shots").is_dir():
        shutil.copytree(run_dir / "shots", shots_dest, dirs_exist_ok=True)
    text = summary_text(run_dir, shot_links=run_dir.name)
    text += "\n## Notes\n\n" + (notes.strip() or "(Add findings here before committing.)") + "\n"
    path = dest / f"{run_dir.name}.md"
    path.write_text(text, encoding="utf-8", newline="\n")
    return path


def latest_variant_runs(lab: KitLab, runs_dir: Path = RUNS_DIR) -> dict[str, Path]:
    """The latest run of each variant, in lab.yaml order. Variants never run are left out."""
    found: dict[str, Path] = {}
    for path in list_runs(lab.name, runs_dir):
        variant = json.loads((path / "run.json").read_text(encoding="utf-8")).get("variant", "")
        if variant:
            found[variant] = path  # list_runs is oldest first, so the last one wins
    return {v: found[v] for v in lab.variants if v in found}


def _lowest(rows: list[dict], key: str) -> int | None:
    values = [int(r[key]) for r in rows if (r.get(key) or "").isdigit()]
    return min(values) if values else None


def matrix_table(lab: KitLab, runs: dict[str, Path]) -> str:
    """One table across variants: frames per mark, metrics, and memory low points."""
    if not runs:
        return f"No variant runs for {lab.name}; run kit lab matrix {lab.name} --board <board> first.\n"
    infos = {v: json.loads((p / "run.json").read_text(encoding="utf-8")) for v, p in runs.items()}
    frames = {v: json.loads((p / "frames.json").read_text(encoding="utf-8")) if (p / "frames.json").is_file()
              else {"marks": {}, "overall": {}} for v, p in runs.items()}
    mems = {}
    for v, p in runs.items():
        with (p / "mem.csv").open(encoding="utf-8") as handle:
            mems[v] = list(csv.DictReader(handle))
    names = list(runs)
    head = "| | " + " | ".join(names) + " |"
    rule = "|---|" + "---|" * len(names)
    out = [f"# {lab.lab_id} {lab.title}: variants", ""]
    for v in names:
        info = infos[v]
        out.append(f"- {v}: run {info['run_id']}, board {info['board']}, commit {info['commit']}"
                   + ("" if info["finished"] else " (walk did not finish)"))
    if len({infos[v]["commit"] for v in names}) > 1:
        out += ["", "**These runs come from different commits; rerun the matrix before comparing.**"]
    if len({infos[v]["board"] for v in names}) > 1:
        out += ["", "**These runs come from different kits.**"]
    marks: list[str] = []
    for v in names:
        marks += [m for m in frames[v]["marks"] if m not in marks]
    if marks:
        out += ["", "## Average frame ms per mark (frames over 33 ms)", "", head, rule]
        for mark in marks + ["all"]:
            cells = []
            for v in names:
                s = frames[v]["overall"] if mark == "all" else frames[v]["marks"].get(mark)
                cells.append(f"{s['frame_avg_ms']} ({s['slow']})" if s else "-")
            out.append(f"| {'**all**' if mark == 'all' else mark} | " + " | ".join(cells) + " |")
    metric_names: list[str] = []
    for v in names:
        metric_names += [m["name"] for m in infos[v].get("metrics", []) if m["name"] not in metric_names]
    if metric_names:
        out += ["", "## Metrics", "", head, rule]
        for name in metric_names:
            cells = []
            for v in names:
                found = [m for m in infos[v].get("metrics", []) if m["name"] == name]
                cells.append(f"{_metric_value(found[-1]['value'])} {found[-1]['unit']}".strip() if found else "-")
            out.append(f"| {name} | " + " | ".join(cells) + " |")
    out += ["", "## Memory low points (KB)", "", head, rule]
    for key, title in (("int_free", "Internal free, lowest"), ("int_min", "Internal, lowest ever"),
                       ("int_big", "Internal largest block, lowest"), ("dma_free", "DMA free, lowest"),
                       ("psram_free", "PSRAM free, lowest")):
        cells = []
        for v in names:
            low = _lowest(mems[v], key)
            cells.append(f"{low / 1024:.1f}" if low is not None else "-")
        out.append(f"| {title} | " + " | ".join(cells) + " |")
    cells = []
    for v in names:
        rows = [r for r in mems[v] if (r.get("lv_total") or "").isdigit() and int(r["lv_total"]) > 0]
        peak = max((int(r["lv_max_used"]) for r in rows if (r.get("lv_max_used") or "").isdigit()), default=None)
        cells.append(f"{peak / 1024:.1f}" if peak is not None else "-")
    out.append("| LVGL most used | " + " | ".join(cells) + " |")
    return "\n".join(out) + "\n"


def matrix(lab: KitLab, board: str, port: str = "", seconds: int = 0, config=None) -> str:
    """Builds, flashes and runs every variant on one board, then returns the table."""
    if not lab.variants:
        raise KitLabError(f"{lab.name} has no variants in lab.yaml")
    config = config or _config()
    runs: dict[str, Path] = {}
    failed = []
    for variant in lab.variants:
        print(f"=== {lab.name} variant {variant} ===")
        try:
            runs[variant] = run(lab, board, port, seconds, config=config, variant=variant)
        except KitLabError as exc:
            print(f"ERROR: {variant}: {exc}", file=sys.stderr)
            failed.append(variant)
            found = latest_variant_runs(lab).get(variant)
            if found is not None:
                runs[variant] = found
    text = matrix_table(lab, runs)
    if failed:
        text += f"\nVariants that did not finish: {', '.join(failed)}.\n"
    return text


def clean_runs(lab_name: str, runs_dir: Path = RUNS_DIR) -> int:
    base = runs_dir / lab_name
    count = len(list_runs(lab_name, runs_dir))
    if base.is_dir():
        shutil.rmtree(base)
    return count


# --- command line ----------------------------------------------------------------------------

def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(prog="kit lab", description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = parser.add_subparsers(dest="action", required=True)
    sub.add_parser("list", help="List labs")
    new_p = sub.add_parser("new", help="Copy the starter into a new lab")
    new_p.add_argument("name")
    new_p.add_argument("--title", default="")
    for action in ("build", "flash", "run", "shot", "help", "runs", "summary", "promote", "clean-runs", "server",
                   "matrix", "matrix-table"):
        p = sub.add_parser(action)
        p.add_argument("lab")
        p.add_argument("--board", default=os.environ.get("BOARD", ""),
                       help="a board type (box3, tab5) or a board named in config/local.yaml")
        p.add_argument("--port", default=os.environ.get("PORT", ""))
        p.add_argument("--seconds", type=int, default=int(os.environ.get("SECONDS_LIMIT", "0") or 0))
        p.add_argument("--run", default=os.environ.get("RUN", ""))
        p.add_argument("--no-flash", action="store_true")
        p.add_argument("--notes", default="")
        p.add_argument("--variant", default=os.environ.get("VARIANT", ""))
    args = parser.parse_args(argv)
    try:
        if args.action == "list":
            for lab in discover().values():
                print(f"{lab.name:8} {lab.lab_id:7} {lab.title}  ({lab.folder.relative_to(ROOT)})")
            return 0
        if args.action == "new":
            dest = new_lab(args.name, args.title)
            lab = load_lab(dest / "lab.yaml")
            print(f"Created {dest.relative_to(ROOT)} ({lab.name}). Next: kit lab run {lab.name} --board <board>")
            return 0
        lab = get(args.lab)
        if args.action == "help":
            print(f"{lab.lab_id} {lab.title} ({lab.folder.relative_to(ROOT)}); boards: {', '.join(lab.boards)}")
            print((lab.folder / "README.md").read_text(encoding="utf-8") if (lab.folder / "README.md").is_file()
                  else "")
            return 0
        if args.action == "build":
            if args.board and args.board in kit_host.board_types():
                build(lab, args.board, variant=args.variant)
            elif args.board:
                config = _config()
                run_target, kind = resolve_board(config, args.board, args.port)
                build(lab, kind, config, run_target, args.variant)
            else:
                for board in lab.boards:
                    build(lab, board, variant=args.variant)
            return 0
        if args.action == "flash":
            flash(lab, args.board, args.port, variant=args.variant)
            return 0
        if args.action == "run":
            run(lab, args.board, args.port, args.seconds, flash_first=not args.no_flash, variant=args.variant)
            return 0
        if args.action == "matrix":
            print(matrix(lab, args.board, args.port, args.seconds))
            return 0
        if args.action == "matrix-table":
            print(matrix_table(lab, latest_variant_runs(lab)))
            return 0
        if args.action == "shot":
            shot(lab, args.board, args.port)
            return 0
        if args.action == "runs":
            runs = list_runs(lab.name)
            for path in runs:
                info = json.loads((path / "run.json").read_text(encoding="utf-8"))
                state = "finished" if info["finished"] else "unfinished"
                variant = f"  variant={info['variant']}" if info.get("variant") else ""
                print(f"{path.name}  {info['board']:8}  {state}  shots={len(info['shots'])} mem={info['mem_samples']}"
                      f"{variant}")
            if not runs:
                print(f"No local runs for {lab.name}.")
            return 0
        if args.action == "summary":
            print(summary_text(find_run(lab.name, args.run)))
            return 0
        if args.action == "promote":
            path = promote(lab, args.run, args.notes)
            print(f"Saved {path.relative_to(ROOT)}. Add notes, then commit it.")
            return 0
        if args.action == "server":
            return serve(lab, int(os.environ.get("SERVER_PORT", "0") or 0))
        if args.action == "clean-runs":
            print(f"Deleted {clean_runs(lab.name)} local runs of {lab.name}.")
            return 0
    except (KitLabError, kit_host.HostError, subprocess.SubprocessError, OSError) as exc:
        print(f"ERROR: {exc}", file=sys.stderr)
        return 1
    except Exception as exc:  # screenshot errors carry their own message
        if type(exc).__name__ == "FrameError":
            print(f"ERROR: {exc}", file=sys.stderr)
            return 1
        raise
    return 1
