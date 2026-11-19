# M5Stack Tab5

Second desk platform under evaluation. Folder id: **`tab5`**. Product firmware still targets [BOX-3](../box3/README.md); every Tab5 row needs a desk re-check before it is treated as Observed.

Start here: [platform](platform.md). Vendor links, GitHub, BSP, schematics, and chip datasheets: [resources](resources.md). Cross-platform matrix: [comparison](../comparison.md).

Labels: **Specification** (vendor documents), **Observed** (seen on project hardware), **Inferred** (reasoned, not tested), **Measured** (a number from a run). Tab5 tables are Specification unless a row says otherwise. Rows marked Observed or Measured come from Family Link's Tab5 units.

| Doc | Covers |
|---|---|
| [platform.md](platform.md) | P4 + C6 split, memory, display, camera, audio, SKUs |
| [operating.md](operating.md) | Power button, download mode, BSP, screen-reset rule |
| [display.md](display.md) | 1280×720 MIPI-DSI, driver IC revisions, frame budget |
| [audio.md](audio.md) | ES8388 / ES7210, jack, expander-gated amp |
| [networking.md](networking.md) | C6 Wi-Fi 6 over SDIO, antenna select |
| [storage.md](storage.md) | Onboard microSD, 32 MiB PSRAM |
| [camera.md](camera.md) | Onboard SC2356 MIPI-CSI |
| [power.md](power.md) | NP-F550, charge-while-off, over-discharge |
| [expansion.md](expansion.md) | M5-Bus, Grove, Stamp, RS485, USB-A/C |
| [resources.md](resources.md) | Official docs, GitHub, BSP, schematics, datasheets |

Confirm the **screen driver sticker** on the back before flashing (ILI9881C+GT911 vs ST7123 vs ST7121). See [display](display.md).
