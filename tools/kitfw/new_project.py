"""Start a new app from templates/app, or a relay from templates/relay.

    kit new app ../my-clock [--name my_clock] [--title "My clock"]
    kit new relay ../my-clock/relay

Copies the template into the destination (which must not exist, or be empty), names the project,
points its build at this framework by a relative path (absolute only when there is none, as across
Windows drives), and makes it a git repository. The app then uses its own launcher:
kit.cmd build (Windows) or ./kit.sh build, and kit.cmd flash --board <board>.
"""
from __future__ import annotations

import os
import re
import shutil
import subprocess
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
TEMPLATE = ROOT / "templates/app"
RELAY_TEMPLATE = ROOT / "templates/relay"
TEXT_SUFFIXES = {".txt", ".md", ".cpp", ".hpp", ".h", ".c", ".yml", ".yaml", ".projbuild", ".defaults", ".csv",
                 ".cmd", ".sh", ""}


class ProjectError(Exception):
    pass


def framework_path(start: Path, framework: Path) -> str:
    """The framework's path from start, relative when it can be (posix separators)."""
    try:
        return Path(os.path.relpath(framework.resolve(), start.resolve())).as_posix()
    except ValueError:  # another drive on Windows
        return framework.resolve().as_posix()


def new_project(dest: Path, name: str = "", title: str = "", framework: Path = ROOT, git: bool = True) -> Path:
    dest = dest.resolve()
    if dest.exists() and any(dest.iterdir()):
        raise ProjectError(f"{dest} is not empty")
    name = name or re.sub(r"[^a-z0-9]+", "_", dest.name.lower()).strip("_")
    if not re.fullmatch(r"[a-z][a-z0-9_]*", name):
        raise ProjectError("the name must be lower-case letters, digits and underscores, starting with a letter")
    title = title or name.replace("_", " ").capitalize()
    shutil.copytree(TEMPLATE, dest, dirs_exist_ok=True,
                    ignore=shutil.ignore_patterns("build", "managed_components", "sdkconfig", "sdkconfig.old",
                                                  "dependencies.lock*", "__pycache__"))
    (dest / "gitignore").rename(dest / ".gitignore")
    from_app = framework_path(dest, framework)
    absolute = Path(from_app).is_absolute()
    windows = from_app.replace("/", "\\")
    replacements = {
        "KIT_FRAMEWORK_FROM_MAIN": framework_path(dest / "main", framework),
        "KIT_FRAMEWORK_CMD": windows if absolute else f"%~dp0{windows}",
        "KIT_FRAMEWORK_SH": from_app if absolute else f'$(dirname "$0")/{from_app}',
        "KIT_FRAMEWORK_PATH": from_app,
        "APP_NAME": name,
        "APP_TITLE": title,
    }
    for path in dest.rglob("*"):
        if path.is_file() and (path.suffix in TEXT_SUFFIXES or path.name == "Kconfig.projbuild"):
            text = path.read_text(encoding="utf-8")
            for old, new in replacements.items():
                text = text.replace(old, new)
            newline = "\r\n" if path.suffix == ".cmd" else "\n"
            path.write_text(text, encoding="utf-8", newline=newline)
    if git and not (dest / ".git").exists():
        subprocess.run(["git", "init", "-q", "-b", "main"], cwd=dest, check=True)
    return dest


def new_relay(dest: Path) -> Path:
    """Copies the relay (standard library Python: rooms, test page, fake board, tests) into dest, which
    must not exist or be empty. Usually a folder inside the app's repository, beside its firmware."""
    dest = dest.resolve()
    if dest.exists() and any(dest.iterdir()):
        raise ProjectError(f"{dest} is not empty")
    shutil.copytree(RELAY_TEMPLATE, dest, dirs_exist_ok=True,
                    ignore=shutil.ignore_patterns("__pycache__", "relay-rooms.json*"))
    (dest / "gitignore").rename(dest / ".gitignore")
    return dest
