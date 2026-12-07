"""Before and after for the PC renderer: which scenes changed, where, and a page to look at them.

    kit sim diff <before> <after> [--out DIR]

<before> and <after> are folders the renderer wrote (one PNG per scene, frames.txt beside them).
For every scene in either folder this writes, into --out (default <after>/diff):

    compare-<scene>.png   before | after | diff, side by side (only for changed scenes)
    report.html           every scene with its status; changed ones first, with their pictures
    summary.json          the same as data: status, changed pixels, the box around them

A diff picture is the after frame dimmed, with every changed pixel in magenta. Two renders of the
same code draw the same pixels (time is simulated), so any changed pixel is a real change.
"""
from __future__ import annotations

import argparse
import html
import json
import sys
from dataclasses import asdict, dataclass, field
from pathlib import Path

MARK = (255, 0, 200)
GAP = 8
LABEL = 18


@dataclass
class SceneDiff:
    name: str
    status: str  # same, changed, new, missing, resized
    changed_pixels: int = 0
    total_pixels: int = 0
    box: list[int] = field(default_factory=list)  # left, top, right, bottom (exclusive) of the change
    picture: str = ""  # compare-<name>.png, relative to the report


def scenes(folder: Path) -> dict[str, Path]:
    """Scene name -> PNG, without the renderer's contact sheet and earlier diff output."""
    return {p.stem: p for p in sorted(folder.glob("*.png"))
            if p.stem != "contact-sheet" and not p.stem.startswith(("compare-", "diff-"))}


def diff_images(before, after):
    """(changed pixel count, box or None, diff picture) for two RGB images of the same size."""
    from PIL import Image, ImageChops
    before, after = before.convert("RGB"), after.convert("RGB")
    delta = ImageChops.difference(before, after).convert("L").point(lambda v: 255 if v else 0)
    box = delta.getbbox()
    changed = delta.histogram()[255] if box else 0
    dimmed = Image.blend(after, Image.new("RGB", after.size, (0, 0, 0)), 0.6)
    picture = Image.composite(Image.new("RGB", after.size, MARK), dimmed, delta)
    return changed, box, picture


def side_by_side(images: list, labels: list[str]):
    from PIL import Image, ImageDraw
    w, h = images[0].size
    sheet = Image.new("RGB", (len(images) * (w + GAP) + GAP, h + LABEL + 2 * GAP), (40, 40, 40))
    draw = ImageDraw.Draw(sheet)
    for i, (image, label) in enumerate(zip(images, labels)):
        x = GAP + i * (w + GAP)
        draw.text((x, GAP), label, fill=(230, 230, 230))
        sheet.paste(image.convert("RGB"), (x, GAP + LABEL))
    return sheet


def compare(before_dir: Path, after_dir: Path, out_dir: Path | None = None) -> list[SceneDiff]:
    from PIL import Image
    out_dir = out_dir or after_dir / "diff"
    out_dir.mkdir(parents=True, exist_ok=True)
    before, after = scenes(before_dir), scenes(after_dir)
    results = []
    for name in sorted(set(before) | set(after)):
        if name not in after:
            results.append(SceneDiff(name, "missing"))
            continue
        if name not in before:
            results.append(SceneDiff(name, "new"))
            continue
        old, new = Image.open(before[name]), Image.open(after[name])
        total = new.size[0] * new.size[1]
        if old.size != new.size:
            results.append(SceneDiff(name, "resized", total_pixels=total))
            continue
        changed, box, picture = diff_images(old, new)
        if not changed:
            results.append(SceneDiff(name, "same", 0, total))
            continue
        file = f"compare-{name}.png"
        side_by_side([old, new, picture], ["before", "after", f"diff ({changed} px)"]).save(out_dir / file)
        results.append(SceneDiff(name, "changed", changed, total, list(box), file))
    write_report(results, before_dir, after_dir, out_dir)
    return results


ORDER = {"changed": 0, "resized": 1, "new": 2, "missing": 3, "same": 4}


def write_report(results: list[SceneDiff], before_dir: Path, after_dir: Path, out_dir: Path) -> None:
    (out_dir / "summary.json").write_text(json.dumps(
        {"before": str(before_dir), "after": str(after_dir), "scenes": [asdict(r) for r in results]},
        indent=2) + "\n", encoding="utf-8")
    counts = {status: sum(r.status == status for r in results) for status in ORDER}
    shown = ", ".join(f"{n} {status}" for status, n in counts.items() if n)
    rows = []
    for r in sorted(results, key=lambda r: (ORDER[r.status], r.name)):
        detail = ""
        if r.status == "changed":
            share = 100.0 * r.changed_pixels / r.total_pixels if r.total_pixels else 0.0
            detail = f"{r.changed_pixels} px ({share:.2f} %) in x {r.box[0]}–{r.box[2]}, y {r.box[1]}–{r.box[3]}"
        rows.append(f'<tr class="{r.status}"><td>{html.escape(r.name)}</td><td>{r.status}</td>'
                    f"<td>{html.escape(detail)}</td></tr>")
    pictures = [f'<figure><figcaption>{html.escape(r.name)}</figcaption>'
                f'<img src="{html.escape(r.picture)}" alt="{html.escape(r.name)}: before, after, diff"></figure>'
                for r in sorted(results, key=lambda r: r.name) if r.picture]
    page = f"""<!DOCTYPE html>
<html lang="en"><head><meta charset="utf-8"><title>Screen changes</title>
<style>
body {{ font: 14px system-ui, sans-serif; background: #1e1e1e; color: #e6e6e6; margin: 24px; }}
table {{ border-collapse: collapse; margin-bottom: 24px; }}
td {{ padding: 4px 12px; border-bottom: 1px solid #333; }}
tr.changed td:nth-child(2), tr.resized td:nth-child(2) {{ color: #ff66d9; }}
tr.new td:nth-child(2), tr.missing td:nth-child(2) {{ color: #ffcc66; }}
tr.same td {{ color: #8a8a8a; }}
figure {{ margin: 0 0 24px; }} img {{ max-width: 100%; image-rendering: pixelated; }}
</style></head><body>
<h1>Screen changes</h1>
<p>{html.escape(shown) or "no scenes"}. Before: {html.escape(str(before_dir))}. After: {html.escape(str(after_dir))}.</p>
<table>{''.join(rows)}</table>
{''.join(pictures)}
</body></html>
"""
    (out_dir / "report.html").write_text(page, encoding="utf-8")


def summary_text(results: list[SceneDiff]) -> str:
    lines = []
    for r in sorted(results, key=lambda r: (ORDER[r.status], r.name)):
        if r.status == "same":
            continue
        extra = f" {r.changed_pixels} px" if r.status == "changed" else ""
        lines.append(f"  {r.status:8} {r.name}{extra}")
    same = sum(r.status == "same" for r in results)
    lines.append(f"{len(results) - same} of {len(results)} scenes differ")
    return "\n".join(lines)


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(prog="kit sim diff", description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("before", type=Path)
    parser.add_argument("after", type=Path)
    parser.add_argument("--out", type=Path, default=None)
    parser.add_argument("--check", action="store_true", help="exit 1 when any scene differs")
    args = parser.parse_args(argv)
    for folder in (args.before, args.after):
        if not folder.is_dir():
            print(f"ERROR: {folder} is not a folder", file=sys.stderr)
            return 1
    results = compare(args.before, args.after, args.out)
    out = args.out or args.after / "diff"
    print(summary_text(results))
    print(f"Report: {out / 'report.html'}")
    return 1 if args.check and any(r.status != "same" for r in results) else 0


if __name__ == "__main__":
    sys.exit(main())
