# esp32-kit-framework

A starting point for ESP32 projects on the **ESP32-S3-BOX-3** and the **M5Stack Tab5**: LVGL and device kits, a folder per board, on-device probes for screenshots, memory and frame timing, a lab framework for measured experiments, a PC renderer for screens, one `kit` command for all of it, and the lessons behind them.

It began as a one-time copy of the reusable parts of Family Link, a private project that ran on both boards. Family Link keeps its own copies; this repository grows on its own. See [the extraction plan](docs/plans/extraction/README.md) and [the restructure plan](docs/plans/restructure/README.md).

## Start

1. Install [ESP-IDF v5.4.2](https://docs.espressif.com/projects/esp-idf/en/v5.4.2/) with its component manager at 2.5.2 or later (`python -m pip install -U "idf-component-manager>=2.5.2,<3"` in ESP-IDF's Python; older ones stop on the board kits' paths) and, for 32-bit host tests on Windows, MSYS2's mingw32 compiler (`pacman -S mingw-w64-i686-gcc mingw-w64-i686-cmake mingw-w64-i686-ninja`).
2. `kit.cmd install` (Windows) or `./kit.sh install`: the host Python environment in `.venv` and the pinned LVGL release. Below, `kit` means either launcher; `pip install -e .` puts a real `kit` on PATH.
3. Copy `config/local.example.yaml` to `config/local.yaml`; add your boards by USB serial (`kit devices` lists them).
4. `kit test`: the kits on real LVGL, the tools and the labs, all on the PC.
5. `kit lab sim lab00 --board tab5`: the starter lab drawn on the PC. `kit lab run lab00 --board <board>`: built, flashed and run on a board.
6. `kit new app ../my-app`: a new app, with its own `kit.cmd` / `kit.sh`.

`kit help` lists every command. `make` still works as a thin wrapper (`make help`).

## Two words

- A **board** is hardware. A board *type* is a folder under [`boards/`](boards/) (`box3`, `tab5`); a named board (`box-a`) is one unit in `config/local.yaml`. `--board` (`BOARD=` in make) takes either.
- A **kit** is a firmware component under [`kits/`](kits/README.md).

## Layers

```
app or lab (main/)      uses any kit below
kit_lab_net             Wi-Fi and HTTP to a lab server
kit_lab                 lab entry points, checkpoints, audio helpers
kit_probe               screenshots, memory lines, frame timing
kit_board               the hardware interface  <->  boards/<type>/kit_board_<type>
kit_ui                  LVGL view controllers, layout, widgets
kit_net                 HTTP client
kit_sound               cue synthesizer (plain C++)
kit_core                watched values, deadlines, backoff (plain C++)
```

Each kit may require only kits below it in this list (most require fewer); `kit test kits` enforces it. A project picks its board at configure time (`-DKIT_BOARD=tab5`), through [`cmake/kit_project.cmake`](cmake/kit_project.cmake): the board's chip, its `sdkconfig.defaults` and its `kit_board` component. Kits come in through each project's `main/idf_component.yml`, so a project builds only the kits it lists.

## What is here

| Folder | What it holds |
|---|---|
| [`kits/`](kits/README.md) | ESP-IDF components: `kit_core`, `kit_sound`, `kit_net`, `kit_ui`, `kit_board`, `kit_probe`, `kit_lab`, `kit_lab_net` |
| [`boards/`](boards/) | One folder per board type: `board.yaml` (chip, display, title), `sdkconfig.defaults` (settings every project on it needs), `kit_board_<type>` |
| [`cmake/`](cmake/) | `kit_project.cmake`, included by every project in place of ESP-IDF's `project.cmake` |
| [`labs/`](labs/) | Experiments as small firmware projects with a scripted walk: `lab-00-starter` (copied by `kit new lab`), `lab-01-lvgl-memory` (where LVGL's memory should live, measured) and `lab-02-link` (a board in a relay room, talking to browser pages) |
| [`templates/app/`](templates/app/README.md) | The app `kit new app` copies: board, root view controller, one screen, diagnostics off by default |
| [`templates/relay/`](templates/relay/README.md) | The relay `kit new relay` copies: link rooms where a board (`kit_link`) and browser pages talk, a test page and a fake board; Python standard library only |
| [`tools/kitfw/`](tools/kitfw/) | The `kit` command: boards and ESP-IDF (`host.py`), lab runner (`lab.py`), app builds (`app.py`), PC renderer (`sim.py`, with `tools/sim/`), screenshot decoder, memory and frame reports |
| [`components/`](components/) | `idf_usb54`, the USB host shim Tab5 builds need on IDF 5.4.2 |
| [`docs/lessons/`](docs/lessons/README.md) | What the boards, LVGL and ESP-IDF taught, one page per lesson |
| [`docs/hardware/`](docs/hardware/README.md) | BOX-3 and Tab5 reference: display, audio, storage, networking, power |
| [`tests/`](tests/) | Host tests for the kits (32-bit, real LVGL), the board folders and the tools |

## A lab, end to end

```
kit new lab lab-03-scroll-speed --title "Scroll speed"
kit lab sim lab03                       # screens on the PC
kit lab sim lab03 --board box3 --save   # keep the frame hashes (sim/frames.box3.txt); --check compares
kit lab run lab03 --board box-a         # build, flash, walk; serial log, memory CSV, screenshots, frames
kit lab summary lab03                   # the run as Markdown
kit lab promote lab03 --notes "..."     # keep the summary in docs/labs/evidence/ (raw runs stay local)
```

## Screens on the PC, checked on every change

`kit lab sim <lab>` (or `kit sim` in an app) draws a project's real screen code on the PC at a board's display size. Time is simulated, so the same code draws the same pixels on every run: `frames.txt` records a hash of each scene. `--save` keeps them as `sim/frames.<board>.txt`, and `--check` fails when any scene draws differently. `--compare <earlier render>` and `kit sim diff <before> <after>` write the changed scenes side by side (before, after, and the changed pixels in magenta) with a `report.html`. `kit lab sim-check` checks every lab on every board, and CI runs it (`.github/workflows/checks.yml`). Every render also fails when a label does not fit inside its parent or the screen (text running off a button or a panel); the offending labels are listed and kept in `overflow.txt` beside the pictures.

A lab with `variants:` in `lab.yaml` runs each with `kit lab matrix <lab> --board <board>` and prints one comparison table; LAB-01 is the example.

## Adding a board

Copy `boards/box3` to `boards/<type>`, then change `board.yaml` (type, chip, display), `sdkconfig.defaults`, and the board file in `kit_board_<type>/src` that implements `kit_board.hpp` with the board's own package. Add the type to a lab's `boards:` list to build it there. Nothing outside the new folder changes.

## How this was made

The architecture, the measurements and the decisions were directed by the owner; much of the code was written with Claude (Anthropic's AI model) in Claude Code. The plans, lessons and lab results record that direction.
