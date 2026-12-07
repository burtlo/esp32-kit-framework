# Family Link sync and demo primitives

Status: in progress on branch `family-link-sync`. Written 2026-12-06; steps 1 and 2 done and step 3 mostly done the same day (see Steps).

## Why

The kits in this repository were imported from Family Link `67b3a9ba` (2026-11-17; every kit `CHANGELOG.md` says so). Family Link kept running on the same boards and is now at `2cecffd6` (2026-12-05), about 417 commits later on the shared kit, lab, board and tooling paths. Several of those commits fix bugs this repository still has. Others are measured platform gains (memory, frame time, Wi-Fi) that any app on these boards wants.

The second reason is the work ahead: a set of small, public demo projects, each in its own GitHub repository, built from `kit new app`. They need primitives neither repository has yet (a networked app template, a WebSocket kit, status cards, a time scrubber, an image diff for the PC renderer).

## Rules

1. **The framework stays vanilla.** Only generic board, platform, UI, network and tooling code comes across. No product names, users, servers, avatars, inbox, sessions or release machinery. Product names left in today's kits are scrubbed in step 1.
2. **One-way port, no sync link.** Family Link keeps its own copies. Each port is rewritten to this repository's names (`kit_*`, `KIT_*` Kconfig) with its host test, a `CHANGELOG.md` line naming the Family Link commit it came from, and a lesson page when the change taught something.
3. **Every demo is its own repository.** A demo repo holds its firmware app (from `kit new app`), any relay or server, any browser page, its README and clip, and its own CI. It pins kits through `main/idf_component.yml` with `git:` and `version:` (restructure decision 3), which needs this repository on GitHub with tags. Demo-specific code never lands here; a piece moves into the framework only once a second demo needs it.
4. **Check on a board before calling a port done.** Screenshots and host tests miss panel glitches, Wi-Fi bring-up and audio pops.

## Evaluation

Classes: **G** port as is (generic), **S** port after stripping product parts, **P** product only, skip. Effort: S under 2 h, M 2–6 h, L over 6 h.

### Bugs this repository still has

| Item | Family Link source | Class | Effort |
|---|---|---|---|
| **Tab5 Wi-Fi: no `ESP_HOSTED_*` settings in `boards/tab5/sdkconfig.defaults`.** Without `ESP_HOSTED_SDIO_RESET_ACTIVE_HIGH=y` the C6 stays in reset and SDIO times out; the hosted CLI also eats serial commands. Checked 2026-12-06: no `HOSTED` line anywhere in `boards/` or `kits/kit_lab_net`. | `client/device/sdkconfig.defaults.esp32p4` lines 48–71 | G | S |
| Screenshot frames written with `fwrite(stdout)` drop bytes (10 of 147 tours damaged in Family Link). Use a blocking `usb_serial_jtag_write_bytes` and print `FAIL stalled` after 3 s. KF: `kits/kit_probe/src/kit_shot.cpp:77,176` | `06d6949f`, `4dc902a3`, `8fab22aa` | G | S |
| `kit lab build` resets `sdkconfig` only when the network overlay changes; a changed defaults file or `Kconfig.projbuild` leaves a stale config. Family Link keeps a `defaults.stamp` | `scripts/kit_lab.py` `_build_locked` | G | S |
| `backlight_on()` goes back to 100 % instead of the last `brightness_set()` value | `86c49e67` | G | S |
| Tab5 SD: a failed mount keeps the LDO channel, so a card inserted later never mounts | `193adf19` | G | S |
| Tab5 speaker pops and the right ear is silent; amp must stay off until the ES8388 is open, left DAC routed to both ears | `fcbff795`, `5a866092`, `851789df` | G | M |
| Product names left in kits: `kit_lab.hpp:26`, `kit_lab_audio.cpp:20`, `kit_net.hpp:28`, `kit_net.cpp:60` | — | — | S |

### Platform gains (measured in Family Link)

