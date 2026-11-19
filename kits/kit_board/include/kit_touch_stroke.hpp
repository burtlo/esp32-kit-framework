#pragma once

#include <stdint.h>

#include "lvgl.h"

namespace kit_board
{

/* Touch strokes sampled apart from LVGL.
 *
 * The LVGL task reads the touch controller only between frames. On a busy screen (the
 * mood wave draws at about 15 fps, with stalls of a second) a swipe reaches LVGL as one
 * or two points, so a swipe can look like a tap. touch_stroke_start() moves the reading
 * to a small task that polls the controller every tick (10 ms) and keeps the whole of
 * the current stroke; LVGL then reads the latest point from it, as before. Code that
 * needs the finger's real path asks for the stroke. */
struct TouchStroke {
    uint32_t id = 0;   // Rises by one for each new finger-down.
    bool down = false; // The finger is still on the glass.
    int32_t downX = 0; // Where it went down, in screen pixels.
    int32_t downY = 0;
    int32_t lastX = 0; // Where it is, or where it lifted.
    int32_t lastY = 0;
    int32_t widestDx = 0; // The largest signed x travel from downX during the stroke.
    uint32_t samples = 0; // Controller readings with the finger down.
    uint32_t downMs = 0;  // lv_tick_get() at finger-down and at lift (or now, while down).
    uint32_t upMs = 0;
};

/* Takes over reading for this pointer. False when it is already running or a task could not start. */
bool touch_stroke_start(lv_indev_t *input);

/* The latest stroke, x already turned for an upside-down screen. False before touch_stroke_start.
 * The sampler runs ahead of LVGL, so by the time LVGL reports a press, a quick lift and new
 * finger-down may already have started a newer stroke. Callers keep the id they saw at the
 * press and use a stroke only when its id still matches. */
bool touch_stroke(TouchStroke *out);

} /* namespace kit_board */
