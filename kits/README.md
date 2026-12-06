# Kits

ESP-IDF components for apps and labs. Each kit is one component in `kits/kit_<name>/`, with its own
version and `CHANGELOG.md`.

## Layers

Each kit requires only kits below it. `make test.kits` (`kit test kits`) fails on a requirement that
points up or sideways, and on a header included from a kit that is not required.

```
kit_lab_net   Wi-Fi and HTTP to a lab server
kit_lab       lab entry points, checkpoints, audio helpers
kit_probe     screenshots, memory lines, frame timing
kit_board     the hardware interface  <->  boards/<type>/kit_board_<type> (the chosen board)
kit_link      WebSocket to a relay room, messages on the LVGL task (templates/relay)
kit_ui        LVGL view controllers, layout, widgets
kit_net       HTTP client
kit_sound     cue synthesizer (plain C++)
kit_core      watched values, deadlines, backoff, link retry (plain C++)
```

`kit_board` holds only `kit_board.hpp` and touch strokes. The board itself is a component in
`boards/<type>/`; `cmake/kit_project.cmake` puts the chosen board on the component path, and
`kit_board` requires it. Adding a board means adding a folder there (see `boards/box3`).

## Using a kit

A project lists the kits it uses in `main/idf_component.yml`. Inside this repository they are path
dependencies; a kit's own manifest brings the kits it needs:

```yaml
dependencies:
  kit_board:
    path: "../../../kits/kit_board"
  kit_ui:
    path: "../../../kits/kit_ui"
```

A project elsewhere points at this repository by path (`kit new app` writes it), or, once the framework
has a remote, by git with a version tag:

```yaml
  kit_ui:
    git: "<framework repository URL>"
    path: "kits/kit_ui"
    version: "v1.0.0"
```

The project's `CMakeLists.txt` includes `cmake/kit_project.cmake` (which picks the board) and names
the components it calls in `REQUIRES`.

## Rules

- **Versions.** Each kit's `idf_component.yml` has a semantic version. Minor versions only add; a change
  that breaks a caller bumps the major version. Framework releases are git tags.
- **Changelog.** Every version has a `## <version>` entry in its `CHANGELOG.md`, and the entry records what the change costs: LVGL objects, event callbacks, heap, flash.
- **Dependencies point down.** See Layers. Kits never include lab or app code. App things (colours, fonts, text, probes) come in as arguments or through `configure()`.
- **Memory is part of the interface.** No hidden per-widget event callbacks, no transform layers ([why](../docs/lessons/no-transform-layers.md)).
- **Null-safe UI helpers.** Every `kit_ui` helper ignores a nullptr widget.
- **Host-testable.** Pure logic lives where a 32-bit host test can reach it (`kits/kit_<name>/test_host/`).

`kit test kits` checks all of these, and runs each kit's host test.

## Contents

| Kit | Component | What it gives |
|---|---|---|
| core | `kit_core` | `kit_core.hpp` (plain C++): `Watched<T>` (last value, and whether this tick's is new; a first look only records), `Deadline`, `Backoff`, `Clock`. `kit_core_queue.hpp`: `filterQueue<Job, Depth>` drops queued FreeRTOS jobs that no longer apply |
| ui | `kit_ui` | LVGL 9 helpers and the screen framework. `kit_ui_widgets.hpp`: setters that skip unchanged values, `makePlain`, `makeLabel`, `animOpa`. `kit_ui_theme.hpp`: `Theme` colour tokens. `kit_ui_controls.hpp`: themed label, slider, switch, arc. `kit_ui_anim.hpp`: `pulseOpa`, `stopPulse`. `kit_ui_view_controller.hpp`: `ViewController` (load, appear, disappear, unload), `RootViewController` (one screen at a time, snapshot transitions), `NoDestinationViewController`. `kit_ui_split_pane.hpp`: header and body slots, on-screen keys on boards without buttons. `kit_ui_layout.hpp`: the 320 x 240 design grid, `px()`, display profile. `kit_ui_screen_keys.hpp`, `kit_ui_depth.hpp`, `kit_ui_transition_coordinator.hpp`: on-screen keys, raised buttons, cover and ring transitions. `kit_ui_view_kit.hpp`: `configure(ViewKit)` for the app's theme, probe, fonts and words |
| net | `kit_net` | `Client`, `Request`, `setAuth`, `formatAuthHeaders` (WebSocket), `configure()` for a label header: HTTP with a Bearer credential, TLS through the certificate bundle, and connections a worker keeps between requests. Response bodies belong to the caller; credentials never outlive a request |
| sound | `kit_sound` | `Cue` and `CueStep` recipes (MIDI notes or rests, wave, ring, gap), `CueRenderer` (16 kHz mono 16-bit, a frame at a time), `cueMs`. Plain C++: the caller owns the speaker |
| board | `kit_board` | `kit_board.hpp`: display, touch, LVGL port, audio codecs, SD card and accelerometer, implemented by each board in `boards/` (BOX-3, Tab5) and picked with `-DKIT_BOARD=`. `caps()` says what a board has. `kit_touch_stroke.hpp`: raw touch strokes for drawing |
| probe | `kit_probe` | `kit_shot.hpp`: screenshots over USB serial (`KIT_SHOT` lines; needs `LV_USE_SNAPSHOT`). `kit_shot_codec.hpp`: the wire encoding, host-testable. `kit_mem.hpp`: one `KIT_MEM` line (internal, DMA, PSRAM, LVGL pool, stack). `kit_frame.hpp`: frame timing between marks (`KIT_FRAME`, `KIT_FRAME_SLOW`) |
| lab | `kit_lab` | `kit_lab.hpp`: lab entry points, `start()`, `checkpoint(name)` (memory and a screenshot), `wait_for_walk()`, `done()`, `min_touch()`. `kit_lab_audio.hpp`: record and play 16 kHz mono audio |
| lab | `kit_lab_net` | Wi-Fi join and HTTP to a lab server. Separate so labs without a server do not link the radio stack (on the Tab5, linking it starts the C6 Wi-Fi link at boot) |

## Serial lines the host reads

| Line | From | Read by |
|---|---|---|
| `KIT_SHOT INFO/BEGIN/<n>/END/FAIL` | `kit_shot` | `kitfw/shot.py`, `kitfw/lab.py` |
| `KIT_MEM phase=... detail=... t=...` | `kit_mem` | `kitfw/mem_report.py`, `kitfw/lab.py` |
| `KIT_FRAME`, `KIT_FRAME_SLOW` | `kit_frame` | `kitfw/frame_report.py` |
| `LAB_READY`, `LAB_CHECKPOINT`, `LAB_DONE`, `LAB_FAILED`, `LAB_METRIC` | `kit_lab` and labs | `kitfw/lab.py` |
| `KIT_POWER step=...` | labs that measure power | `kitfw/lab.py` |