| Item | Source | Class | Effort |
|---|---|---|---|
| LVGL in a PSRAM TLSF pool: BOX-3 96 KB plus 32 KB instruction cache (frames about 40 % faster, slow frames down 71–82 %); Tab5 1 MB (internal RAM low point 15 to about 110 KB, screen changes 2.7 to 1.6 s) | `system/product_lvgl_pool.cpp`, LAB-24 | G | M |
| BOX-3 draw buffers 2×60 lines double-buffered (KF 1×40) | `client/device/sdkconfig.defaults` | G | S |
| BOX-3 defaults: 240 MHz, `-O2`, Wi-Fi and LWIP buffers in PSRAM, 64 KB internal reserve, TX buffers 8, TCP windows 23040, TLS certificate bundle, rollback enable | `sdkconfig.defaults`, `.esp32s3` | G | S |
| Task stacks in PSRAM for LVGL and touch (internal RAM low point 62.9 to 97.9 KB on box-a). Lesson: a task on a PSRAM stack never reads flash or NVS | `4a60b4f5`, `9deef9e5` | G | M |
| Tab5 draw buffers in PSRAM, as a Kconfig option (default off) | `d03b9435` | G | S |
| `-Os` for setup-only components (bt, protocomm, provisioning, nvs) in `kit_project_finish()` | `06c179cd` | G | S |
| `display_turn()`: Tab5 portrait and landscape with touch following | `44b40f44` | G | S |
| `headphones_in()` on Tab5, muting the amp | `5a866092` | G | S |
| Tab5 2× drawing: font steps, a 64 px Montserrat for P4 only, images pixel-doubled once into PSRAM (no transform layers), native 44/56 split | `32a17c7f`, `f98f639b`, `2998037f` | G | M |
| Mic: BOX-3 ES7210 reopens on unmute; boot retry kept in RTC memory; gain Kconfig | `fadbf2cf`, `184b7117` | S | M |
| `esp_lvgl_port` 2.9.0 to 2.9.2; `kit_lab_net` waits 60 s for Wi-Fi, not 30; `kit_net` open and peak connection counts | `12f19dcf`, `bf5d33a5` | G | S |
| `CONFIG_KIT_LAB_SILENT` (volume 0) for unattended runs | `76c7435e` | G | S |
| Heap-poison and task-memory sdkconfig fragments | `config/sdkconfig.*.fragment` | S | M |

### Network

| Item | Source | Class | Effort |
|---|---|---|---|
| **WebSocket kit** from `fl_lab_link`: `esp_websocket_client`, PSRAM queue delivered on the LVGL task, frame assembler, `json_field`, ping, an "alive" message and rejoin after a close, host-tested core | `client/shared/lab_kit/v1/fl_lab_link`, `480e779d`, `a674abc6`, `c084a77d` | G | M |
| `LinkRetry`: jittered doubling 2–60 s, a long wait with no route, reset after a steady link | `messages/product_live_call_model.hpp` | S | S |
| Request and response over the WebSocket (slots matched on `id`, HTTP fallback) | `messages/product_event_stream.cpp` | S | L |
| Wi-Fi settings written at flash time into NVS, tied to the image hash, with a host writer and a forget command (replaces build-time `KIT_LAB_WIFI_*` for apps) | `b4cee6e5`, `465b11ce`, `16640484`, `b09c44f6` | S | M |
| Wi-Fi recovery state machine: retry the radio, restart the driver, restart the board, give up | `product_net_recovery` | S | M |
| Lab server link rooms: one board and up to 8 pages per room, Bearer and page keys, relay, log. Needs the stdlib WebSocket code vendored from `scripts/server_live_call.py` | `server/labs/lab_server_kit/link.py`, `b179f6b2` | S | M |
| BLE Wi-Fi setup (NimBLE; Tab5 over Hosted HCI) | `net/product_wifi_setup.cpp` | S | L |
| OTA client with rollback (needs two OTA slots) | `product_ota_*` | S | L |

### UI

