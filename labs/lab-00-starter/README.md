# LAB-00 Lab starter

A lab for every board type in `boards/` (the BOX-3 and the Tab5), on the lab, probe, board and UI kits
(`kits/`, listed in `main/idf_component.yml`).

## Commands

| Command | What it does |
|---|---|
| `kit lab run lab00 --board <board>` | Build, flash, and run the scripted walk. The run lands in `artifacts/labs/lab00/` (not committed) |
| `kit lab build lab00` | Build for every board type in `lab.yaml` (`--board box3` for one) |
| `kit lab flash lab00 --board <board>` | Build and flash |
| `kit lab shot lab00 --board <board>` | Save the board's screen now |
| `kit lab sim lab00 [--board tab5]` | Draw the lab's screens on the PC at that board's display size |
| `kit lab sim lab00 --board box3 --check` | Fail if any scene draws differently from `sim/frames.box3.txt` (`--save` updates it) |
| `kit lab runs lab00` | List local runs |
| `kit lab summary lab00 [--run <id>]` | Print a run's summary: memory per checkpoint and screenshots |
| `kit lab promote lab00 [--run <id>] [--notes "..."]` | Save the summary under `docs/labs/evidence/` to commit |
| `kit lab clean-runs lab00` | Delete local runs |
| `kit lab test lab00` | Host tests for this lab |

`--board` takes a board named in `config/local.yaml` (found by its USB serial) or a board type, which
is enough to build and picks the only connected board of that type to flash. `make lab.lab00 BOARD=box-a`
and the other `make lab.lab00.*` names run the same commands.

## What a run records

The walk in `main/app_main.cpp` marks checkpoints with `kit_lab::checkpoint("<name>")`.
At each one the board logs memory (`KIT_MEM`) and sends a screenshot. The host saves:

- `serial.log`: everything the board printed
- `mem.csv`: one row per checkpoint
- `shots/<checkpoint>.png`
- `frames.json`, when the lab marks frame windows (`kit_frame`)
- `run.json`: board, board type, chip, commit, and what was found

## The PC renderer

`sim/` draws the same screen code on the PC: `sim.cmake` lists the sources, and `lab00_sim.cpp` stands in for the board and lab kits and lists the scenes. It shows layout and text, not the panel, touch feel, frame rate or the board's memory.

## Rules

- Use the kits for hardware, screenshots and memory; never copy kit code into the lab.
- Tappable objects are at least `kit_lab::min_touch()` on each side (44 px on the BOX-3, 132 px on the Tab5).
- Every string the lab shows lives in one copy header (`main/*_copy.hpp`). No contractions; failures start with "Unable".
- Waits show a spinner or an arc countdown, never dots.
- Hold `kit_lab::lock()` around every LVGL call made outside the LVGL task.
- Checkpoint names are unique within a walk; they become screenshot file names.
- Steps a person must do show on the screen ([why](../../docs/lessons/interactive-tests.md)).

<!-- starter-only -->

## Starting a new lab

```
kit new lab lab-02-scroll-speed --title "Scroll speed"
kit lab run lab02 --board box-a
```

`kit new lab` copies this folder, renames it, and registers it (the `lab.yaml` file is the registration).
Then replace `starter_screen.*`, `starter_copy.hpp`, the walk in `app_main.cpp` and the scenes in `sim/lab00_sim.cpp` with the lab's own.
