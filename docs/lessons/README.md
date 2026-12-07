# Lessons

What Family Link learned about these boards, LVGL and ESP-IDF, each the hard way. One page per lesson: what happened, how it was measured, and the rule that came out of it. Read these before tuning memory or the display.

Numbers come from Family Link's boards (ESP32-S3-BOX-3 and M5Stack Tab5) on ESP-IDF 5.4.2 and LVGL 9.6, November 2026.

| Lesson | Rule |
|---|---|
| [LVGL memory placement](lvgl-memory-placement.md) | LVGL's object memory can live in PSRAM at no frame cost; that frees about 32 KB of internal RAM on the BOX-3 |
| [BOX-3 display](box3-display.md) | 40 MHz SPI is the ceiling; taller draw buffers and a 32 KB instruction cache are what make frames faster |
| [No transform layers](no-transform-layers.md) | Scaling or rotating a widget allocates a full layer from the LVGL heap; when that fails, LVGL crashes |
| [Widget callbacks cost heap](widget-callbacks-cost-heap.md) | Every `lv_obj_add_event_cb` allocates for the widget's life; derive a class instead |
| [Host tests are 32-bit](host-tests-are-32-bit.md) | A 64-bit host misreports LVGL pool headroom by about 1.5x |
| [Check the glass](check-the-glass.md) | Screenshots come from LVGL memory, not the panel; display changes count only after someone looks |
| [Task priority and LVGL](task-priority-and-lvgl.md) | A worker above the LVGL task freezes the screen during TLS handshakes |
| [Leaks: judge the lowest point](leaks-lowest-point.md) | Judge each cycle's lowest free memory, not the value at its end |
| [BLE costs internal RAM](ble-memory-cost.md) | The Bluetooth controller takes about 21 KB at boot; run it from flash and release it after use |
| [Tab5: flash writes pause PSRAM](tab5-flash-writes.md) | The panel reads its frame buffer from PSRAM, so long flash writes flicker the screen |
| [ESP-IDF version pinning](idf-version-pinning.md) | Build only on the exact IDF tag; registry components drift |
| [Diagnostics are permanent](diagnostics-are-permanent.md) | Probes are features behind a setting, off by default, never throwaway logs |
| [Tab5 Wi-Fi: the C6 reset is active-high](tab5-wifi-c6-reset.md) | esp_hosted's default reset polarity leaves the Tab5's Wi-Fi chip in reset; the board defaults set it right |
| [USB serial drops bytes through stdout](usb-serial-drops-bytes.md) | Send data the host decodes with the driver's blocking write, a line at a time |
| [Find boards by USB serial](boards-by-usb-serial.md) | Ports move; flash the board whose serial matches, never the one you assume |
| [Tests people run by hand](interactive-tests.md) | Show the operator's step on the screen; run audio tests in separate rooms |

A new lesson gets its own page and a row here. Say what was measured, on what, and when.
