# Networking hardware limits (Tab5)

Labels as in the [platform reference](platform.md).

## Radio

| Topic | Label | Detail |
|---|---|---|
| Module | Specification | ESP32-C6-MINI-1U, not the P4 |
| Bands | Specification | 2.4 GHz Wi-Fi 6. Thread and Zigbee available on the C6. No 5 GHz Wi-Fi |
| Host link | Specification | SDIO: D0–D3 G11/G10/G9/G8, CMD G13, CK G12, RESET G15, IO2 G14 |
| C6 power | Specification | `WLAN_PWR_EN` on PI4IOE5V6408-2 P0 |
| Antenna | Specification | Internal 3D vs external MMCX. `RF_PTH_L_INT_H_EXT` / `RF_INT_EXT_SWITCH` on expander 0x43: low = internal, high = external |
| Cellular | Specification | None unless a Cat-M / NB-IoT / LoRaWAN Stamp is fitted |
| Topology | Product | Same as BOX-3: endpoint to home server over HTTPS/WSS; kits do not peer |
| TLS and time | Specification | P4 has RX8130CE RTC, which may survive a reboot better than BOX-3's 1970 boot; still verify SNTP before production TLS |

Upload throughput on this radio is **unmeasured**. Do not reuse BOX-3 PCM uplink numbers.

## Debugging

| Path | Label | Detail |
|---|---|---|
| USB serial | Specification | USB-C OTG / CDC (Arduino flags use `ARDUINO_USB_CDC_ON_BOOT`) |
| Download | Specification | Hold power until green LED blinks ([operating](operating.md)) |
