#pragma once
/*
 * What a lab's sim/ folder provides to the simulator (tools/sim).
 *
 * The simulator makes an off-screen LVGL display of the kit's size, then calls
 * lab_sim_scene(0, screen), lab_sim_scene(1, screen), ... until it returns NULL.
 * Each call puts the screen into one state and returns its name; the simulator
 * then lets time pass (settle_ms) and saves the screen as <name>.png.
 *
 * Time is simulated: lab_sim_now_us() is what esp_timer_get_time() returns, and it
 * only moves when the simulator advances it, so every run draws the same pixels.
 */
#include <stdint.h>

#include "lvgl.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    const char *name;   /* file name, without .png; NULL when there are no more scenes */
    uint32_t settle_ms; /* simulated time to run LVGL timers before the shot */
} lab_sim_shot_t;

lab_sim_shot_t lab_sim_scene(int index, lv_obj_t *screen);

/* Simulated microseconds since start. */
int64_t lab_sim_now_us(void);

#ifdef __cplusplus
}
#endif
