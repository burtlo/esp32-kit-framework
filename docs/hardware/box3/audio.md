# Audio hardware (BOX-3)

Labels as in the [platform reference](platform.md): Specification, Observed, Inferred, Measured.

## Onboard path

```
Playback: I2S0 -> ES8311 DAC -> NS4150 class-D -> 8 ohm / 1 W speaker   (PA enable GPIO46)
Capture:  two mics -> ES7210 ADC (MIC1 + MIC2) -> I2S0 DSIN (GPIO16)
          top mute latch (GPIO1) can analog-mute the onboard pair
```

| Piece | Label | Detail |
|---|---|---|
| ES7210 inputs | Specification | MIC1 and MIC2 are the front mics. MIC3 is the playback reference for Espressif's echo-cancel demos. MIC4 is normally not populated |
| I2S0 pins | Specification | SCLK GPIO17, LRCK GPIO45, MCLK GPIO2, DOUT GPIO15, DSIN GPIO16. None reach the Pmod headers |
| Codec volume | Observed | Goes to 100, which `esp_codec_dev` maps to 0 dB. That is the digital ceiling; a quiet speaker is not a software bug |
| Sample format | Observed | 16 kHz, signed 16-bit little-endian, mono. Opus at 16 kbps worked on the same path |
| Jacks | Specification | No headphone or microphone jack. The ES8311 has a headphone driver, but the board routes output to the NS4150 only |
| Do not rewrite I2S0 | Rule | Add a parallel path or tap an existing one instead of changing the codec setup |

## Recording rules

| Rule | Label | Detail |
|---|---|---|
| Mic live only while recording | Suggested | No wake word and no always-on listening |
| Hardware mute latch | Specification | Latched down means the onboard mics are analog-dead. Firmware must still gate recording on the push-to-talk control. The latch does not gate an external I2S mic |
| Half-duplex calls | Observed | Mute playback while transmitting. Full duplex with echo cancellation was not attempted |
| Same-desk echo | Observed | Two kits in one room feed back; test calls in separate rooms |

## Playback start click

After the codec path has been idle, the first source samples can produce a sharp click at the speaker. The root cause was never closed.

| Rule | Label | Detail |
|---|---|---|
| Silent prime | Observed (owner accepted the residual) | Before source samples on start and on resume, write about **120 ms of zeros** (1,920 samples at 16 kHz). Do not advance the message play head and do not treat it as a tone or an amplifier power cycle |
| Residual | Observed | The prime reduces the transient; it does not prove a click-free speaker |
| Scope | Inferred | Needed on this speaker path. A different DAC or amplifier needs its own measurement |
| Record click | Observed | Every take starts with a button/codec click. Drop the first 50 to 100 ms after the ADC opens |
| Drain after play | Observed | A short zero-fill after the last sample (about 60 to 80 ms) keeps the tail from being cut |

## Louder output, headphones, external mic

None of this is wired in firmware. It records what the hardware allows.

| Goal | Option | Effort |
|---|---|---|
| Louder | Swap in a larger 8 Ω cone behind the same NS4150 | Open the shell; no firmware |
| Louder | MAX98357A class-D board on the dock Pmod, driven from I2S1 | New I2S1 transmit copy; feed 5 V from dock VBUS, not a GPIO |
| Headphones | PCM5102A DAC plus a headphone amplifier on the Pmod, driven from I2S1 | I2S1 copy; optionally drive GPIO46 low so the cone stays quiet |
| Headphones | Tap the ES8311 headphone output inside the case with AC-coupling caps and a 3.5 mm jack | PCB work; stays on I2S0 |
| External mic | INMP441 or ICS-43434 I2S digital mic on the Pmod, read from I2S1 RX | Must be software-muted when the control is up |
| External mic | Electret on a spare ES7210 input (MIC4) | PCB work; check the schematic first |

Suggested Pmod 2 wiring for I2S1 (leave I2S0 on the codecs, keep Pmod 1 for an arcade button):

| Signal | Pmod 2 | GPIO |
|---|---|---|
| BCLK | IO3 | 12 |
| LRCLK | IO1 | 13 |
| I2S TX data (to amp or DAC) | IO7 | 11 |
| I2S RX data (from digital mic) | IO5 | 10 |

Avoid for audio: Bluetooth headphones (BLE only), a USB headset on the dock (no USB-audio host stack, and the port is reserved for a camera), GPIO1 as an ADC input (it is the mute status), an INMP441 wired to the analog ES7210 inputs, and any always-on external mic.
