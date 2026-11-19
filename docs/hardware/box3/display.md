# BOX-3 display and controls

Labels as in the [platform reference](platform.md).

## Display and UI budget

| Item | Label | Detail |
|---|---|---|
| 320 × 240 | Specification | Short text and a count; not a phone UI |
| Panel | Specification | 2.4 in SPI LCD (ILI9341 in project docs; BSP also lists ST7789 on some units). A full RGB565 frame is 153,600 bytes |
| Always-lit LCD | Specification | Not e-ink. Dim the backlight when idle |
| Moving LVGL widgets | Observed | Can tear on this SPI panel (corner flashes, half-sprites). A CPU-painted full-screen framebuffer shown as one image avoided it. Family Link's LAB-18 compared both |
| LCD + I2S + Wi-Fi together | Observed | Contention is the usual risk. Keep animation off the audio path during a call |

## Controls

| Control | Label | Detail |
|---|---|---|
| Top **mute** latch | Observed | A latch, not a momentary key. It drives GPIO1 (`BSP_MUTE_STATUS`) and analog-mutes the onboard mics while latched down, so using it as push-to-talk records silence |
| **Red circle** | Observed | The usable push-to-talk control: hold to record |
| Small mute key | Specification | Hard to hit without looking. A Pmod arcade button on the dock is the fallback |
| PIN entry | Specification | Touch digits only; no physical keypad |
| Touch controller | Specification | Capacitive GT911 (BSP also lists TT21100 on some BOX family boards) |
