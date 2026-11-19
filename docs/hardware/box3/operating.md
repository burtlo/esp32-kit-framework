# BOX-3 operating rules

Labels as in the [platform reference](platform.md).

| Rule | Label | Detail |
|---|---|---|
| Flash through the main unit's USB-C | Observed | Not the dock USB-C. Unplug a dock USB-A camera while flashing |
| Download mode | Specification | Hold Boot, tap Reset, release Boot |
| Cable | Observed | Use a data-capable USB-C cable. If flashing fails, try another |
| Stock firmware | Specification | Wake-word demo ("Hi E.S.P."). Replace all of it before the unit goes to another house |
| Tool chain | Observed | ESP-IDF (qualification scripts pinned v5.4.2), LVGL for UI, codecs on I2S0 |
| Board support | Observed | Use the ESP-BSP `esp-box-3` package. Do not hand-wire the display, touch, codecs or PA |

Component: [`espressif/esp-box-3`](https://components.espressif.com/components/espressif/esp-box-3). Source: [`espressif/esp-bsp` `bsp/esp-box-3`](https://github.com/espressif/esp-bsp/tree/master/bsp/esp-box-3). More links in [resources](resources.md).
