# Platform comparison

Vendor Specification unless a cell says Observed or Measured. Tab5 numbers are vendor figures unless marked.

| Topic | box3 | tab5 |
|---|---|---|
| Application SoC | ESP32-S3-WROOM-1 N16R16, Xtensa LX7 dual 240 MHz | ESP32-P4NRW32, RISC-V dual 360 MHz + LP 40 MHz |
| Radio | On-chip 2.4 GHz Wi-Fi 4 + Bluetooth 5 LE | ESP32-C6-MINI-1U over SDIO: 2.4 GHz Wi-Fi 6, Thread, Zigbee |
| Flash / PSRAM | 16 MiB / 16 MiB | 16 MB / 32 MB octal |
| Display | 2.4 in 320 × 240 SPI (ILI9341) | 5 in 1280 × 720 MIPI-DSI (ILI9881C+GT911, ST7123, or ST7121) |
| RGB565 full frame | 153,600 B | ~1,843,200 B |
| Touch | GT911 + red-circle zone | GT911 or integrated ST7123/ST7121 |
| Audio | ES8311 + ES7210, 1 W, no jack, analog mute latch | ES8388 + ES7210, 1 W, 3.5 mm jack, amp on IO expander |
| Camera | None onboard; USB-A 1.1 UVC on DOCK | SC2356 2 MP MIPI-CSI onboard |
| microSD | SENSOR accessory only (SDMMC; clashes with Pmod I2S) | Onboard SDIO/SPI |
| USB | Main USB-C device; dock USB-A full-speed host | USB-C 2.0 OTG + USB-A host |
| Power | USB 5 V | USB-C (charge while on) + optional NP-F550 |
| Expansion | One gold-finger: DOCK or SENSOR | M5-Bus, Grove, Ext.Port, RS485, Stamp, both USB ports |
| BSP | `espressif/esp-box-3` | `m5stack_tab5` / M5 Tab5 user demo |
| Download | Boot + Reset on main USB-C | Hold power until green LED blinks |
| Framework support | `kit_board`, labs, app template | `kit_board`, labs, app template |

Details: [box3](box3/README.md), [tab5](tab5/README.md). Vendor URLs: [box3/resources](box3/resources.md), [tab5/resources](tab5/resources.md).
