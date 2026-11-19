# Widget callbacks cost heap

**Rule:** every `lv_obj_add_event_cb` allocates on the LVGL heap for the life of the widget. For custom drawing or handling on many widgets, derive an LVGL class with its own event callback (free per object), or put one handler on the parent and hit-test.

## What happened

Adding one event callback per split-pane slot was enough to make LVGL fail a corner-mask allocation and crash in a test that ran near the 32 KB pool's limit. Separately, a card row that had 4 to 5 callbacks per card moved to 4 on the row; per card it went from 5 callbacks to 1.

## How to apply

- `kit_ui_depth.cpp` shows the pattern (`derive()`): copy `lv_obj_class` or `lv_button_class` and give the copy its own `event_cb`. Hand-drawn fills must apply `layer->opa` and `layer->recolor` themselves.
- Kit helpers add no per-widget callbacks unless their name says so; each kit's `CHANGELOG.md` records what a change costs.
- Measure with `lv_mem_monitor` (or a `KIT_MEM` line) at the same point before and after.
