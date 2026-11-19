# BOX-3 display

**Rule:** keep the BOX-3 panel at 40 MHz SPI. Make frames faster with taller draw buffers and a bigger instruction cache, and judge every display change on the glass.

## Facts

- The panel is a 320 x 240 SPI LCD (see `docs/hardware/box3/display.md`). The ESP32-S3 can clock it at 40 or 80 MHz, nothing between.
- **80 MHz glitched on the glass** on two boards while every automated check passed (see [Check the glass](check-the-glass.md)). 40 MHz is the ceiling.
- About 85% of frame time is CPU drawing, not the SPI transfer. Faster drawing, not a faster link, is where the time is.
- Draw buffers live in internal DMA RAM. `kit_board::display_start(stack, drawLines, doubleBuffer)` sets them; the board package default is 16 lines.
- Family Link ran two 40-line buffers, then two 60-line buffers once LVGL moved to PSRAM (see [LVGL memory placement](lvgl-memory-placement.md)). Each 60-line buffer is 38.4 KB.
- A 32 KB instruction cache (`CONFIG_ESP32S3_INSTRUCTION_CACHE_32KB`) cut average frames from 14.0 to 9.2 ms on the app journey.
- Moving many small widgets can tear on this panel (corner flashes). A CPU-painted full-screen image avoided it in one experiment.

## How to apply

- The app template starts at two 40-line buffers and the default cache. Move to 60 lines and a 32 KB instruction cache once LVGL is out of internal RAM and you have measured the internal RAM you have left.
- `CONFIG_KIT_BOARD_PERF_DRAW_LINES` tries another buffer height for a perf run without changing the app's value.
