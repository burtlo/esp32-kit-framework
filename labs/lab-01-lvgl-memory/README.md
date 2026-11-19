# LAB-01 LVGL memory placement

Where LVGL's memory should live on the BOX-3, measured: frame time against internal RAM.
Lesson: [`docs/lessons/lvgl-memory-placement.md`](../../docs/lessons/lvgl-memory-placement.md).
A lab on the lab, probe, board and UI kits (listed in `main/idf_component.yml`). First written for Family Link as LAB-24, where
"the app" below means that project's firmware.
BOX-3 only.

## Variants

| Variant | LVGL allocator |
|---|---|
| `builtin-int` | LVGL's built-in pool, 32 KB static array in internal RAM. The app today, and the plain build |
| `pool-psram` | A bounded 256 KB pool in PSRAM (IDF `multi_heap`); 96 KB in the first run, raised for the card zoom's layer |
| `psram-first` | PSRAM first, internal RAM if PSRAM is full; no limit (ClawPal's approach) |
| `clib` | C library `malloc`, as on the Tab5; small blocks land in internal RAM |

`variants/<name>.defaults` sets each; `main/lab01_alloc.cpp` holds the two custom ones (LVGL 9 `LV_STDLIB_CUSTOM` hooks)
and counts their bytes, so `KIT_MEM` reports LVGL use for them as it does for the built-in pool.
Everything else is the app's: two 40-line draw buffers, 40 MHz SPI, 240 MHz, the UI kit's transitions.

## The walk

Before the screens: `alloc_bench` (20,000 mixed small `lv_malloc`/`lv_free`) and `churn` (build and delete a
24-row list screen ten times, without drawing). Then three rounds of:

| Step | What it draws | Like the app's |
|---|---|---|
| `carousel-swipe` | Eight rounded cards with a scaled portrait, a name and a band, snapped sideways | Roster and recipient carousels |
| `cover-to-list` | Cover transition | Any forward move |
| `list-scroll` | A 24-row list scrolled down and back | Notices, settings |
| `cover-back-to-motion` | Reverse cover | Back |
| `translate-motion` | Six cards moved with `translate_x`/`translate_y` and faded | Card and header motion |
| `cover-to-layer`, `layer-motion` | One faded card (an opacity layer) slid across. Not in `builtin-int`: the 32 KB pool cannot hold it | What a larger pool would allow |
| `ring-to-carousel` | Ring wipe | Record and send |
| `zoom-card-to-list` | The centred card grows to 2x and fades as one group (a transform layer), then the list. Not in `builtin-int` | Candidate: open a person |
| `crossfade-to-carousel` | The old screen's snapshot fades out over the new one, full screen | Candidate: calm screen change |
| `fly-card-to-list` | The card's snapshot flies and shrinks to the list's corner (a shared element) | Candidate: pick a person |
| `crossfade-back-to-carousel` | Cross-fade again, so every round starts on the carousel | |

Each step ends with a `KIT_FRAME` line (lab kit `kit_frame`, the app's own frame probe) and a memory sample.
The first round also takes a screenshot per step.

## Commands

| Command | What it does |
|---|---|
| `kit lab matrix lab01 --board <board>` | Build, flash and run every variant, then print one table (about 4 minutes a variant) |
| `kit lab matrix-table lab01` | The table again, from the latest run of each variant |
| `kit lab run lab01 --board <board> --variant <name>` | One variant. Without `--variant` it builds the app's allocator |
| `kit lab build lab01 --variant <name>` | Build only |
| `kit lab summary lab01 [--run <id>]` | One run: frames per step, metrics, memory, screenshots |
| `kit lab promote lab01 [--run <id>] [--notes "..."]` | Save a run's summary under `docs/labs/evidence/` to commit |
| `kit lab runs lab01`, `kit lab clean-runs lab01` | List or delete local runs (`artifacts/labs/lab01/`, not committed) |
| `kit lab test lab01` | Host tests |


## Reading the table

- **Frame ms per step**: compare columns. A PSRAM allocator would show here if LVGL's object reads cost drawing time.
- **alloc_ns_per_op, churn_build_us**: allocation speed alone.
- **Internal free, lowest**: what moving LVGL gives back. The lab has no Wi-Fi, so the number is higher than the app's; the difference between columns is what carries over.
- **lvgl_internal_fallback_end** (`psram-first`): blocks that still landed in internal RAM. Should be 0.

Runs compare only on the same commit and kit; the table says when they do not.

## Rules

- Use the kits for hardware, screenshots, memory and frames; never copy kit code into the lab.
- Every string the lab shows lives in `main/lab01_copy.hpp`. No contractions; failures start with "Unable".
- Hold `kit_lab::lock()` around every LVGL call made outside the LVGL task.
- No transform layers (`transform_scale`, `transform_rotation`), except the card zoom in `lab01_transitions.cpp`, which measures one on purpose. Image scaling on `lv_image` is allowed.

## Results (Family Link, BOX-3, 2026-11-16)

One BOX-3, the same commit for every variant, runs `20261116-032411` (pool-psram), `-032512` (psram-first),
`-032614` (clib); `builtin-int` crashed in `-032002` and again on a rerun. The pool-psram run used the first 96 KB pool.

| | builtin-int | pool-psram | psram-first | clib |
|---|---|---|---|---|
| Average frame, whole walk | crashed | 42.3 ms | 42.3 ms | 42.0 ms |
| Carousel swipe | | 67.7 ms | 68.0 ms | 67.1 ms |
| Ring wipe | | 57.2 ms | 56.2 ms | 55.8 ms |
| `lv_malloc` + `lv_free`, per operation | | 5.1 us | 10.8 us | 9.1 us |
| Build a 24-row list screen | | 122 ms | 131 ms | 120 ms |
| Internal free, lowest | 221.9 KB (before the crash) | 253.8 KB | 253.8 KB | 224.2 KB |
| Internal largest block, lowest | 98.0 KB | 128.0 KB | 128.0 KB | 94.0 KB |
| LVGL most used | 21.6 KB at the crash | 38.6 KB | 34.3 KB | not measurable |
| Blocks that fell back to internal RAM | | | 0 | |

- **Frame time does not depend on where LVGL's memory lives.** The three variants that ran are within 1% on every
  step. Drawing reads pixels and draw buffers, not LVGL's object memory, so PSRAM costs nothing visible.
- **Moving LVGL to PSRAM gives back 32 KB of internal RAM**, and the largest internal block grows by 30 KB. `clib`
  gives back almost nothing (+2.3 KB): small blocks still go internal on the ESP32-S3.
- **The 32 KB internal pool crashes on this walk**, on the first screenshot of the carousel, with 17.7 KB free in one
  block: `StoreProhibited` in `lv_draw_sw_transform`. Scaling an image needs scratch memory from the pool; when that
  allocation fails, LVGL writes through it anyway. The walk peaks at 34 to 39 KB.
- `pool-psram` allocates fastest (one TLSF heap, no capability lookup). `psram-first` is about twice as slow per call,
  but screen build times barely differ.
- The carousel here (68 ms) is slower than a real app's (35 ms): every card scales its portrait each frame. Compare
  between columns, not with an app.

What Family Link did with the freed RAM is in [`docs/lessons/lvgl-memory-placement.md`](../../docs/lessons/lvgl-memory-placement.md).
