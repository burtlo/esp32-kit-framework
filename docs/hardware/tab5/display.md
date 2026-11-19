# Tab5 display and touch

Labels as in the [platform reference](platform.md).

## Panel

| Item | Label | Detail |
|---|---|---|
| Size / resolution | Specification | 5 in IPS TFT, 1280 × 720 (720p) |
| Interface | Specification | MIPI-DSI (dedicated DSI clock and data lanes; backlight LEDA on G22) |
| RGB565 full frame | Inferred | 1,843,200 bytes. BOX-3 is 153,600 bytes. LVGL and PSRAM budgets will not port 1:1 |
| Always-lit LCD | Specification | Not e-ink. Dim or blank when idle |
| Touch | Specification | I2C: SDA G31, SCL G32, INT G23. Controller depends on silicon revision |

## Driver IC revisions

Identify from the **sticker on the back**. Do not assume GT911.

| Date | Label | Change |
|---|---|---|
| 2025-05-09 | Specification | Initial: independent ILI9881C display + GT911 touch |
| 2025-10-14 | Specification | Integrated ST7123 display-touch. Early firmware may not run |
| 2026-04-28 | Specification | Screen driver IC ST7123 → ST7121 |

ESP-BSP lists display controllers `ili9881c` and `st7123`, and touch `gt911` / `st7123`. Confirm ST7121 support in the BSP version you pin.

Arduino: M5Unified ≥ 0.2.23, M5GFX ≥ 0.2.30. Screen-reset IO-expander rule is in [operating](operating.md).
