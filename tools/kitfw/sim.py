"""PC renderer: draws a project's screens on the PC with its real LVGL code, no board needed.

    kit lab sim <lab> [--board box3|tab5] [--out DIR] [--save | --check] [--compare DIR]
    kit sim [--board box3|tab5] [--project DIR] [...]       an app, in its folder
    kit sim diff <before> <after> [--out DIR] [--check]     two renders, side by side (kitfw/sim_diff.py)

A lab or an app opts in with a sim/ folder: sim.cmake lists its screen sources, and one file
provides lab_sim_scene() (tools/sim/lab_sim.h) plus stand-ins for hardware.
The build is 32-bit, as the kits and the host tests (kitfw/host_build.py).

PNGs, a contact sheet and frames.txt go to artifacts/ (labs: artifacts/labs/<name>/sim/, apps:
<app>/artifacts/sim/), not committed. frames.txt has one line per scene: the hash of its pixels
and LVGL's pool use. Time is simulated, so the same code draws the same pixels on every run.

  --save      keep this run's hashes as the project's sim/frames.<board>.txt (commit it)
  --check     exit 1 when any scene draws differently from sim/frames.<board>.txt
  --compare   diff pictures and report.html against an earlier render folder

What this cannot show: anything on the glass (panel timing, SPI tearing), touch feel,
frame rate, or memory as the board has it. Those need a board.
"""
from __future__ import annotations

import argparse
import os
import re
import shutil
import subprocess
import sys
from datetime import datetime
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]

SOURCE = ROOT / "tools/sim"
LABS = ROOT / "labs"
OVERFLOW_RE = re.compile(r"^SIM_OVERFLOW (.*)$", re.MULTILINE)
SHOT_RE = re.compile(r"SIM_SHOT name=(\S+) file=(.+?) width=(\d+) height=(\d+)(.*)$", re.MULTILINE)


class SimError(Exception):
    pass


def _with_sim(folder: Path) -> Path:
    if not (folder / "sim/sim.cmake").is_file():
        raise SimError(f"{folder.name} has no sim/sim.cmake; see tools/sim/lab_sim.h to add one")
    return folder


def lab_folder(name: str) -> Path:
    """lab00 -> labs/lab-00-*; a lab folder name, or any project folder with sim/, works too."""
    path = Path(name)
    if path.is_dir() and (path / "sim").is_dir():
        return _with_sim(path.resolve())
    match = re.fullmatch(r"lab(\d{2})[a-z0-9]*", name)
    found = sorted(LABS.glob(f"lab-{match.group(1)}-*")) if match else [LABS / name]
    found = [p for p in found if p.is_dir()]
    if not found:
        raise SimError(f"No lab folder for {name}")
    return _with_sim(found[0])


def short_name(folder: Path) -> str:
    return re.sub(r"^lab-(\d{2})-.*$", r"lab\1", folder.name)


def is_lab(folder: Path) -> bool:
    return folder.parent.resolve() == LABS.resolve()


def lvgl_dir() -> Path:
    """LVGL_DIR, or the pinned LVGL release under build/lvgl (fetched on first use)."""
    explicit = os.environ.get("LVGL_DIR", "").strip()
    if explicit:
        return Path(explicit)
    from kitfw import fetch_lvgl
    return fetch_lvgl.ensure()


def _shown(path: Path) -> str:
    try:
        return str(path.relative_to(ROOT))
    except ValueError:
        return str(path)


