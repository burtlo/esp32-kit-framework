#pragma once

#include "lvgl.h"

/*
 * Depth without LVGL shadows. Each effect is one or two plain filled rows drawn
 * in the widget's own DRAW_MAIN pass: no blur, radius mask, style entry, extra
 * widget or buffer. The widgets are small LVGL classes derived from lv_obj and
 * lv_button, so the drawing costs no heap per object (an event callback would
 * allocate on the 32 KB LVGL heap for the life of every widget). They inherit
 * the default theme's styling, so they look like their base until drawn over.
 * Colors come from the depth tokens of the theme active when the widget is
 * created, which the widget keeps in its user data (leave it unset).
 */

namespace kit_ui
{

// The header slot of a split pane: a rim along its bottom edge.
lv_obj_t *createHeaderSlot(lv_obj_t *parent);
// The body slot of a split pane: the shade the header casts along its top.
lv_obj_t *createBodySlot(lv_obj_t *parent);
// A button with a highlight along its top and a shade along its bottom, swapped
// while pressed so it sinks. Circles and tiny buttons are left plain.
lv_obj_t *createRaisedButton(lv_obj_t *parent);

} // namespace kit_ui