| Item | Source | Class | Effort |
|---|---|---|---|
| Layout forms (`form()`, `portrait()`, `reloadCurrent()`, layout change hooks), split-pane header API, transitions that follow each root's origin | `fl_ui_kit` 1.4.0, `44b40f44` | G | M |
| Raised-button bevel fix for non-BOX-3 forms | `fl_ui_depth.cpp` | G | S |
| Spinner spec, wait spinner, countdown arc, progress ring, `accentSoft` | `fl_ui_spinner.hpp`, `product_wait_indicator`, `product_round_progress` | S | M |
| Light and Dark theme presets with a switch helper | `ui/product_theme.hpp` | S | S |
| Wipe transition as a custom lv_obj class that invalidates only a strip | `product_scene_wipe.cpp` | S | M |
| Snap-to-card row motion; bounded RGB565 image cache in PSRAM | `product_carousel_motion`, `product_card_cache` | S | M |
| Round-screen view controllers, keys and rim | `fl_ui_round_*` | S | L |
| Face library (packed faces, redraw only what changed, `face_pack.py`) | `fl_face` 1.2.1 | S | M |

### Media and storage

| Item | Source | Class | Effort |
|---|---|---|---|
| Opus packet encoder and decoder (16 kHz, 20 ms CBR); no Ogg exists | `product_record_encoder`, `product_playback_decoder` | S | M |
| Voice level meter, input limiter, speaker pacing model | `product_voice_level`, `product_input_limiter`, `product_speaker_pace` | G | S |
| Checked SD file (`CardFile`) and storage health | `platform/storage` | S | S–M |
| Resumable chunked upload from SD | `fl_product_send` | S | L |
| Streamed JPEG to thumbnail; video player (LAB-27) | media, `lab-27` | S | M / L |

### Tooling

| Item | Source | Class | Effort |
|---|---|---|---|
| PC renderer: pixel hash and LVGL pool use per scene, `--save` / `--check` baselines (key them by board type) | `scripts/lab_sim.py`, `974d4d7a` | G | S |
| Build lock per build folder, ccache on by default, larger serial buffer for two boards | `build_lock.py`, `aba20725`, `c7b1012b` | G | S |
| Memory report: flag a 10 % move between runs; a short run is not judged | `d48cb03e`, `3c4836f3` | G | S |
| Leases, build queue, memory admission, desk page, desk MCP, desk jobs | `scripts/resources.py`, `tools/flcli` | P for now | L+ as a separate "bench" package |
| Product journeys, timing and memtest reports, release tooling | — | P | — |

### Where this repository is ahead (keep it)

`cmake/kit_project.cmake` and `board.yaml`, the esp_lcd `-O1` workaround (Family Link lacks it), `kit new app` and its template, the `kit` CLI, the renderer fetching pinned LVGL and taking the size from `board.yaml`, the kit layering test, 14 lesson pages, and names already clean of the product.

## Primitives neither repository has

The demos need these. Each is new work, built here only when it is generic.

