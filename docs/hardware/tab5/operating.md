# Tab5 operating rules

Labels as in the [platform reference](platform.md). Treat this as Specification from M5 unless a row says otherwise.

## Power button

| Action | Label | Detail |
|---|---|---|
| Power on | Specification | Single-click the power button while USB or battery is present |
| Power off | Specification | Double-click the power button |
| Download mode | Specification | Connect USB-C. Hold the power button until the **green LED blinks**, then release |
| Hard power cycle | Specification | Shut down before pulling power or swapping the battery. If power was yanked, wait 5 s before applying it again or the IMU may fail to init |

Factory firmware build guide: hold until the green LED blinks rapidly, then `idf.py flash` ([M5 ESP-IDF user demo](https://docs.m5stack.com/en/esp_idf/m5tab5/userdemo)).

## Tool chain

| Rule | Label | Detail |
|---|---|---|
| ESP-IDF | Specification | M5 factory demo documents **v5.4.2** (same pin as current BOX-3 qualification scripts; confirm on the unit) |
| Board support | Specification | ESP-BSP `m5stack_tab5`, or M5's tree inside `M5Tab5-UserDemo` |
| Arduino / PlatformIO | Specification | M5Unified ≥ 0.2.23 and M5GFX ≥ 0.2.30 for ST7123/ST7121 screen reset |
| Do not hand-wire DSI/CSI/codecs | Rule | Use the BSP. Screen reset goes through the IO expander, not a raw P4 GPIO |

Component source: [`espressif/esp-bsp` `bsp/m5stack_tab5`](https://github.com/espressif/esp-bsp/tree/master/bsp/m5stack_tab5). Factory firmware: [`m5stack/M5Tab5-UserDemo`](https://github.com/m5stack/M5Tab5-UserDemo). More in [resources](resources.md).

## Screen reset (I2C stability)

When the panel is ST7123 / ST7121, LCD_RST on PI4IO G4 must be push-pull or open-drain while driven **low**, then switched to **input pull-up** while driven high. Holding it as a push-pull high starves the shared I2C bus. M5 documents this on the [product page](https://docs.m5stack.com/en/core/Tab5).
