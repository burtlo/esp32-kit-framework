# Tab5 expansion

Labels as in the [platform reference](platform.md). Unlike BOX-3, there is no single gold-finger that forces DOCK **or** SENSOR.

| Interface | Label | Role |
|---|---|---|
| USB-C | Specification | USB 2.0 OTG, serial, flash, charge (while on) |
| USB-A | Specification | Host; 5 V gated by expander. Mouse/keyboard in vendor demos |
| HY2.0-4P (PORT.A) | Specification | GND, 5 V, G53, G54 |
| M5-Bus | Specification | Rear 30-pin Module connector (SPI, UART, I2C, GPIOs, HVIN, 5 V, BAT) |
| Ext.Port 2.54-10P | Specification | GPIO header |
| RS485 | Specification | SIT3088, G21 RX / G20 TX / G34 DIR, 6–24 V, switchable 120 Ω |
| Stamp pads | Specification | Cat-M / NB-IoT / LoRaWAN class modules |
| microSD | Specification | Onboard; see [storage](storage.md) |
| 1/4″-20 nut | Specification | Tripod / bracket |

Full M5-Bus pin table: [product page](https://docs.m5stack.com/en/core/Tab5). Enable expansion 5 V with `EXT5V_EN` ([power](power.md)).
