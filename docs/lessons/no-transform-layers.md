# No transform layers

**Rule:** do not scale or rotate widgets (`transform_scale`, `transform_rotation`), and do not give a container partial opacity, on a screen near the LVGL pool's edge. Animate with `translate_x`/`translate_y`, position, outline and colour.

## What happened

Those styles make LVGL render the widget into an offscreen layer first. For a 56 x 56 dial that layer was about 12.5 KB, with about 12.4 KB free in the pool. The allocation failed, and LVGL wrote through the null pointer anyway: `Guru Meditation StoreProhibited` in `lv_draw_sw_layer` / `transform_argb8888`. It happened on a board in normal use, at the moment a message landed. The host tests passed because the host pool was bigger.

LAB-01 later hit the same failure from image scaling: `StoreProhibited` in `lv_draw_sw_transform` with 17.7 KB free in one block. Scaling an image needs scratch memory from the pool, and a failed allocation is not checked.

## How to apply

- `tests/test_kits.py` fails if a kit sets a transform style.
- Image scaling on `lv_image` is allowed but costs pool memory while it draws; leave headroom or move LVGL to PSRAM (see [LVGL memory placement](lvgl-memory-placement.md)).
- When a board reboots mid-run, search the serial log for `Guru Meditation` and decode the backtrace with `xtensa-esp32s3-elf-addr2line` against the build's `.elf`.
- Test animations on a board, not only on the host.
