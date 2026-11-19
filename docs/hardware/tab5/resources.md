# Tab5 resources

Official product, GitHub, BSP, schematic, and chip documents. Prefer these over forum copies. Dates and URLs as of November 2026.

## Product

| Resource | URL |
|---|---|
| Tab5 product page (specs, pin maps, revisions) | https://docs.m5stack.com/en/core/Tab5 |
| Schematic PDF | https://m5stack-doc.oss-cn-shenzhen.aliyuncs.com/1132/Tab5_Schematics_PDF.pdf |
| Arduino program / upload | https://docs.m5stack.com/en/arduino/m5tab5/program |
| ESP-IDF factory firmware build | https://docs.m5stack.com/en/esp_idf/m5tab5/userdemo |

M5 also publishes UiFlow2, structure files, and Easyloader from the product page.

## GitHub and board support

| Resource | URL |
|---|---|
| Factory / user demo (ESP-IDF v5.4.2) | https://github.com/m5stack/M5Tab5-UserDemo |
| Tab5 BSP sources inside the demo | https://github.com/m5stack/M5Tab5-UserDemo/blob/main/platforms/tab5/components/m5stack_tab5/m5stack_tab5.c |
| ESP-BSP `m5stack_tab5` | https://github.com/espressif/esp-bsp/tree/master/bsp/m5stack_tab5 |
| M5Unified | https://github.com/M5Stack/M5Unified |
| M5GFX | https://github.com/M5Stack/M5GFX |

Arduino: pin `M5Tab5` in Board Manager; M5Unified ≥ 0.2.23 and M5GFX ≥ 0.2.30 for ST7123/ST7121 reset handling.

## SoC

| Document | URL |
|---|---|
| ESP32-P4 datasheet | https://www.espressif.com/sites/default/files/documentation/esp32-p4_datasheet_en.pdf |
| ESP32-P4 technical reference | https://docs.espressif.com/projects/esp-idf/en/latest/esp32p4/hw-reference/index.html |
| ESP-IDF ESP32-P4 getting started | https://docs.espressif.com/projects/esp-idf/en/latest/esp32p4/get-started/index.html |
| ESP32-C6 datasheet | https://www.espressif.com/sites/default/files/documentation/esp32-c6_datasheet_en.pdf |
| ESP32-C6-MINI-1 datasheet | https://www.espressif.com/sites/default/files/documentation/esp32-c6-mini-1_datasheet_en.pdf |

## Codecs, display, sensors, power

M5 links these from the product **Datasheets** section (open the product page if a direct PDF moves):

| Part | Role |
|---|---|
| ES8388 | DAC / headphone / speaker codec |
| ES7210 | Mic ADC / AEC front end |
| NS4150B | Class-D speaker amp |
| ST7123 / ST7121 | Integrated display + touch (later units) |
| ILI9881C + GT911 | Early display + touch pair |
| SC2356 | 2 MP camera |
| BMI270 | 6-axis IMU |
| RX8130CE | RTC |
| INA226 | Bus current / voltage |
| IP2326 | Charge management |
| NP-F550 | Removable battery (kit) |

Everest codec PDFs (same family as BOX-3):

- ES8388: https://www.everest-semi.com/pdf/ES8388%20PB.pdf
- ES7210: https://www.everest-semi.com/pdf/ES7210%20PB.pdf
