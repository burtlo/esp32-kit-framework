"""Build, flash and watch an app made from templates/app (kit new app).

Run from the app's folder, or through the app's own kit launcher (kit.cmd / kit.sh), which sets
KIT_PROJECT:

    kit build [--board <type or board>]   every board type by default
    kit flash --board <board>             build for that board's type and flash it
    kit monitor --board <board>           ESP-IDF's serial monitor
    kit run --board <board>               flash, then monitor

Builds go to <app>/build/<type>/, each board type with its own sdkconfig, as the labs do.
"""
from __future__ import annotations

import json
import os
import subprocess
import sys
from pathlib import Path

from kitfw import host as kit_host
from kitfw.host import HostError


def project_dir(value: str = "") -> Path:
    path = Path(value or os.environ.get("KIT_PROJECT", "") or os.getcwd()).resolve()
    if not (path / "CMakeLists.txt").is_file() or not (path / "main").is_dir():
        raise HostError(f"{path} is not an ESP-IDF app (no CMakeLists.txt and main/); "
                        "run kit from the app's folder or pass --project")
    return path


def _config() -> dict:
    try:
        return kit_host.load_local()
    except HostError:
        return {}


def build(app: Path, board: str, config: dict | None = None) -> Path:
    kind = kit_host.board_type(board)
    env, idf = kit_host.idf_environment(_config() if config is None else config)
    out = app / "build" / board
    out.mkdir(parents=True, exist_ok=True)
    kit_host.reset_stale_sdkconfig(out, app, board)
    cmd = [*idf, "-C", str(app), "-B", str(out), f"-DKIT_BOARD={board}", f"-DIDF_TARGET={kind.target}",
           f"-DSDKCONFIG={out / 'sdkconfig'}", "build"]
    print(f"Building {app.name} for {kind.title} ({board}, {kind.target}) in {out}")
    if subprocess.run(cmd, cwd=app, env=env).returncode:
        raise HostError(f"build failed for {board}")
    return out


def flash(app: Path, board: str, port: str = "") -> kit_host.Connected:
    config = kit_host.load_local()
    found = kit_host.resolve(board, port, config)
    out = build(app, found.type, config)
    meta = json.loads((out / "flasher_args.json").read_text(encoding="utf-8"))
    settings = meta["flash_settings"]
    cmd = [sys.executable, "-m", "esptool", "--chip", found.target, "--port", found.device, "write-flash",
           "--flash-mode", settings["flash_mode"], "--flash-freq", settings["flash_freq"],
           "--flash-size", settings["flash_size"]]
    for offset, filename in meta["flash_files"].items():
        cmd += [offset, str(out / filename)]
    print(f"Flashing {app.name} to {found.board.name} on {found.device}")
    subprocess.run(cmd, check=True, timeout=300)
    return found


def monitor(app: Path, board: str, port: str = "") -> int:
    config = kit_host.load_local()
    found = kit_host.resolve(board, port, config)
    env, idf = kit_host.idf_environment(config)
    out = app / "build" / found.type
    return subprocess.run([*idf, "-C", str(app), "-B", str(out), "-p", found.device, "monitor"], cwd=app,
                          env=env).returncode


def main(action: str, project: str = "", board: str = "", port: str = "") -> int:
    try:
        app = project_dir(project)
        if action == "build":
            for kind in ([kit_host.build_type(board)] if board else kit_host.board_types()):
                build(app, kind)
        elif action == "flash":
            flash(app, board, port)
        elif action == "monitor":
            return monitor(app, board, port)
        else:
            found = flash(app, board, port)
            return monitor(app, found.board.name, found.device)
        return 0
    except (HostError, subprocess.SubprocessError, OSError) as exc:
        print(f"ERROR: {exc}", file=sys.stderr)
        return 1
