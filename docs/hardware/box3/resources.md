# BOX-3 resources

Official product, GitHub, BSP, schematic, and chip documents. Prefer these over forum copies. Dates and URLs as of November 2026.

## Product and getting started

| Resource | URL |
|---|---|
| User guide (getting started) | https://documentation.espressif.com/esp-box/master/docs/getting_started.md |
| Hardware overview (main unit, DOCK, SENSOR) | https://github.com/espressif/esp-box/blob/master/docs/hardware_overview/esp32_s3_box_3/hardware_overview_for_box_3.md |
| Board manager reference | https://docs.espressif.com/projects/esp-board-manager/en/latest/references/boards/esp32_s3_box_3.html |
| Development boards document index | https://www.espressif.com/en/support/download/documents/development-board |

## GitHub and board support

| Resource | URL |
|---|---|
| `espressif/esp-box` (examples, hardware files, 3D shell) | https://github.com/espressif/esp-box |
| BOX-3 hardware tree (schematics, PCB, CAD) | https://github.com/espressif/esp-box/tree/master/hardware |
| Main-board schematic PDF (V1.1, 2023-08-08) | https://github.com/espressif/esp-box/blob/master/hardware/SCH_ESP32-S3-BOX-3_V1.0/SCH_ESP32-S3-BOX-3-MB_V1.1_20230808.pdf |
| ESP-BSP `esp-box-3` source | https://github.com/espressif/esp-bsp/tree/master/bsp/esp-box-3 |
| Component registry `espressif/esp-box-3` | https://components.espressif.com/components/espressif/esp-box-3 |
| USB camera LCD example | https://github.com/espressif/esp-box (search `usb_camera_lcd_display`) |

Product firmware uses the BSP package; do not hand-wire the display, touch, codecs, or PA ([operating](operating.md)).

## SoC and radio

| Document | URL |
|---|---|
| ESP32-S3 datasheet | https://www.espressif.com/sites/default/files/documentation/esp32-s3_datasheet_en.pdf |
| ESP32-S3 technical reference | https://www.espressif.com/sites/default/files/documentation/esp32-s3_technical_reference_manual_en.pdf |
| ESP32-S3-WROOM-1 datasheet | https://www.espressif.com/sites/default/files/documentation/esp32-s3-wroom-1_wroom-1u_datasheet_en.pdf |
| ESP-IDF programming guide | https://docs.espressif.com/projects/esp-idf/en/latest/esp32s3/ |

## Codecs, display, touch

| Part | Role | Document |
|---|---|---|
| ES8311 | DAC / speaker codec | https://www.everest-semi.com/pdf/ES8311%20PB.pdf |
| ES7210 | Mic ADC | https://www.everest-semi.com/pdf/ES7210%20PB.pdf |
| ILI9341 | SPI LCD (typical BOX-3 panel) | Vendor ILI9341 datasheet (Ilitek); BSP also lists ST7789 |
| GT911 | Capacitive touch | Goodix GT911 datasheet; BSP also lists TT21100 |

## Related Espressif application notes

| Topic | URL |
|---|---|
| Acoustic echo cancellation (`esp-sr`) | https://docs.espressif.com/projects/esp-sr/en/latest/esp32s3/acoustic_echo_cancellation/README.html |
| USB host streaming (`usb_stream`) | https://components.espressif.com/components/espressif/usb_stream |
