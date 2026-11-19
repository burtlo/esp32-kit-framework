# Audio hardware (Tab5)

Labels as in the [platform reference](platform.md). BOX-3 mute-latch and 120 ms speaker-prime rules do **not** automatically apply.

## Onboard path

```
Playback: I2S -> ES8388 (0x10) -> NS4150B -> 8 ohm / 1 W speaker
          ES8388 also drives the 3.5 mm jack; HP_DET on IO expander
Capture:  dual mics -> ES7210 (0x40) AEC front end -> I2S
Speaker enable: PI4IOE5V6408-1 P1 (SPK_EN), not a raw P4 GPIO
```

| Piece | Label | Detail |
|---|---|---|
| ES8388 pins | Specification | MCLK G30, SCLK G27, DSDIN G26, LRCK G29, SCL G32, SDA G31 |
| ES7210 pins | Specification | MCLK G30, SCLK G27, ASDOUT G28, LRCK G29, SCL G32, SDA G31 |
| Jack | Specification | 3.5 mm headphone jack present (BOX-3 has none) |
| Speaker | Specification | 1 W @ 8 Ω NS4150B |
| Mute latch | Specification | No BOX-3-style analog mute latch documented |
| Sample format | | Unmeasured on this board. Do not copy BOX-3 16 kHz assumptions without a run |

## Recording and privacy (suggested, not Tab5 silicon)

| Rule | Label | Detail |
|---|---|---|
| Mic live only while recording | Suggested | As on the BOX-3; the Tab5 has no mute latch, so gate it in software |
| Half-duplex / AEC | Specification | ES7210 is marketed as an AEC front end. Full-duplex on P4 is unproven here |
| Playback click | | Unmeasured. BOX-3 120 ms zero prime is path-specific; re-measure on ES8388 + NS4150B |

## Do not assume from BOX-3

No GPIO1 mute status, no Pmod I2S1 map, no "jack is absent so headphones need a DAC board". Amp enable is on the expander. I2C is shared with touch and camera reset; a bad LCD_RST sequence breaks codecs too ([operating](operating.md)).
