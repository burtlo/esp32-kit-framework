"""Memory report from KIT_MEM lines: lowest points per phase and per cycle, and a leak check.

    kit report mem <serial.log> [--json out.json]

kit_mem::sample(tag, phase, detail, withLvgl) prints the lines. A run that repeats the same
journey passes the cycle number as detail; the report then judges leaks across cycles.

Leak rule (learned the hard way): judge the LOWEST point of each cycle, not the value at the
end of it. Buffers taken and released a few seconds apart make end-of-cycle numbers step up
and down. A field leaks when every judged cycle's low is under the one before AND the lows
fall faster than the limit. One deep dip in one cycle is not a leak. The first cycles warm
caches and pools, so they are not judged. Small PSRAM swings are normal.
"""
from __future__ import annotations

import argparse
import json
import re
import sys
from pathlib import Path

MEM_RE = re.compile(r"KIT_MEM phase=(\S+) detail=(-?\d+) t=(\d+)(.*)")
FIELDS = ("int_free", "int_min", "int_big", "dma_free", "psram_free", "lv_free", "lv_big", "lv_max_used", "stack_hw")
LEAK_FIELDS = ("int_free", "psram_free", "lv_free")
WARMUP_CYCLES = 2
LEAK_BYTES_PER_CYCLE = 512


def slope(values: list[int]) -> float:
    """Theil-Sen slope: one sample that lands mid-allocation cannot fake a trend."""
    pairs = sorted((values[j] - values[i]) / (j - i) for i in range(len(values)) for j in range(i + 1, len(values)))
    if not pairs:
        return 0.0
    middle = len(pairs) // 2
    return pairs[middle] if len(pairs) % 2 else (pairs[middle - 1] + pairs[middle]) / 2


def parse(text: str) -> list[dict]:
    rows = []
    for line in text.splitlines():
        found = MEM_RE.search(line)
        if not found:
            continue
        fields = dict(part.split("=", 1) for part in found[4].split() if "=" in part)
        row = {"phase": found[1], "detail": int(found[2]), "t": int(found[3])}
        for key in FIELDS:
            if (fields.get(key) or "").lstrip("-").isdigit():
                row[key] = int(fields[key])
        row["lv_pool"] = int(fields.get("lv_total", "0") or 0) > 0
        rows.append(row)
    return rows


def lows_by(rows: list[dict], key: str) -> dict:
    """{group: {field: lowest}} grouped by phase or by detail (cycle)."""
    out: dict = {}
    for row in rows:
        group = out.setdefault(row[key], {})
        for name in FIELDS:
            if name in row and (name not in group or row[name] < group[name]):
                group[name] = row[name]
    return out


def leaks(cycle_lows: dict[int, dict[str, int]], limit: int = LEAK_BYTES_PER_CYCLE,
          warmup: int = WARMUP_CYCLES) -> dict:
    """{field: {"slope": bytes per cycle, "leaking": bool}} over the cycles after warm-up."""
    judged = [cycle_lows[c] for c in sorted(cycle_lows) if c >= warmup]
    result = {}
    for name in LEAK_FIELDS:
        values = [low[name] for low in judged if name in low]
        if len(values) < 3:
            continue
        rate = slope(values)
        always_down = all(b < a for a, b in zip(values, values[1:]))
        result[name] = {"slope": round(rate, 1), "leaking": always_down and rate < -limit}
    return result


def report(rows: list[dict]) -> dict:
    cycles = lows_by([r for r in rows if r["detail"] >= 0], "detail")
    return {"samples": len(rows), "lowest": lows_by([dict(r, all="all") for r in rows], "all").get("all", {}),
            "phases": lows_by(rows, "phase"), "cycles": {str(k): v for k, v in sorted(cycles.items())},
            "leaks": leaks(cycles) if len(cycles) > WARMUP_CYCLES else {},
            "lv_pool": any(r["lv_pool"] for r in rows)}


def markdown(data: dict) -> str:
    def kb(value):
        return f"{value / 1024:.1f}" if isinstance(value, int) else "-"
    out = ["## Memory (KB, lowest per phase)", "", "| Phase | Internal free | Internal largest | DMA free | PSRAM free | "
           "LVGL free | Stack high water |", "|---|---|---|---|---|---|---|"]
    for phase, low in data["phases"].items():
        out.append(f"| {phase} | {kb(low.get('int_free'))} | {kb(low.get('int_big'))} | {kb(low.get('dma_free'))} | "
                   f"{kb(low.get('psram_free'))} | {kb(low.get('lv_free')) if data['lv_pool'] else '-'} | "
                   f"{low.get('stack_hw', '-')} |")
    if data["leaks"]:
        out += ["", f"## Leak check (cycles after {WARMUP_CYCLES} warm-up, limit {LEAK_BYTES_PER_CYCLE} B/cycle)", "",
                "| Field | Slope of lows (B/cycle) | Leaking |", "|---|---|---|"]
        for name, item in data["leaks"].items():
            out.append(f"| {name} | {item['slope']} | {'yes' if item['leaking'] else 'no'} |")
    if not data["lv_pool"]:
        out += ["", "LVGL uses the system allocator on this board (no LVGL pool)."]
    return "\n".join(out) + "\n"


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(prog="kit report mem", description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("log")
    parser.add_argument("--json", default="")
    args = parser.parse_args(argv)
    rows = parse(Path(args.log).read_bytes().decode(errors="replace"))
    if not rows:
        print("No KIT_MEM lines in the log.", file=sys.stderr)
        return 1
    data = report(rows)
    if args.json:
        Path(args.json).write_text(json.dumps(data, indent=2) + "\n", encoding="utf-8")
    print(markdown(data))
    return 1 if any(item["leaking"] for item in data["leaks"].values()) else 0
