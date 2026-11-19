# BOX-3 power

Labels as in the [platform reference](platform.md).

| Item | Label | Detail |
|---|---|---|
| Main USB-C | Specification | 5 V in, serial, JTAG, and flashing |
| Dock USB-C | Specification | 5 V in only. Do not flash through it |
| Dock USB-A | Specification | Host port; not a power source for the board |
| Battery | Specification | None on the main unit or DOCK. SENSOR has an 18650 slot. box-a, b and c run on it since 2026-11. box-d stays USB-only for good; its dock will never have a battery |
| Brownout | Inferred | A flaky cable looks like a flash or boot failure; try another data-capable cable first ([operating](operating.md)) |

## SENSOR dock battery

From `SCH_ESP32-S3-BOX-3-SENSOR-01_V1.1_20230922.pdf` and `SCH_ESP32-S3-BOX-3-MB_V1.1_20230808.pdf` in the esp-box repo (`hardware/SCH_ESP32-S3-BOX-3_V1.0/`).

| Item | Label | Detail |
|---|---|---|
| Voltage sense | Specification | `VBAT` → R15 301 kΩ / R16 100 kΩ → `BAT_MEAS_ADC` → GPIO10 (ADC1 CH9). Battery mV = pin mV × 4.01 |
| Charger | Specification | AP5056, 500 mA (R10 2 kΩ). Red LED charging, green LED full |
| Charge status to MCU | Specification | None. `CHRG` and `STDBY` drive the LEDs only |
| USB-present to MCU | Specification | None. VBUS and dock 5 V join through diodes and a P-FET power path (Q6) |
| Protection | Specification | DW01-A with 8205A FETs on the cell |
| Switch SW1 | Specification | ON joins the cell to `VBAT` and USB to the charger. OFF cuts both, so the cell does not charge while OFF |
| First reading | Measured | 2026-11-14, box-a on USB, SW1 ON: pin 1018 mV, raw 1211–1212, battery 4082 mV. Two minutes, 24 reads, no change beyond one raw count |
| SW1 OFF reading | Unknown | Whether the ADC reads 0 or a back-fed voltage with USB in. Measure in plan step 1 |