def build(folder: Path) -> Path:
    from kitfw.host_build import BITS, _toolchain
    out = (ROOT / "build/lab-sim" / f"{folder.name}-{BITS}") if is_lab(folder) else folder / "build" / f"sim-{BITS}"
    out.mkdir(parents=True, exist_ok=True)
    configure, env = _toolchain()
    cmake = shutil.which("cmake", path=env.get("PATH")) or "cmake"
    lvgl = lvgl_dir()
    print(f"Building the renderer for {folder.name} ({BITS}-bit, LVGL from {_shown(lvgl)})")
    for command in ([cmake, "-S", str(SOURCE), "-B", str(out), "-DCMAKE_BUILD_TYPE=Release",
                     f"-DLVGL_DIR={lvgl.as_posix()}", f"-DLAB_SIM={(folder / 'sim').as_posix()}", *configure],
                    [cmake, "--build", str(out), "-j", "8"]):
        result = subprocess.run(command, env=env, text=True, encoding="utf-8", errors="replace",
                                stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
        if result.returncode:
            raise SimError(result.stdout[-6000:])
    exe = out / ("lab_sim.exe" if (out / "lab_sim.exe").is_file() else "lab_sim")
    return exe


def contact_sheet(pngs: list[Path], path: Path, columns: int = 3) -> None:
    from PIL import Image, ImageDraw
    images = [Image.open(p) for p in pngs]
    w, h = images[0].size
    label = 18
    rows = (len(images) + columns - 1) // columns
    sheet = Image.new("RGB", (columns * (w + 8) + 8, rows * (h + label + 8) + 8), (40, 40, 40))
    draw = ImageDraw.Draw(sheet)
    for i, (image, png) in enumerate(zip(images, pngs)):
        x = 8 + (i % columns) * (w + 8)
        y = 8 + (i // columns) * (h + label + 8)
        draw.text((x, y), png.stem, fill=(230, 230, 230))
        sheet.paste(image, (x, y + label))
    sheet.save(path)


def frame_lines(output: str) -> list[str]:
    """SIM_SHOT lines -> frames.txt lines: '<scene> hash=... pool_used=... ...'."""
    return [f"{found[1]}{found[5].rstrip()}" for found in SHOT_RE.finditer(output)]


def hashes(text: str) -> dict[str, str]:
    """frames.txt lines -> {scene: hash}."""
    found = {}
    for line in text.splitlines():
        parts = line.split()
        tags = dict(p.split("=", 1) for p in parts[1:] if "=" in p)
        if parts and "hash" in tags:
            found[parts[0]] = tags["hash"]
    return found


def changed_scenes(baseline: str, current: str) -> list[tuple[str, str]]:
    """(scene, what) for every scene whose hash differs, plus new and missing scenes."""
    old, new = hashes(baseline), hashes(current)
    out = []
    for scene in sorted(set(old) | set(new)):
        if scene not in new:
            out.append((scene, "missing"))
        elif scene not in old:
            out.append((scene, "new"))
        elif old[scene] != new[scene]:
            out.append((scene, "changed"))
    return out


def baseline_path(folder: Path, board: str) -> Path:
    return folder / "sim" / f"frames.{board}.txt"


def run(name: str, out_dir: Path | None = None, width: int = 320, height: int = 240, board: str = "") -> Path:
    from kitfw import shot as kit_shot
    folder = lab_folder(name)
    exe = build(folder)
    stamp = datetime.now().strftime("%Y%m%d-%H%M%S") + (f"-{board}" if board else f"-{width}x{height}")
    default = (ROOT / "artifacts/labs" / short_name(folder) / "sim" if is_lab(folder)
               else folder / "artifacts" / "sim")
    out_dir = out_dir or default / stamp
    out_dir.mkdir(parents=True, exist_ok=True)
    result = subprocess.run([str(exe), str(out_dir), str(width), str(height)], text=True,
                            encoding="utf-8", errors="replace",
                            stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=120)
    if result.returncode:
        raise SimError(f"the renderer stopped (exit {result.returncode}):\n{result.stdout[-3000:]}")
    pngs = []
    for found in SHOT_RE.finditer(result.stdout):
        raw = Path(found[2])
        png = out_dir / f"{found[1]}.png"
        kit_shot.rgb565_to_png(int(found[3]), int(found[4]), raw.read_bytes(), png)
        raw.unlink()
        pngs.append(png)
    if not pngs:
        raise SimError(f"no scenes drawn:\n{result.stdout[-3000:]}")
    contact_sheet(pngs, out_dir / "contact-sheet.png")
    # Two runs that draw the same pixels write the same hashes; pool use is LVGL's own heap.
    # LF on every system, so a baseline saved on Windows matches a render on Linux byte for byte.
    (out_dir / "frames.txt").write_text("\n".join(frame_lines(result.stdout)) + "\n", encoding="utf-8",
                                        newline="\n")
    # Labels past their parent or the screen: kept beside the pictures, and a failed render (finish).
    overflow = OVERFLOW_RE.findall(result.stdout)
    (out_dir / "overflow.txt").write_text("".join(line + "\n" for line in overflow), encoding="utf-8",
                                          newline="\n")
    for png in pngs:
        print(f"  {_shown(png)}")
    print(f"Contact sheet: {_shown(out_dir / 'contact-sheet.png')} (not committed)")
    return out_dir


def finish(folder: Path, out_dir: Path, board: str, save: bool, check: bool, compare: Path | None) -> int:
    """After a render: save or check the board's baseline, and diff against an earlier render."""
    status = 0
    overflow_file = out_dir / "overflow.txt"
    overflow = overflow_file.read_text(encoding="utf-8").splitlines() if overflow_file.is_file() else []
    if overflow:
        print(f"{len(overflow)} labels do not fit their parent or the screen:")
        for line in overflow:
            print(f"  {line}")
        status = 1
    baseline = baseline_path(folder, board) if board else None
    if (save or check) and baseline is None:
        raise SimError("--save and --check keep one baseline per board type; use --board, not --size")
    if save:
        shutil.copyfile(out_dir / "frames.txt", baseline)
        print(f"Saved the frame hashes to {_shown(baseline)} (commit it)")
    elif baseline is not None and baseline.is_file():
        changed = changed_scenes(baseline.read_text(encoding="utf-8"),
                                 (out_dir / "frames.txt").read_text(encoding="utf-8"))
        for scene, what in changed:
            print(f"  {what:8} {scene}")
        print(f"{len(changed)} scenes differ from {baseline.name}" if changed
              else f"Every scene matches {baseline.name}")
        if changed and check:
            status = 1
    elif check:
        raise SimError(f"no baseline to check against: {_shown(baseline)} (run once with --save)")
    if compare is not None:
        from kitfw import sim_diff
        results = sim_diff.compare(compare, out_dir)
        print(sim_diff.summary_text(results))
        print(f"Report: {_shown(out_dir / 'diff' / 'report.html')}")
    return status


def main(argv: list[str] | None = None, project: bool = False) -> int:
    """kit lab sim <lab> ... ; with project=True, kit sim for the app in --project or here."""
    argv = list(sys.argv[1:] if argv is None else argv)
    if argv[:1] == ["diff"]:
        from kitfw import sim_diff
        return sim_diff.main(argv[1:])
    from kitfw import host as kit_host
    parser = argparse.ArgumentParser(prog="kit sim" if project else "kit lab sim", description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    if project:
        parser.add_argument("--project", default="", help="the app's folder (default: KIT_PROJECT, else here)")
    else:
        parser.add_argument("lab")
    parser.add_argument("--out", default="")
    parser.add_argument("--board", default=os.environ.get("BOARD", "box3"),
                        help="the board type whose display size to draw at (boards/<type>/board.yaml)")
    parser.add_argument("--size", default=os.environ.get("SIZE", ""), help="WIDTHxHEIGHT, in place of --board")
    parser.add_argument("--save", action="store_true", help="keep this run's hashes as sim/frames.<board>.txt")
    parser.add_argument("--check", action="store_true", help="exit 1 when a scene differs from the baseline")
    parser.add_argument("--compare", default="", help="an earlier render folder: diff pictures and report.html")
    args = parser.parse_args(argv)
    try:
        if project:
            name = str(Path(args.project or os.environ.get("KIT_PROJECT", "") or os.getcwd()).resolve())
        else:
            name = args.lab
        board = ""
        if args.size:
            width, height = (int(v) for v in args.size.lower().split("x"))
        else:
            board = kit_host.build_type(args.board)
            kind = kit_host.board_type(board)
            width, height = kind.width, kind.height
        compare = Path(args.compare) if args.compare else None
        if compare is not None and not compare.is_dir():
            raise SimError(f"--compare {compare}: not a folder")
        out_dir = run(name, Path(args.out) if args.out else None, width, height, board)
        return finish(lab_folder(name), out_dir, board, args.save, args.check, compare)
    except (SimError, kit_host.HostError) as exc:
        print(f"ERROR: {exc}", file=sys.stderr)
        return 1


def check_all(out_root: Path | None = None) -> int:
    """kit lab sim-check: every lab with sim/, on each board it lists that has a saved baseline,
    rendered and checked. CI runs this; it writes into out_root/<lab>-<board>/ (default
    artifacts/sim-check/). Exit 1 when any scene differs or a render fails."""
    from kitfw import host as kit_host
    from kitfw import lab as kit_lab
    out_root = out_root or ROOT / "artifacts" / "sim-check"
    failed, checked = [], 0
    for lab in kit_lab.discover().values():
        if not (lab.folder / "sim/sim.cmake").is_file():
            continue
        for board in lab.boards:
            if not baseline_path(lab.folder, board).is_file():
                print(f"{lab.name} {board}: no sim/frames.{board}.txt, skipped (kit lab sim {lab.name} "
                      f"--board {board} --save makes one)")
                continue
            kind = kit_host.board_type(board)
            out_dir = out_root / f"{short_name(lab.folder)}-{board}"
            if out_dir.exists():
                shutil.rmtree(out_dir)
            try:
                run(str(lab.folder), out_dir, kind.width, kind.height, board)
                status = finish(lab.folder, out_dir, board, save=False, check=True, compare=None)
            except SimError as exc:
                print(f"ERROR: {lab.name} {board}: {exc}", file=sys.stderr)
                status = 1
            checked += 1
            if status:
                failed.append(f"{lab.name} {board}")
    print(f"{checked} renders checked; " + (f"{len(failed)} differ: {', '.join(failed)}" if failed
                                            else "every scene matches its baseline"))
    return 1 if failed else 0
