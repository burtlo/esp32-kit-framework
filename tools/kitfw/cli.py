"""The kit tool: one entry point for every host task in esp32-kit-framework.

Run it as kit.cmd (Windows) or ./kit.sh from the framework or an app, as `kit` after
`pip install -e <framework>`, or as `python -m kitfw` with tools/ on the path.
"""
from __future__ import annotations

import argparse
import os
import subprocess
import sys
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]

HELP = """\
kit: host tasks for esp32-kit-framework. --board takes a board type (a folder under boards/:
box3, tab5) or a board named in config/local.yaml; a type is enough to build.

Setup
  kit install                          Host packages and the LVGL release for host tests
  kit idf-check                        ESP-IDF is at the path and tag in config/local.yaml
  kit devices                          Boards in config/local.yaml and connected serial ports
  kit boards                           Board types (boards/*/board.yaml)

Tests (host, no board)
  kit test [kits|tools|labs] [-v]      Kit host tests on real LVGL (32-bit), tool tests, lab tests

An app (run in the app's folder, or through its own kit.cmd / kit.sh)
  kit build [--board B]                Build (every board type by default)
  kit flash --board B                  Build for the board's type and flash it
  kit monitor --board B                ESP-IDF serial monitor
  kit run --board B                    Flash, then monitor
  kit sim [--board T] [--save|--check] [--compare DIR]
                                       Draw the app's screens on the PC (apps with sim/); baselines
                                       per board in sim/frames.<board>.txt; --compare writes a report

PC renderer
  kit sim diff <before> <after> [--out DIR] [--check]
                                       Two render folders: changed scenes, pictures, report.html

Boards
  kit shot [--board B] [--out x.png]   Save the screen of a board running kit_shot
  kit report mem <serial.log> [--json out.json]
                                       Memory report and leak check from KIT_MEM lines
  kit report frames <serial.log> [--compare base.json]
                                       Frame timing report from KIT_FRAME lines

New projects
  kit new app <folder> [--name my_app] [--title "My app"]
                                       Start an app from templates/app, with its own kit launcher
  kit new lab lab-02-thing [--title "Thing"]
                                       Copy the starter lab
  kit new relay <folder>               Copy the relay (link rooms for a board and browser pages)

Labs (labs/*/lab.yaml)
  kit lab list                         Every lab
  kit lab run <lab> --board B          Build, flash, run the scripted walk, save the run
                                       (--variant V for one variant; --seconds N to cap it)
  kit lab build <lab> [--board B]      Build for every board type the lab lists, or one
  kit lab flash <lab> --board B        Build and flash
  kit lab shot <lab> --board B         Save the board's screen now
  kit lab sim <lab> [--board T] [--save|--check] [--compare DIR]
                                       Draw the lab's screens on the PC, no board (labs with sim/)
  kit lab sim-check [--out DIR]        Every lab with sim/ on each of its boards, against its baselines
  kit lab runs <lab>                   Local runs (artifacts/labs/<name>/, not committed)
  kit lab summary <lab> [--run ID]     A run's summary: memory, frames, metrics, screenshots
  kit lab promote <lab> [--run ID] [--notes "..."]
                                       Save a summary under docs/labs/evidence/ to commit
  kit lab clean-runs <lab>             Delete local runs
  kit lab matrix <lab> --board B       Run every variant in lab.yaml, then one table
  kit lab matrix-table <lab>           The table again, from the latest run of each variant
  kit lab server <lab>                 Start the lab's own server (lab.yaml server:)
  kit lab test <lab>                   The lab's host tests (labs/<lab>/tests)
  kit lab help <lab>                   The lab's README

make runs the same tasks (make help lists the names).
"""

MAKE_HELP = """make is a thin wrapper over kit. BOARD= is a board type or a named board.
  make install | devices | boards | idf.check
  make test | test.kits | test.tools | test.labs        [VERBOSE=1]
  make shot BOARD=b [OUT=x.png]
  make report.mem LOG=serial.log [JSON=out.json] | make report.frames LOG=serial.log
  make project.new DEST=../my-app [NAME=my_app] [TITLE="My app"]
  make lab.list | lab.new NAME=lab-02-thing [TITLE=...] | lab.help
  make lab.<lab> BOARD=b [VARIANT=v] [SECONDS_LIMIT=n]  build, flash and run
  make lab.<lab>.build | .flash | .shot | .sim | .runs | .summary | .promote | .clean.runs
  make lab.<lab>.matrix | .matrix.table | .server | .test | .help
kit help shows the same tasks as kit commands.
"""


def _board_args(parser: argparse.ArgumentParser) -> None:
    parser.add_argument("--board", default=os.environ.get("BOARD", ""),
                        help="a board type (box3, tab5) or a board named in config/local.yaml")
    parser.add_argument("--port", default=os.environ.get("PORT", ""))


def _install() -> int:
    from kitfw import fetch_lvgl
    result = subprocess.run([sys.executable, "-m", "pip", "install", "-q", "--disable-pip-version-check",
                             "-r", str(ROOT / "requirements.txt")])
    if result.returncode:
        return result.returncode
    print(f"Host packages ready for {sys.executable}")
    fetch_lvgl.main()
    if not (ROOT / "config/local.yaml").is_file():
        print("Next: copy config/local.example.yaml to config/local.yaml and add your boards "
              "(kit devices shows their USB serials).")
    return 0


