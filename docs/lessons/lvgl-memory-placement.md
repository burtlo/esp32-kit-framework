# LVGL memory placement

**Rule:** on the BOX-3, put LVGL's object memory in a bounded PSRAM pool. Frames cost the same, and about 32 KB of internal RAM comes back.

## What happened

LVGL's default on the ESP32-S3 is a 32 KB pool in internal RAM. Family Link's screens kept pushing it (one screen peaked at 26.2 KB of about 30.8 KB usable), and two crashes came from allocations that did not fit. Another ESP32-S3 project had moved all of LVGL to PSRAM and reported no visible cost.

[LAB-01](../../labs/lab-01-lvgl-memory/README.md) measured four places for LVGL's memory on one BOX-3, same commit, same walk (carousel, transitions, list scrolling, widget churn):

- **Frame time did not change**: within 1% across PSRAM pool, PSRAM-first and the C library. Drawing reads pixels and draw buffers, not LVGL's object memory.
- **PSRAM gave back 32 KB of internal RAM**, and the largest internal block grew 30 KB.
- **The C library allocator gave back almost nothing** (2.3 KB): on the S3, small blocks still go to internal RAM.
- **The 32 KB internal pool crashed** on the walk's image scaling, as the app had.
- A bounded PSRAM pool (IDF `multi_heap`) allocated fastest: 5.1 us per malloc and free, against 10.8 us for PSRAM-first.

## Spending the freed RAM

Family Link then tried ways to spend the RAM, each against the PSRAM pool on the full app journey:

| Change | Result |
|---|---|
| Two 60-line draw buffers instead of 40 (+25.6 KB internal DMA) | **Kept.** Carousels 36 to 28 ms with no slow frames |
| 32 KB instruction cache instead of 16 KB (+16 KB internal) | **Kept.** All frames 14.0 to 9.2 ms. The drawing code does not fit a 16 KB cache and keeps refetching from flash |
| 64 KB data cache, 64-byte lines (+32 KB) | No effect: the gain from bigger caches was all instruction cache |
| LVGL code in IRAM (about 110 KB internal) | Rejected: internal free fell to 21 KB and TLS could not allocate its AES buffers |
| 1 ms FreeRTOS tick | Rejected: every screen slower (17.2 ms against 14.0) |
| LVGL circle and shadow caches | No effect |
| TLS buffers in internal RAM | Rejected, unsafe: internal free fell to 7.3 KB with several connections open |
| Larger Wi-Fi send buffers (+26 KB) | Rejected: uploads did not get faster; time went to TLS connection setup |

Combined (PSRAM pool, 60-line buffers, 32 KB instruction cache): **frames 38% faster on average, slow frames down 83%**, for 10 KB of internal RAM at the lowest point.

## How to apply

- Start from LAB-01's `pool-psram` allocator (`labs/lab-01-lvgl-memory/main/lab01_alloc.cpp`, LVGL 9 `LV_STDLIB_CUSTOM` hooks) and size the pool from your own peak, with room to spare. Keep it bounded so leaks still show.
- The Tab5 (ESP32-P4) already uses the C library with PSRAM; its limit is internal RAM, not the pool.
- Then measure the cache and draw buffer changes on your own screens. The numbers above are Family Link's.
