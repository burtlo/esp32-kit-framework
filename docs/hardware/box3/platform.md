# ESP32-S3-BOX-3 platform reference

Facts about the board, kept from Family Link's first proof of concept. A move to other hardware means re-checking every row on that platform.

Related: [operating](operating.md), [display](display.md), [audio](audio.md), [networking](networking.md), [storage](storage.md), [camera](camera.md), [power](power.md), [expansion](expansion.md), [resources](resources.md).

## Main unit

| Item | Label | Value |
|---|---|---|
| Module | Specification | ESP32-S3-WROOM-1 **N16R16**: 16 MiB quad SPI flash and 16 MiB octal PSRAM |
| CPU | Specification | Dual-core Xtensa LX7, up to 240 MHz |
| On-chip SRAM | Specification | 512 KiB |
| Radio | Specification | 2.4 GHz Wi-Fi 802.11 b/g/n and Bluetooth 5 LE. No 5 GHz, no cellular. BLE only, so no A2DP audio |
| Display | Specification | 2.4 in ILI9341 SPI LCD, 320 × 240. A full RGB565 frame is 153,600 bytes |
| Touch | Specification | Capacitive GT911, plus a customizable "red circle" touch zone under the glass |
| Mics | Specification | Two digital mics into an ES7210 ADC |
| Speaker | Specification | 8 Ω / 1 W cone through an ES8311 DAC and NS4150 class-D amp (PA enable GPIO46) |
| Buttons | Specification | Mute (top latch), Boot/function, Reset. Boot plus Reset enters download mode |
| Camera | Specification | None onboard |
| Sensors | Specification | IMU and AHT30 temperature/humidity on some mappings; unused by Family Link |

Remove the **screen protector** or the mics are muffled (Espressif's own note).

## Flash and memory

Family Link's layout had a 2 MiB factory app slot at `0x10000` (the labs here use 6 MiB). Findings from the v1 build, kept because they explain why the slot grew:

| Finding | Label | Value |
|---|---|---|
| v1 default layout | Observed | `SINGLE_APP_LARGE`, app about 1.5 MiB at `0x10000`, **15,175,680 B** of flash left unpartitioned |
| v1 shell size | Measured (2026-10-04) | 1,484,272 B in the 1.5 MiB slot (about 3.4 percent free) |
| v1 shell plus Opus | Measured | 1,665,808 B, which overflowed the slot by 129,808 B. A 2.125 MiB slot cleared it. (Opus adoption in Family Link) |
| Backups from different boards | Observed | Some units boot from `ota_0` at `0x20000` instead of `factory` at `0x10000`. A restore must match the kit's app partition |
| PSRAM | Specification | 16 MiB working memory, lost on reset |

## Pins to leave alone

| Pins | Why |
|---|---|
| GPIO15, 16, 17, 45, 2 | I2S0 to the codecs (DOUT, DSIN, SCLK, LRCK, MCLK) |
| GPIO46 | Speaker amp enable |
| GPIO1 | Mute latch status |
| GPIO19 / 20 | USB D− / D+ (also Pmod1 IO6 / IO2) |
| GPIO40 / 41 | Dock I2C (Pmod1 IO4 / IO8) |
| GPIO43 / 44 | UART0 (Pmod2 IO8 / IO4) |
| GPIO 9, 11, 12, 13, 14, 42 | SDMMC on the SENSOR. These overlap the dock's Pmod I2S map, so a board uses SENSOR storage **or** dock audio add-ons, not both |

## Limits worth remembering

| Limit | Label | Notes |
|---|---|---|
| 1 W speaker | Specification | Desk volume, not room-filling |
| 2.4 GHz only | Specification | Use the 2.4 GHz SSID when a router splits bands |
| No wake word | Product rule | The mic opens only while a control is held |
| One accessory | Specification | A camera or USB stick (DOCK) and a microSD (SENSOR) cannot be fitted together |
| Open hardware | Specification | Schematics, PCB and a 3D-printable shell are in Espressif's [`esp-box`](https://github.com/espressif/esp-box) repository |
