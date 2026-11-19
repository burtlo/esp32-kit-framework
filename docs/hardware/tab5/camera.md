# Tab5 camera (onboard MIPI-CSI)

Labels as in the [platform reference](platform.md). This is not the BOX-3 dock UVC camera.

## Sensor

| Item | Label | Detail |
|---|---|---|
| Sensor | Specification | SC2356, 2 MP (1600 × 1200) |
| Interface | Specification | MIPI-CSI dedicated lanes plus G32/G31 I2C, G36 MCLK |
| Reset | Specification | `CAM_RST` on PI4IOE5V6408-1 P6 |
| BSP capability | Specification | ESP-BSP camera example uses `espressif/esp_video` (component lists SC202CS; confirm the Tab5 overlay matches SC2356) |

I2C and CSI pin table: [product page](https://docs.m5stack.com/en/core/Tab5).

## Privacy (suggested)

A camera on a desk device is easy to distrust. The source project's rules:

- Capture only while a control is held. No always-on viewfinder to the network, and no "baby monitor" mode.
- A locked idle screen may show a count, never a live picture.

Onboard CSI can feed a viewfinder without USB 1.1 limits. That does **not** relax the hold-to-capture rule. Encode, still size, and PSRAM cost are unmeasured.

## USB-A host cameras

Tab5 USB-A is a USB 2.0 host, a different class from BOX-3's 12 Mbps dock port. Do not copy BOX-3 UVC bitrate tables. Prefer the onboard CSI for app work unless a USB camera is an explicit experiment.
