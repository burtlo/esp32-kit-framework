"""Frame timing report from KIT_FRAME lines (kits/kit_probe, kit_frame).

Each KIT_FRAME line covers the window from the previous mark (kit_frame::mark) to this one
(marks starting with _ only reset the window and are left out):
the transition into the marked screen plus whatever it drew while settling.
KIT_FRAME_SLOW lines follow it: the window's slowest frames (up to three, only
those over 33 ms), each with the areas LVGL redrew, so a slow mark can be traced
to the redraw that cost it.
The lab runner adds this report to each run summary; it also runs alone:

    kit report frames <serial.log> [--compare <base report.json>]
"""

from __future__ import annotations

import argparse
import json
import re
import sys
from pathlib import Path

FRAME_RE = re.compile(r"KIT_FRAME mark=(\S+) cycle=(-?\d+)(.*)")
SLOW_RE = re.compile(r"KIT_FRAME_SLOW mark=(\S+) cycle=(-?\d+)(.*)")
SLOW_FIELDS = ("rank", "frame_us", "wait_us", "layout_us", "at_ms", "pixels", "flushes", "areas")
SLOW_BOXES = ("box", "big1", "big2")
SLOW_SHOWN = 15
FIELDS = ("window_ms", "frames", "slow", "frame_avg_us", "frame_max_us", "frame_max_wait_us",
          "wait_avg_us", "gap_max_us", "flushes", "pixels")


def parse(text: str) -> dict:
    """{"windows": [...], "marks": {label: summary}, "overall": summary}."""
    windows = []
    for line in text.splitlines():
        found = FRAME_RE.search(line)
        if not found or found[1].startswith("_"):
            continue  # marks starting with _ only reset the window (labs use them between steps)
        values = {key: int(value) for key, value in re.findall(r"(\w+)=(\d+)", found[3])}
        windows.append({"mark": found[1], "cycle": int(found[2]), **{k: values.get(k, 0) for k in FIELDS}})
    marks: dict[str, list[dict]] = {}
    for window in windows:
        marks.setdefault(window["mark"], []).append(window)
    return {"windows": windows,
            "marks": {label: summarize(items) for label, items in marks.items()},
            "overall": summarize(windows),
            "slow": parse_slow(text)}


def parse_slow(text: str) -> list[dict]:
    """Every KIT_FRAME_SLOW frame, slowest first."""
    frames = []
    for line in text.splitlines():
        found = SLOW_RE.search(line)
        if not found or found[1].startswith("_"):
            continue
        rest = found[3]
        values = {key: int(value) for key, value in re.findall(r"(\w+)=(\d+)(?=\s|$)", rest)}
        boxes = {key: [int(v) for v in value.split(",")]
                 for key, value in re.findall(r"(\w+)=(-?\d+,-?\d+,-?\d+,-?\d+)", rest)}
        frames.append({"mark": found[1], "cycle": int(found[2]),
                       **{k: values.get(k, 0) for k in SLOW_FIELDS},
                       **{k: boxes.get(k, [0, 0, 0, 0]) for k in SLOW_BOXES}})
    return sorted(frames, key=lambda f: -f["frame_us"])


def box_text(box: list[int]) -> str:
    x1, y1, x2, y2 = box
    return f"{x2 - x1 + 1}x{y2 - y1 + 1} at {x1},{y1}"


def summarize(items: list[dict]) -> dict:
    frames = sum(w["frames"] for w in items)
    busy_us = sum(w["frame_avg_us"] * w["frames"] for w in items)
    wait_us = sum(w["wait_avg_us"] * w["frames"] for w in items)
    worst = max(items, key=lambda w: w["frame_max_us"], default=None)
    return {
        "windows": len(items),
        "frames": frames,
        "slow": sum(w["slow"] for w in items),
        "frame_avg_ms": round(busy_us / frames / 1000, 1) if frames else 0.0,
        # The rate the screen could keep up while every frame costs the average.
        "fps_busy": round(frames * 1e6 / busy_us, 1) if busy_us else 0.0,
        "wait_share": round(wait_us / busy_us, 2) if busy_us else 0.0,
        "frame_max_ms": round(worst["frame_max_us"] / 1000, 1) if worst else 0.0,
        "frame_max_wait_ms": round(worst["frame_max_wait_us"] / 1000, 1) if worst else 0.0,
        "gap_max_ms": round(max((w["gap_max_us"] for w in items), default=0) / 1000, 1),
    }


COLUMNS = (("frames", "Frames"), ("slow", "Over 33 ms"), ("frame_avg_ms", "Avg ms"), ("fps_busy", "fps busy"),
           ("wait_share", "Wait share"), ("frame_max_ms", "Longest ms"), ("gap_max_ms", "Longest gap ms"))


def markdown(report: dict) -> str:
    if not report["windows"]:
        return "## Frames\n\nNo KIT_FRAME lines (kit_frame::attach not called?).\n"
    lines = ["## Frames", "",
             "Per mark: the transition into that screen and its settling. A frame is one refresh that drew, "
             "flushes included. Wait share is the part spent waiting on the display link. "
             "Longest gap is start to start between frames drawn in a row.", "",
             "| Mark | " + " | ".join(title for _, title in COLUMNS) + " |",
             "|---|" + "---|" * len(COLUMNS)]
    rows = list(report["marks"].items()) + [("**all**", report["overall"])]
    for label, summary in rows:
        lines.append(f"| {label} | " + " | ".join(str(summary[key]) for key, _ in COLUMNS) + " |")
    slow = report.get("slow") or []
    if slow:
        lines += ["", "### Slowest frames", "",
                  "The slowest frames of the run (up to three per mark). Layout is the time before drawing "
                  "started. Areas are what LVGL redrew, after joining; the largest is shown.", "",
                  "| Mark | ms | Wait ms | Layout ms | At ms | Pixels | Flushes | Areas | Largest area | Bounding box |",
                  "|---|---|---|---|---|---|---|---|---|---|"]
        for f in slow[:SLOW_SHOWN]:
            lines.append(f"| {f['mark']} | {f['frame_us'] / 1000:.1f} | {f['wait_us'] / 1000:.1f} | "
                         f"{f['layout_us'] / 1000:.1f} | {f['at_ms']} | {f['pixels']} | {f['flushes']} | "
                         f"{f['areas']} | {box_text(f['big1'])} | {box_text(f['box'])} |")
    return "\n".join(lines) + "\n"


def compare(base: dict, now: dict) -> str:
    base = base.get("frames", base)
    if not base.get("marks"):
        return "## Frames against base\n\nThe base run has no frame numbers.\n"
    lines = ["## Frames against base", "", "| Mark | Avg ms | fps busy | Longest ms | Over 33 ms |", "|---|---|---|---|---|"]
    rows = [(label, base["marks"].get(label), summary) for label, summary in now["marks"].items()]
    rows.append(("**all**", base.get("overall"), now["overall"]))
    for label, old, new in rows:
        if not old:
            continue
        cells = [f"{old[k]} -> {new[k]}" for k in ("frame_avg_ms", "fps_busy", "frame_max_ms", "slow")]
        lines.append(f"| {label} | " + " | ".join(cells) + " |")
    return "\n".join(lines) + "\n"


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(prog="kit report frames", description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("log")
    parser.add_argument("--compare", default="")
    args = parser.parse_args(argv)
    report = parse(Path(args.log).read_text(encoding="utf-8", errors="replace"))
    text = markdown(report)
    if args.compare:
        text += "\n" + compare(json.loads(Path(args.compare).read_text(encoding="utf-8")), report)
    sys.stdout.write(text)
    return 0
