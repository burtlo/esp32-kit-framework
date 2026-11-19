"""Fetch LVGL into build/lvgl for the host tests and the PC renderer.

The firmware gets LVGL through the ESP-IDF component manager (the board packages pull it
in). The host tests and the renderer build the same LVGL release from this folder, so a
machine without ESP-IDF (CI) can still run them. Does nothing when the folder already
holds this version.
"""
import io
import json
import pathlib
import re
import sys
import urllib.parse
import urllib.request
import zipfile

ROOT = pathlib.Path(__file__).resolve().parents[2]
DEST = ROOT / "build/lvgl"
REGISTRY = "https://components.espressif.com/api/components/lvgl/lvgl"
# The release the BOX-3 and Tab5 board packages resolve to (see a lab's dependencies.lock.*).
# Change it when a firmware lock moves, so host results match the boards.
VERSION = "9.6.0~1"


def installed_version() -> str:
    manifest = DEST / "idf_component.yml"
    if manifest.is_file():
        match = re.search(r"^version:\s*(\S+)", manifest.read_text(encoding="utf-8"), re.M)
        if match:
            return match.group(1).strip("'\"")
    return ""


def ensure() -> pathlib.Path:
    if installed_version() == VERSION:
        return DEST
    with urllib.request.urlopen(REGISTRY, timeout=60) as response:
        versions = json.load(response)["versions"]
    url = next(entry["url"] for entry in versions if entry["version"] == VERSION)
    print(f"downloading lvgl {VERSION}: {url}")
    with urllib.request.urlopen(urllib.parse.quote(url, safe=":/"), timeout=300) as response:
        archive = zipfile.ZipFile(io.BytesIO(response.read()))
    DEST.mkdir(parents=True, exist_ok=True)
    archive.extractall(DEST)
    if installed_version() != VERSION:
        sys.exit(f"downloaded lvgl does not report version {VERSION}")
    return DEST


def main() -> int:
    ensure()
    print(f"lvgl {VERSION} in {DEST.relative_to(ROOT)}")
    return 0
