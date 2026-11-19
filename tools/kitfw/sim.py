"""Lab simulator: draws a lab's screens on the PC with its real LVGL code, no board needed.

    kit lab sim <lab> [--board box3|tab5] [--out DIR]     e.g. kit lab sim lab00 --board tab5

A lab opts in with a sim/ folder: sim.cmake lists its screen sources, and one file
provides lab_sim_scene() (tools/sim/lab_sim.h) plus stand-ins for hardware.
The build is 32-bit, as the kits and the host tests (kitfw/host_build.py).

PNGs and a contact sheet go to artifacts/labs/<name>/sim/<time>/ (not committed).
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
SHOT_RE = re.compile(r"SIM_SHOT name=(\S+) file=(.+?) width=(\d+) height=(\d+)")


class SimError(Exception):
    pass


def lab_folder(name: str) -> Path:
    """lab00 -> labs/lab-00-*; a folder name works too."""
    match = re.fullmatch(r"lab(\d{2})[a-z0-9]*", name)
    found = sorted(LABS.glob(f"lab-{match.group(1)}-*")) if match else [LABS / name]
    found = [p for p in found if p.is_dir()]
    if not found:
        raise SimError(f"No lab folder for {name}")
    folder = found[0]
    if not (folder / "sim/sim.cmake").is_file():
        raise SimError(f"{folder.name} has no sim/sim.cmake; see tools/sim/lab_sim.h to add one")
    return folder


def lvgl_dir() -> Path:
    """LVGL_DIR, or the pinned LVGL release under build/lvgl (fetched on first use)."""
    explicit = os.environ.get("LVGL_DIR", "").strip()
    if explicit:
        return Path(explicit)
    from kitfw import fetch_lvgl
    return fetch_lvgl.ensure()


def build(folder: Path) -> Path:
    from kitfw.host_build import BITS, _toolchain
    out = ROOT / "build/lab-sim" / f"{folder.name}-{BITS}"
    out.mkdir(parents=True, exist_ok=True)
    configure, env = _toolchain()
    cmake = shutil.which("cmake", path=env.get("PATH")) or "cmake"
    lvgl = lvgl_dir()
    print(f"Building the simulator for {folder.name} ({BITS}-bit, LVGL from {lvgl.relative_to(ROOT)})")
    for command in ([cmake, "-S", str(SOURCE), "-B", str(out), "-DCMAKE_BUILD_TYPE=Release",
                     f"-DLVGL_DIR={lvgl.as_posix()}", f"-DLAB_SIM={(folder / 'sim').as_posix()}", *configure],
                    [cmake, "--build", str(out), "-j", "8"]):
        result = subprocess.run(command, env=env, text=True, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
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


def run(name: str, out_dir: Path | None = None, width: int = 320, height: int = 240) -> Path:
    from kitfw import shot as kit_shot
    folder = lab_folder(name)
    exe = build(folder)
    short = re.sub(r"^lab-(\d{2})-.*$", r"lab\1", folder.name)
    out_dir = out_dir or ROOT / "artifacts/labs" / short / "sim" / datetime.now().strftime("%Y%m%d-%H%M%S")
    out_dir.mkdir(parents=True, exist_ok=True)
    result = subprocess.run([str(exe), str(out_dir), str(width), str(height)], text=True,
                            stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=120)
    if result.returncode:
        raise SimError(f"the simulator stopped (exit {result.returncode}):\n{result.stdout[-3000:]}")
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
    for png in pngs:
        print(f"  {png.relative_to(ROOT)}")
    print(f"Contact sheet: {(out_dir / 'contact-sheet.png').relative_to(ROOT)} (not committed)")
    return out_dir


def main(argv: list[str] | None = None) -> int:
    from kitfw import host as kit_host
    parser = argparse.ArgumentParser(prog="kit lab sim", description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("lab")
    parser.add_argument("--out", default="")
    parser.add_argument("--board", default=os.environ.get("BOARD", "box3"),
                        help="the board type whose display size to draw at (boards/<type>/board.yaml)")
    parser.add_argument("--size", default=os.environ.get("SIZE", ""), help="WIDTHxHEIGHT, in place of --board")
    args = parser.parse_args(argv)
    try:
        if args.size:
            width, height = (int(v) for v in args.size.lower().split("x"))
        else:
            kind = kit_host.board_type(kit_host.build_type(args.board))
            width, height = kind.width, kind.height
        run(args.lab, Path(args.out) if args.out else None, width, height)
    except (SimError, kit_host.HostError) as exc:
        print(f"ERROR: {exc}", file=sys.stderr)
        return 1
    return 0