| Primitive | Where | Demos that need it |
|---|---|---|
| Networked app template: `kit new app --net` with app-level Wi-Fi (not the lab server), the WebSocket kit, a status line and a reconnect policy | framework | Better Stack, PagerDuty, GitHub, Redpanda, Kong, OpenAI, Grafana |
| Reference relay: a small stdlib server with link rooms, a browser page and a fake board, copied into a demo by `kit new relay` | framework (`tools/relay_template`) | same as above |
| Status card widget: title, body, severity, age, one action | framework (`kit_ui`) | Better Stack, PagerDuty, GitHub, Rapid7 |
| Time scrubber: a drag bar over a time range with marks, LAB-21 style | framework (`kit_ui`) | Redpanda, CircleCI replay on the board |
| Renderer image diff, contact sheet of before and after, HTML report | framework (`tools/sim`) | Harness, CircleCI, Flox, Coder |
| Scripted input in the renderer (tap and drag sequences, a shot after each) | framework (`tools/sim`) | CircleCI, Harness coverage map |
| Label overflow check (a child's bounds past its parent's) | framework (`kit_probe` + sim) | Harness |
| Framework CI: host tests and renderer `--check` per board on ubuntu, contact sheets as artifacts, optional `idf.py build` in `espressif/idf:v5.4.2` | framework | all, and a pattern each demo repo copies |
| Trace export from the relay (OpenTelemetry spans), board timings forwarded through the relay | demo repo | Grafana |
| Replayable event log in the relay | demo repo (Redpanda supplies it) | Redpanda |
| Speech-to-text and model calls from the relay | demo repo | OpenAI |
| A lease service over HTTP | demo repo (adapted from Family Link's `resources.py`) | GitHub |

## Steps

| # | Step | Est. | Unblocks | State |
|---|---|---|---|---|
| 1 | Bug fixes: Tab5 hosted block (check Wi-Fi on a Tab5), screenshot write, defaults stamp, brightness, Tab5 SD, product names | 5–8 h | everything | Done, built for both boards. The hosted block lives in `boards/tab5/sdkconfig.network.defaults`, read only by projects that use the network, so other Tab5 builds get no unknown-setting warnings. Checked on boards 2026-12-06 with LAB-02: a Tab5 (tab-b) joined Wi-Fi first try, and `kit lab shot` saved screens from a BOX-3 and a Tab5 |
| 2 | Renderer baselines per board, image diff, HTML report; framework CI | 6–9 h | Harness, Flox, CircleCI, Coder | Done: frame hashes and pool use per scene, `sim/frames.<board>.txt` with `--save` / `--check`, `--compare` and `kit sim diff` (side by side plus `report.html`), `kit lab sim-check`, `kit sim` for apps, a `sim/` folder in the app template, `.github/workflows/checks.yml`. **Open:** the workflow has not run (no remote yet); whether Linux draws the same pixels as Windows is unchecked, and if not, baselines are saved again from the first CI run |
| 3 | Network: WebSocket kit, LinkRetry, `kit_net` counters, app Wi-Fi with flash-time settings, relay template, `kit new app --net` | 14–20 h | Better Stack, PagerDuty, GitHub, Redpanda | Part done. **Done:** `kit_link` 1.0.0 (WebSocket kit, host-tested core), `LinkRetry` in `kit_core` 1.1.0, the relay template (`templates/relay`, `kit new relay`, 12 tests with a fake board), LAB-02 board link (relay as its lab server, room and token filled at build time), built for both boards. **Waiting:** `kit_net` counters and one shared HTTP worker wait for Family Link #743 (in progress there), so the port takes its final shape; app Wi-Fi with flash-time settings and `kit new app --net` follow it. **Run on boards 2026-12-06** (`docs/labs/evidence/lab-02`): box-d and tab-b joined Wi-Fi and linked first try; a stand-in page got pong, hello, JSON echo and a binary ack from both, with nothing dropped. **Open:** the link task has about 1.7–2 KB of its 4 KB stack free right after linking; measure again after a long run of traffic before calling the default enough. The joining screen leaves a blank line where the room name goes |
| 4 | Platform: LVGL PSRAM pool, BOX-3 defaults and draw buffers, PSRAM stacks, `-Os`, Tab5 speaker and headphones, `display_turn`, 2× drawing | 12–18 h | smooth Tab5 screens in every demo | Waits for Family Link #775 (BOX-3 drawing on both cores) to merge, then ports its final version |
| 5 | UI: layout forms, wait spinner and countdown arc, themes, status card, time scrubber | 10–16 h | card and scrubber demos | |
| 6 | Publish: GitHub remote, first tag, kits pinned by `git:` in the template | 1–2 h | demo repos | |
| 7 | Media, only when a voice demo starts: Opus packet kit, level meter, limiter, mic fixes, checked SD file | 8–12 h | OpenAI, Grafana | |
| Later | Scripted input in the renderer, request and response over the WebSocket, BLE setup, OTA, VO-CAT board, face library, battery, power management, bench package | — | — | |

Known gap found in step 2: on the Tab5 the UI kit draws the 320 x 240 grid at three times, so screens fill 960 of the 1280 pixels and the rest stays blank (the starter lab and a new app both show it). Family Link fixed this with layout forms and the native 44/56 split; that port is in step 5 (layout forms) and step 4 (Tab5 2x drawing).

Steps 1, 2 and 6 together (about 12–19 h) are enough for the first renderer-only demo. Steps 1, 3 and 6 (about 20–30 h) are enough for the first board-and-relay demo. Step 4 can run beside step 3; step 5 waits for the first card or scrubber demo.
