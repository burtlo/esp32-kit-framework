# Restructure plan

Status: in progress. Written 2026-11-19, before the first commit, so history starts from this layout.

## Why

The extraction kept Family Link's shape: kits pinned by `v1/` folders, the board picked by chip inside one component, a dozen scripts reached through make, and "kit" meaning both a board and a component. None of that is needed in a repository that owns its kits outright.

## Decisions (owner agreed 2026-11-19)

1. **"Board" is hardware, "kit" is a component.** `BOARD=` / `--board` everywhere; `KIT=` goes away. A board *type* (`box3`, `tab5`) is a folder under `boards/`; a named board (`box-a`) is one physical unit in `config/local.yaml`, with `type: box3`. `--board` takes either: a type builds for that board, a name (or the only connected board of a type) flashes it.
2. **One folder per board.** `boards/<type>/` holds `board.yaml` (target, display size, title), `sdkconfig.defaults` (the chip and board settings every app needs) and the `kit_board_<type>` component. `kit_board` keeps only the shared header and touch code and pulls in the chosen board's component. Adding a board adds a folder; no existing file changes.
3. **ESP-IDF's component manager pins kits.** Kits move to `kits/kit_<name>/` (no `v1/`). Apps and labs list them in `main/idf_component.yml` with `path:` now and `git:` + `version:` once there is a remote. Each kit keeps its own version and changelog; framework releases are git tags.
4. **One command-line tool.** `tools/kitfw/` is a Python package with one entry point, `kit` (`kit.cmd` on Windows, `kit.sh` elsewhere, or `kit` on PATH after `pip install -e .`). The Makefile stays as a thin wrapper with the same task names. Apps made from the template get a `kit.cmd` / `kit.sh` that forward to the framework.
5. **The layering is written down and tested.** core → sound → net → ui → board → probe → lab → lab_net; a kit requires only kits below it.

Later, not in this change: an `examples/` folder per kit (6) and docs split into getting started, how-to, reference and lessons (7).

## How a project picks its board

A project's `CMakeLists.txt` sets `KIT_FRAMEWORK` and includes `cmake/kit_project.cmake` in place of ESP-IDF's `project.cmake`. With `-DKIT_BOARD=<type>` (default `box3`) that file:

- reads `boards/<type>/board.yaml` for the chip and sets `IDF_TARGET`;
- puts the board's `sdkconfig.defaults` before the project's own (`SDKCONFIG_DEFAULTS`);
- adds `boards/<type>` to `EXTRA_COMPONENT_DIRS` and records the board as a build property, so `kit_board` requires `kit_board_<type>` (a two-way requirement, which ESP-IDF supports);
- keeps one dependency lock per board (`dependencies.lock.<type>`);
- defines `kit_project_finish()`, which the project calls right after its literal `project()` line (CMake needs that line in the top file) to apply the esp_lcd `-O1` workaround.

Plain `idf.py -DKIT_BOARD=tab5 build` works without the `kit` tool.

## Steps

| # | Step | State | Notes |
|---|---|---|---|
| 1 | This plan | done | |
| 2 | Kits to `kits/kit_*`, version folders dropped, kits listed in each `main/idf_component.yml` | done | Kits that require kits list them as path dependencies too. The Tab5 USB override moved into `kit_board_tab5`'s manifest |
| 3 | `boards/box3`, `boards/tab5`; `cmake/kit_project.cmake`; per-board sdkconfig and locks | done | Board settings left the labs and template. Side effect: Tab5 builds no longer link ESP-Hosted Wi-Fi unless the project lists `kit_lab_net` (before, its folder on the component path pulled it in); lab00's Tab5 image went from 0x13dc40 to 0xe79d0 bytes. BOX-3 sdkconfig and image size unchanged |
| 4 | `tools/kitfw` package and `kit` CLI; Makefile wrapper; app launchers | done | `kit.cmd` / `kit.sh` set up `.venv` on first use; `pyproject.toml` for `pip install -e .`; apps get their own launchers |
| 5 | `BOARD=` everywhere; `config/local.yaml` boards get `type:`; labs list `boards:` | done | A board may not be named like a type |
| 6 | Layering in the README and a test | done | `tests/test_kits.py` LAYERS |
| 7 | Docs swept for old paths and task names | done | "kit" for hardware became "board" in prose; the vendors' own "kit" (full kit, battery kit) stays |
| 8 | Checks: `kit test`; lab00 and a new app build for box3 and tab5, LAB-01 for box3; the renderer draws lab00 for both boards | done 2026-11-19 | 58 kit and tool tests (clean 32-bit host build), 18 lab tests. Images: lab00 box3 0xadfe0 (unchanged), tab5 0xe79d0; LAB-01 0xaf790 (unchanged), pool-psram variant 0xaf7c0; a `kit new app` app built through its own `kit.cmd`, box3 0xa9df0, tab5 0xe2f80. Renderer at 320x240 and 1280x720. Nothing run on a board yet |
| 9 | LAB-24 renumbered LAB-01 (owner, 2026-11-19): folder, `lab01_*` files, `CONFIG_LAB01_*`, the `lab01` name; new-lab examples use `lab-02` | done | Its README and the extraction plan keep the Family Link number as history |
