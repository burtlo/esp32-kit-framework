# Storage hardware (Tab5)

Labels as in the [platform reference](platform.md). BOX-3 SENSOR qualification (H32/H35/H38) does **not** apply; this slot is onboard and the pin map is different.

## Rule

Product storage policy is unchanged: the server holds the canonical inbox; the device keeps tokens in NVS; local media is for in-flight recordings, outbox, logs, and cache.

## Pools

| Pool | Size | Label | Notes |
|---|---|---|---|
| SPI flash | 16 MB | Specification | Firmware and NVS. Partition table is not the BOX-3 `partitions.csv` until a Tab5 image exists |
| PSRAM | 32 MB octal | Specification | Working memory. A 1280 × 720 RGB565 frame is ~1.8 MiB |
| microSD | onboard slot | Specification | SPI or SDIO 4-bit (G39–G44). No SENSOR accessory required |
| USB mass storage | USB-A host | Specification | USB 2.0 host class possible; untested |

## microSD pins

| ESP32-P4 | SDIO | SPI |
|---|---|---|
| G39 | DAT0 | MISO |
| G40 | DAT1 | |
| G41 | DAT2 | |
| G42 | DAT3 | CS |
| G43 | CLK | SCK |
| G44 | CMD | MOSI |

M5 factory code uses SDMMC 4-bit with LDO channel 4 at 3.3 V (`M5Tab5-UserDemo`).

## Buying a card

Until FatFs on this BSP is measured, keep the conservative BOX-3 shopping list: 16 GB **microSDHC**, FAT32, 512-byte sectors, name-brand Class 10. Do not assume SDXC/exFAT mounts. Re-run detection and a bounded write test on the first Tab5 (do not cite H38 as evidence).
