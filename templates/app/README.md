# APP_TITLE

An ESP32 app for the boards in [esp32-kit-framework](KIT_FRAMEWORK_PATH) (`boards/`: the ESP32-S3-BOX-3
and the M5Stack Tab5), started with `kit new app`.

## Commands

`kit.cmd` (Windows) and `./kit.sh` run the framework's `kit` tool on this app. `--board` takes a board
type (`box3`, `tab5`) or a board named in `config/local.yaml`.

| Command | What it does |
|---|---|
| `kit.cmd build` | Build for every board type (`--board tab5` for one) |
| `kit.cmd flash --board <board>` | Build for that board's type and flash it |
| `kit.cmd monitor --board <board>` | Serial monitor |
| `kit.cmd run --board <board>` | Flash, then monitor |
| `kit.cmd shot --board <board>` | Save the screen as a PNG (turn on App > Diagnostics > Screenshots first) |
| `kit.cmd devices` | Boards from `config/local.yaml` and the connected ports |

Plain ESP-IDF works too: `idf.py -B build/tab5 -DKIT_BOARD=tab5 build`.

Boards are named in `config/local.yaml` (copy the framework's `config/local.example.yaml`).
A board is found by its USB serial, so the right board is flashed whichever port it is on.

## How it is put together

- `CMakeLists.txt` includes the framework's `cmake/kit_project.cmake`, which picks the board
  (`-DKIT_BOARD=`), its chip and its `sdkconfig.defaults`, then reads this app's `sdkconfig.defaults`
  (and `sdkconfig.defaults.<type>` for one board).
- `main/idf_component.yml` lists the kits by path. When the framework has a remote, switch each to
  `git:` with `path: kits/<kit>` and a `version:` tag to pin it.

## Layout

- `main/app_main.cpp`: starts the board, the root view controller and the probes.
- `main/home_screen.*`: the first screen. Each screen is a `kit_ui::ViewController`.
- `main/app_copy.hpp`: every string the app shows.
- `main/Kconfig.projbuild`: the app's settings, including diagnostics that are off by default.

## Rules worth keeping

Read the framework's `docs/lessons/` before tuning memory or the display. In short:

- No LVGL transform layers on the BOX-3; move things with translate and opacity.
- Every widget callback costs LVGL heap; use one handler on a parent, or a derived class for custom drawing.
- Diagnostics are permanent features behind a setting, off by default, not throwaway logs.
- Check display changes on the glass, not only in screenshots.
