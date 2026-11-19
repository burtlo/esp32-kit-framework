# M5Stack Tab5 platform reference

Vendor facts from [M5 Tab5 docs](https://docs.m5stack.com/en/core/Tab5). Re-check every row on a physical unit before treating it as Observed. Related: [operating](operating.md), [display](display.md), [audio](audio.md), [networking](networking.md), [storage](storage.md), [camera](camera.md), [power](power.md), [expansion](expansion.md), [resources](resources.md).

## Main unit

| Item | Label | Value |
|---|---|---|
| Application SoC | Specification | ESP32-P4NRW32, RISC-V dual-core up to 360 MHz plus LP single-core 40 MHz |
| Wireless SoC | Specification | ESP32-C6-MINI-1U, connected over SDIO. Not an on-package radio on the P4 |
| Flash | Specification | 16 MB |
| PSRAM | Specification | 32 MB octal |
| Radio | Specification | 2.4 GHz Wi-Fi 6; Thread and Zigbee on the C6. No 5 GHz Wi-Fi. Cellular only if a Stamp module is fitted |
| Antenna | Specification | Built-in 3D antenna and two MMCX external ports; software select via IO expander |
| Display | Specification | 5 in IPS TFT, 1280 × 720, MIPI-DSI. Driver IC varies by manufacturing date ([display](display.md)) |
| Touch | Specification | GT911 on early units; ST7123 / ST7121 integrated display-touch on later units |
| Camera | Specification | SC2356 2 MP (1600 × 1200) MIPI-CSI |
| Mics | Specification | Dual-mic array into ES7210 (AEC front end) |
| Speaker | Specification | 8 Ω / 1 W through ES8388 and NS4150B (enable on IO expander) |
| Headphone | Specification | 3.5 mm jack, detect on IO expander |
| Buttons | Specification | Combined power / download key. Single-click on, double-click off |
| Sensors | Specification | BMI270 6-axis IMU; RX8130CE RTC; INA226 power monitor |
| USB | Specification | USB-C USB 2.0 OTG; USB-A host |

## SKUs

| SKU | Label | Contents |
|---|---|---|
| Tab5 **C145** | Specification | Main unit plus 1.25-6P cable. Needs USB or a separately purchased battery |
| Tab5 Kit **K145** | Specification | Same plus removable NP-F550 7.4 V 2000 mAh (14.8 Wh) pack |

Size: Tab5 128.0 × 80.0 × 12.0 mm (kit 26.7 mm with battery). Operating temperature 0–40 °C. Side 1/4″-20 tripod nut.

## Pins and buses to leave alone

Pin maps are on the [product page](https://docs.m5stack.com/en/core/Tab5). Do not reuse these for app GPIO without checking the schematic.

| Group | Why |
|---|---|
| MIPI-DSI dedicated lanes | LCD |
| MIPI-CSI dedicated lanes | Camera |
| G30 / G27 / G26 / G29 / G28 | I2S to ES8388 (TX) and ES7210 (RX) |
| G31 / G32 | Shared I2C (codecs, touch, IMU, RTC, INA226, IO expanders) |
| G8–G15 | ESP32-C6 SDIO, reset, IO2 |
| G39–G44 | onboard microSD |
| PI4IOE5V6408 @ 0x43 / 0x44 | Speaker enable, LCD/TP/CAM reset, HP detect, C6 power, USB-A 5 V, antenna select |

## Limits worth remembering

| Limit | Label | Notes |
|---|---|---|
| 1 W speaker | Specification | Same class as BOX-3; headphones are available on this board |
| 2.4 GHz only | Specification | Wi-Fi 6, still no 5 GHz |
| Dual-chip bring-up | Specification | C6 must be powered (`WLAN_PWR_EN`) before Wi-Fi exists |
| Screen silicon | Specification | Firmware that assumes GT911 fails on ST7123/ST7121 units |
| Charge-off | Specification | Will not charge while powered off ([power](power.md)) |
| RGB565 full frame | Inferred | 1280 × 720 × 2 = 1,843,200 bytes, about 12× a BOX-3 frame |
