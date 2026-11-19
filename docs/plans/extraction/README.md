# Extraction plan

Status: in progress (step 8). Written 2026-11-18 from family-link `67b3a9ba`.

The layout and make tasks below are as first extracted. Before the first commit they were reorganized: kits flattened to `kits/kit_*`, boards in `boards/<type>/`, one `kit` command; see [the restructure plan](../restructure/README.md).

## Why

Family Link (a private project for ESP32-S3-BOX-3 and M5Stack Tab5 kits) grew a set of parts that are not about Family Link at all: LVGL view controllers and widgets, tick-based value types, an HTTP client, a cue synthesizer, a board layer for two kits, on-device probes for screenshots, memory and frame timing, a lab framework for measured experiments, a PC renderer for screens, and many hard-won lessons about the hardware.

This repository takes those parts so the owner's next ESP32 projects start from them.

## Decisions (owner, 2026-11-18)

- **One-time copy.** Family-link keeps its own kits and is not changed. This repository starts from them and grows on its own. No cross-repo pull requests, no syncing in either direction.
- **Name and place:** `esp32-kit-framework`, a local git repository with no remote until the owner adds one.
- **Prefix `kit_`.** Components, headers and namespaces: `fl_ui_kit` becomes `kit_ui`, namespace `fl_ui` becomes `kit_ui`, and so on.

## Layout

```
kits/                      firmware components, one folder per major version
  core/v1/kit_core         Watched, Deadline, Backoff, Clock, filterQueue
  ui/v1/kit_ui             view controllers, transitions, layout, widgets, themed controls
  net/v1/kit_net           HTTP client, auth headers
  sound/v1/kit_sound       cue recipes and renderer
  board/v1/kit_board       BOX-3 and Tab5: display, touch, LVGL port, codecs, SD, IMU
  probe/v1/kit_probe       screenshots over serial, memory lines, frame timing
  lab/v1/kit_lab           lab entry points, audio helpers
  lab/v1/kit_lab_net       Wi-Fi join and HTTP to a lab server
labs/lab-00-starter        the starter every lab copies (with a sim/ folder)
templates/app              a new project's starting point (make project.new)
tools/                     host Python: boards and ports, ESP-IDF, lab runner, renderer, reports
config/                    boards.yaml (committed), local.yaml (per computer, ignored)
docs/                      hardware, lessons, standards, plans
tests/                     host tests for the tools and the kits
```

The board layer and the probes leave the lab kit and become their own kits, so an app can use the board and probes without the lab harness.

## Rules carried over

- **Kits include no project code** and nothing from other projects. Each kit's test fails on a forbidden include.
- **Version folders.** Each major version is its own folder; a caller pins one by path. Minor versions only add. Breaking changes go in `v2/`. The major number in `idf_component.yml` matches the folder.
- **Memory is part of the interface.** Each kit's `CHANGELOG.md` records what a change costs (LVGL objects, event callbacks, heap). No hidden per-widget event callbacks, no transform layers.
- **32-bit host tests**, because 64-bit hosts misreport LVGL pool headroom.
- **Probes are permanent, off by default** features, not throwaway logs.
- **Raw runs stay local** (`artifacts/`, ignored); only promoted summaries are committed.
- **Every make task has a line in `make help`** and a place in the docs.

All kits start at 1.0.0 here; each changelog notes the family-link version it came from.

## Serial markers

The probes speak line protocols the host tools read. They get the new prefix: `KIT_SHOT` (was `FLSHOT`), `KIT_MEM` (was `V2_MEM`), `KIT_FRAME` and `KIT_FRAME_SLOW` (were `V2_FRAME*`). Lab markers `LAB_DONE`, `LAB_METRIC`, `LAB_CHECKPOINT` stay as they are.

## Make tasks

| Task | What it does |
|---|---|
| `make help` | Every task |
| `make install` | Python venv and host packages; checks ESP-IDF |
| `make devices` | Connected boards, matched to `config/local.yaml` by USB serial |
| `make test` / `make test.<kit>` | Host tests: kits (32-bit) and tools |
| `make lab.list`, `lab.new NAME=` | List labs; copy the starter |
| `make lab.<name>` `KIT=` | Build, flash and run the scripted walk; save the run |
| `make lab.<name>.build` / `.flash` / `.shot` | Build only (`TARGET=` or `KIT=`); flash; save the screen now |
| `make lab.<name>.runs` / `.summary` / `.promote` / `.clean.runs` | Local runs and promoted summaries |
| `make lab.<name>.matrix` / `.matrix.table` | Run each variant, then one table |
| `make lab.<name>.server` | The lab's own server |
| `make lab.<name>.sim` | Draw the lab's screens on the PC, no board |
| `make report.mem LOG=` / `report.frames LOG=` | Memory and frame-timing reports from a serial log |
| `make project.new DEST=` | Start a new project from `templates/app` |

## Steps

| # | Step | State | Notes |
|---|---|---|---|
| 1 | Repository, layout, this plan | done | |
| 2 | Kits: core, ui, net, sound renamed to `kit_` | done | All at 1.0.0 |
| 3 | Board, probe and lab kits split out of the lab kit | done | Codec host test moved to the probe kit |
| 4 | Host tools: boards and ports, ESP-IDF environment, lab runner, renderer, reports | done | `config/local.yaml` replaces Family Link's deployment roster; `mem_report.py` rewritten generic (lowest-point leak rule kept); kit leases not taken |
| 5 | Starter lab with a `sim/` folder; app template and `make project.new` | done | LAB-24 (LVGL memory) came too, renumbered LAB-01 on 2026-11-19, as the memory-experiment example |
| 6 | Docs: hardware reference, lessons, kit standards | done | 14 lessons; kit rules in `kits/README.md` |
| 7 | Checks: host tests pass; labs and a new app build for esp32s3 and esp32p4; renderer draws the starter | done 2026-11-18 | 47 kit and tool tests, 18 lab tests; lab00 and a project.new app build for both chips, LAB-01 for esp32s3; renderer at 320x240 and 1280x720 |
| 8 | On a board: starter lab run on a BOX-3 and a Tab5 | not started | Needs a free board and `config/local.yaml`: `kit lab run lab00 --board <board>` |

## Open

- **Tab5 layout.** The 320 x 240 design grid scales by three to 960 x 720 on the Tab5's 1280 x 720 panel, leaving a 320 px strip at the right. Family Link's Tab5 landscape layout was still an outline; it needs a design here too.
- **Leases.** Family Link's `res.*` kit leases kept several agents off each other's boards. Bring a simple version back when more than one agent shares boards.
- **LVGL PSRAM allocator as a kit.** LAB-01's `pool-psram` allocator is the measured winner; it could become a `kit_lvgl_mem` component the template uses.

## Not taken

Product firmware, the server, trial servers, OTA and release tools, kit leases (`res.*`, tied to trial servers), soak runs, art and avatars, the web app, family-link's numbered labs (their evidence refers to the product), and family-link's git history.
