# Tab5 power

Labels as in the [platform reference](platform.md). These vendor notes are easy to miss and will look like IMU or charge bugs.

## Sources

| Item | Label | Detail |
|---|---|---|
| USB-C | Specification | 5 V charge and data when the unit is on |
| Battery | Specification | Removable NP-F550, 7.4 V, 2000 mAh (14.8 Wh) on Kit SKU K145 |
| Charge IC | Specification | IP2326 |
| Monitor | Specification | INA226 bus current and voltage |
| Buck-boost | Specification | MP4560 |
| Vendor runtime | Specification | About 6 h at 50% brightness, Wi-Fi on, from 8.23 V full to 6.0 V shutdown |

## Charge and shutdown traps

| Rule | Label | Detail |
|---|---|---|
| Charge only while on | Specification | The unit does not charge when powered off. Power on, then charge |
| Over-discharge (< 6 V) | Specification | Pack enters protection. Remove battery, reset the device, reinstall pack, charge from USB-C. Trickle charge can last several minutes until voltage exceeds 6 V |
| Swap / unplug | Specification | Shut down first. After a live disconnect, wait 5 s before power-on or BMI270 may fail to initialize |
| Install pack | Specification | Unit off. Hold the red locking button, slide pack onto the BATTERY rail, release |

## Battery sensing and charge control

From M5Stack's `Tab5_Schematics_PDF.pdf` (docs.m5stack.com Tab5 page), pages 1 and 5.

| Item | Label | Detail |
|---|---|---|
| Pack path | Specification | J12 → Q5 (reverse protection) → `SYS_BAT_PRE` → R39 **5 mΩ** shunt → `SYS_BAT_2S` |
| INA226 (U31) | Specification | I2C 0x41 on the shared bus. IN+ and VBUS on `SYS_BAT_PRE`, so bus voltage is the 2S pack. Current is positive when it leaves the pack. Shunt LSB 2.5 µV = 0.5 mA per count |
| `CHG_STAT` | Specification | IP2326 `BAT_STAT` → R37 5.1 kΩ → PI4IOE5V6408 **0x44 P6**. Polarity unmeasured. M5's demo BSP reads this pin as `bsp_usb_c_detect()`, but the schematic names it `CHG_STAT` |
| `CHG_EN` | Specification | 0x44 **P7** → R59 10 kΩ → IP2326 `EN` |
| `nCHG_QC_EN` | Specification | 0x44 P5 → Q1 gate (fast-charge select) |
| `PWROFF_PULSE` | Specification | 0x44 P4 |
| USB present | Specification | No sense line. USB and `PRE_5V` meet through MAX40200 ideal diodes |
| No-pack reading | Measured | 2026-11-14, tab-b on USB, no pack: INA226 answers at 0x41, rail 1211 mV, shunt 0, `CHG_STAT` 0 |
| CHG_EN before 2026-11-14 | Measured, tab-a | The Espressif `m5stack_tab5` BSP never drives P7, and the PI4IOE driver resets every pin to input with pull-down and every output to high-impedance (register 0x07 = 0xFF). With P7 low, tab-a's pack read 1142 mV, the same as no pack, and drew no charge |
| CHG_EN now | Measured, tab-a | The firmware sets P7 high, output, **push-pull** (`esp_io_expander_set_output_mode`; direction and level alone leave it floating). tab-a's pack then read 7745 mV and charged at about 450 mA on USB (shunt -896 counts), rising about 7 mV in 20 s. Fast charge P5 is left as the board sets it |
| P7 read-back | Measured | Reads 0 through the input register even while driven high and charging. Trust the INA226 current, not this bit |

## Expansion 5 V

`EXT5V_EN` on PI4IOE5V6408-1 P2 gates 5 V to M5-Bus, the 2.54-10P header, and HY2.0-4P. USB-A 5 V is `USB5V_EN` on expander 2 P3.
