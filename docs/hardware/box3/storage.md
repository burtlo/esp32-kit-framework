# Storage hardware and qualification outcomes (BOX-3)

Labels as in the [platform reference](platform.md). The v1 qualification runs (H32 on-chip, H35/H37/H38 attached) are summarized here; Family Link's LAB-16 measured attached storage further.

## Rule

| Statement | Label |
|---|---|
| The server holds the canonical inbox and play head. The device keeps Wi-Fi settings and tokens in NVS | Product |
| Device storage is for recordings in flight, an outbox, logs, and cached media; it does not replace the server archive | Product |
| Anything not on the server or on durable local media is lost at power loss. PSRAM is empty after reset | Observed |

## Pools

| Pool | Size | Label | Notes |
|---|---|---|---|
| SPI flash | 16 MiB | Specification | Firmware and NVS; each project's `partitions.csv` sets the layout |
| PSRAM | 16 MiB | Specification | Working memory only. The v1 shell planned about 12 MiB of known large buffers while uploading a 180 s take, which was marginal until measured (Family Link's LAB-15 measured it) |
| On-chip FAT volume | about 12 MiB modeled | Inferred | Would hold roughly 35 to 40 ten-second PCM clips |
| microSD on the SENSOR | up to 32 GB | Specification | Not present on the BOX-3B or the DOCK |
| USB stick on the DOCK | | Specification | USB 1.1 full-speed host. Never qualified; shares the one USB-A port with a camera |

## On-chip flash outbox (H32)

| Result | Label | Detail |
|---|---|---|
| Boot, mount, and Opus-sized writes at a 2 s cadence | Observed | 0 deadline misses |
| PCM-rate writes | Observed | **Failed**: 79 of 90 and 44 of 90 deadline misses on two runs. Later phases were never reached |
| Write coalescing at a 4 KiB cluster | Observed | Closed at the source review; did not rescue PCM cadence |
| Status | | On-chip FAT is not approved as a PCM outbox at those rates. Opus-sized writes are viable |

## microSD on the SENSOR (H35, H37, H38)

| Item | Label | Detail |
|---|---|---|
| Slot | Specification | SDMMC 4-bit on GPIO 9, 11, 12, 13, 14, 42. These overlap the dock Pmod I2S map, so pick SENSOR storage **or** dock audio add-ons |
| Supported media | Specification and Observed | 16 or 32 GB microSDHC with 512-byte sectors; take capacity from the card's geometry, not its label |
| H35 | Observed | Detection, identity and geometry passed on the bound 32 GB cards |
| H37 | Observed | Read-only MBR/FAT metadata, zero writes: passed |
| H38 v1 | Observed | A bounded 512 MiB FAT32 window (LBAs 32768 to 1081343), a fixed I/O matrix and five remounts: **passed** on the bound 32 GB cards (two units). Profile `sdmmc_bounded_fat32_v1` |
| Not shown | | Cadence on SD, fault and power-loss behavior, near-full cards, physical removal, other card families, full-card use |
| After H38 | Observed | The card's MBR differs from its pre-test snapshot, so a retry needs a fresh read-only pass |

A 64 GB SDXC card (121,503,744 sectors, exFAT) was retired as a test target after it exposed geometry assumptions. Do not reuse that card geometry for new qualification.

## Buying and formatting a microSD card

| Choice | Guidance |
|---|---|
| Capacity | 16 GB is plenty. Family Link wrote small sequential files (16 kHz PCM is about 32 KB/s) |
| Type | microSDHC, not SDXC. HC cards ship as FAT32; SDXC ships exFAT, which ESP-IDF FatFs does not mount by default |
| Speed | Class 10 or UHS-I U1. Faster ratings buy nothing here |
| Brand | A name brand (SanDisk Ultra, Samsung EVO Select). Some 32 GB cards failed `sdmmc_card_init` in community reports, so keep a 16 GB spare when debugging |
| Format | FAT32 (MBR), 32 KB allocation unit or the default, 512-byte sectors |
| Avoid | 64 GB or larger cards, A2/V30/UHS-II premium cards, full-size SD without a microSD adapter |

## What each failure costs

| Event | Today |
|---|---|
| Upload fails | The recording survives only if a durable outbox exists. The v1 shell had none and discarded the take |
| Card will not mount | Check the card is FAT32 and seated; the SENSOR dock shares pins with Pmod I2S |
