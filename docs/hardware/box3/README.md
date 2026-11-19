# ESP32-S3-BOX-3

The first board the kits supported. Folder id: **`box3`**.

Start here: [platform](platform.md). Vendor links, GitHub, BSP, schematics, and chip datasheets: [resources](resources.md). Cross-platform matrix: [comparison](../comparison.md).

Labels: **Specification** (vendor documents), **Observed** (seen on project hardware), **Inferred** (reasoned, not tested), **Measured** (a number from a run). BOX-3 values are as of October 2026 unless a row says otherwise.

| Doc | Covers |
|---|---|
| [platform.md](platform.md) | SoC, radio, display, mics, flash, pins to avoid, board limits |
| [operating.md](operating.md) | Flash, download mode, cables, BSP |
| [display.md](display.md) | 320 × 240 budget, tearing, touch controls |
| [audio.md](audio.md) | Codec path, mute latch, playback click, Pmod add-ons |
| [networking.md](networking.md) | 2.4 GHz, TLS and time, upload throughput |
| [storage.md](storage.md) | Flash/PSRAM pools, SENSOR microSD qualification |
| [camera.md](camera.md) | Dock USB-A UVC limits (not built) |
| [power.md](power.md) | USB-C 5 V, dock power |
| [expansion.md](expansion.md) | DOCK vs SENSOR, Pmod |
| [resources.md](resources.md) | Official docs, GitHub, BSP, schematics, datasheets |

This folder is only what the board can do; rules for apps are in `docs/lessons/`.