def _tests(scope: str, verbose: bool) -> int:
    from kitfw import lab_tests
    sys.path.insert(0, str(ROOT))
    os.chdir(ROOT)
    groups = {"kits": ["tests.test_kits"],
              "tools": ["tests.test_kit_host", "tests.test_kit_lab", "tests.test_kit_shot", "tests.test_frame_report",
                        "tests.test_mem_report", "tests.test_project_new", "tests.test_cli",
                        "tests.test_sim", "tests.test_relay_template"]}
    ok = True
    if scope in ("", "all", "kits", "tools"):
        loader = unittest.defaultTestLoader
        suite = (loader.discover("tests", top_level_dir=str(ROOT)) if scope in ("", "all")
                 else loader.loadTestsFromNames(groups[scope]))
        ok = unittest.TextTestRunner(verbosity=2 if verbose else 1).run(suite).wasSuccessful()
    if scope in ("", "all", "labs"):
        ok = lab_tests.main([]) == 0 and ok
    return 0 if ok else 1


def _report(argv: list[str]) -> int:
    if not argv or argv[0] not in ("mem", "frames"):
        print("usage: kit report mem|frames <serial.log> [...]", file=sys.stderr)
        return 2
    if argv[0] == "mem":
        from kitfw import mem_report
        return mem_report.main(argv[1:])
    from kitfw import frame_report
    return frame_report.main(argv[1:])


def _new(argv: list[str]) -> int:
    parser = argparse.ArgumentParser(prog="kit new")
    parser.add_argument("what", choices=("app", "lab", "relay"))
    parser.add_argument("dest", help="the app's or relay's folder, or the lab's folder name (lab-02-thing)")
    parser.add_argument("--name", default="")
    parser.add_argument("--title", default="")
    args = parser.parse_args(argv)
    if args.what == "lab":
        return _lab(["new", args.dest, *(["--title", args.title] if args.title else [])])
    from kitfw import new_project
    if args.what == "relay":
        try:
            dest = new_project.new_relay(Path(args.dest))
        except (new_project.ProjectError, OSError) as exc:
            print(f"ERROR: {exc}", file=sys.stderr)
            return 1
        print(f"Created {dest}. Next: python relay.py token <room>, then python relay.py serve (see its README).")
        return 0
    try:
        dest = new_project.new_project(Path(args.dest), args.name, args.title)
    except (new_project.ProjectError, OSError, subprocess.SubprocessError) as exc:
        print(f"ERROR: {exc}", file=sys.stderr)
        return 1
    launcher = "kit.cmd" if os.name == "nt" else "./kit.sh"
    print(f"Created {dest}. Next: cd there, then {launcher} build (or {launcher} flash --board <board>).")
    return 0


def _lab(argv: list[str]) -> int:
    if argv[:1] == ["sim"]:
        from kitfw import sim
        return sim.main(argv[1:])
    if argv[:1] == ["sim-check"]:
        from kitfw import sim
        return sim.check_all(Path(argv[2]) if argv[1:2] == ["--out"] and len(argv) > 2 else None)
    if argv[:1] == ["test"]:
        from kitfw import lab_tests
        return lab_tests.main(argv[1:])
    from kitfw import lab
    return lab.main(argv)


def _app(action: str, argv: list[str]) -> int:
    parser = argparse.ArgumentParser(prog=f"kit {action}")
    _board_args(parser)
    parser.add_argument("--project", default="", help="the app's folder (default: KIT_PROJECT, else here)")
    args = parser.parse_args(argv)
    from kitfw import app
    return app.main(action, args.project, args.board, args.port)


def _shot(argv: list[str]) -> int:
    parser = argparse.ArgumentParser(prog="kit shot")
    _board_args(parser)
    parser.add_argument("--out", default="", help="PNG path (default artifacts/shots/<board>/<board>-<stamp>.png)")
    args = parser.parse_args(argv)
    from kitfw import shot
    return shot.main(args.board, args.port, args.out)


def _host(action: str) -> int:
    from kitfw import host
    try:
        if action == "devices":
            print(host.devices_text())
        elif action == "idf-check":
            _, idf = host.idf_environment()
            print(f"ESP-IDF ready: {idf[1]}")
        else:
            for kind in host.board_types().values():
                print(f"{kind.type:6} {kind.title:16} {kind.target:8} {kind.width}x{kind.height}")
        return 0
    except host.HostError as exc:
        print(f"ERROR: {exc}", file=sys.stderr)
        return 1


def main(argv: list[str] | None = None) -> int:
    argv = list(sys.argv[1:] if argv is None else argv)
    if argv[:2] == ["help", "make"]:
        print(MAKE_HELP, end="")
        return 0
    if not argv or argv[0] in ("help", "-h", "--help"):
        print(HELP, end="")
        return 0
    command, rest = argv[0], argv[1:]
    if command == "install":
        return _install()
    if command in ("devices", "idf-check", "boards"):
        return _host(command)
    if command == "test":
        verbose = "-v" in rest
        scope = next((a for a in rest if not a.startswith("-")), "")
        if scope not in ("", "all", "kits", "tools", "labs"):
            print("usage: kit test [kits|tools|labs] [-v]", file=sys.stderr)
            return 2
        return _tests(scope, verbose)
    if command in ("build", "flash", "monitor", "run"):
        return _app(command, rest)
    if command == "shot":
        return _shot(rest)
    if command == "sim":
        from kitfw import sim
        return sim.main(rest, project=True)
    if command == "report":
        return _report(rest)
    if command == "new":
        return _new(rest)
    if command == "lab":
        if not rest:
            print(HELP[HELP.index("Labs ("):], end="")
            return 0
        return _lab(rest)
    print(f"kit: unknown command {command!r} (kit help lists them)", file=sys.stderr)
    return 2
