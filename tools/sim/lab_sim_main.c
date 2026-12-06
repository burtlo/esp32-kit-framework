/*
 * Lab simulator: runs a lab's screen code on an off-screen LVGL display and writes
 * each scene as raw RGB565 (little-endian), which tools/kitfw/sim.py turns into PNGs.
 *
 *   lab_sim <out dir> [width height]      default 320 x 240, the BOX-3
 *
 * Prints one line per scene: SIM_SHOT name=<name> file=<path> width=<w> height=<h> hash=<fnv1a>
 * pool_used=<bytes> pool_biggest=<bytes> pool_frag=<pct>. The hash is of the frame's pixels, so a
 * scene that draws differently from a saved run shows up without comparing pictures; the pool
 * numbers are LVGL's own heap (a project can cap it at its board's size, see lv_conf.h).
 */
#include "lab_sim.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int64_t s_now_us;
static uint16_t *s_frame;

int64_t lab_sim_now_us(void)
{
    return s_now_us;
}

static uint32_t tick(void)
{
    return (uint32_t)(s_now_us / 1000);
}

/* FNV-1a over the frame: stable across runs because time is simulated. */
static uint32_t frame_hash(const uint8_t *bytes, size_t count)
{
    uint32_t hash = 2166136261u;
    for (size_t i = 0; i < count; ++i)
        hash = (hash ^ bytes[i]) * 16777619u;
    return hash;
}

/* The draw buffer is the whole frame, so a flush has nothing to copy. */
static void flush(lv_display_t *display, const lv_area_t *area, uint8_t *pixels)
{
    (void)area;
    (void)pixels;
    lv_display_flush_ready(display);
}

/* Runs LVGL timers over ms of simulated time, in 5 ms steps. */
static void advance(uint32_t ms)
{
    for (uint32_t t = 0; t < ms; t += 5) {
        s_now_us += 5000;
        lv_timer_handler();
    }
}

int main(int argc, char **argv)
{
    if (argc < 2) {
        fprintf(stderr, "usage: lab_sim <out dir> [width height]\n");
        return 2;
    }
    const char *out = argv[1];
    const int32_t width = argc >= 4 ? atoi(argv[2]) : 320;
    const int32_t height = argc >= 4 ? atoi(argv[3]) : 240;

    lv_init();
    lv_tick_set_cb(tick);
    lv_display_t *display = lv_display_create(width, height);
    const size_t bytes = (size_t)width * (size_t)height * 2;
    s_frame = calloc(1, bytes);
    if (!display || !s_frame)
        return 1;
    lv_display_set_color_format(display, LV_COLOR_FORMAT_RGB565);
    lv_display_set_buffers(display, s_frame, NULL, (uint32_t)bytes, LV_DISPLAY_RENDER_MODE_FULL);
    lv_display_set_flush_cb(display, flush);

    for (int index = 0;; ++index) {
        lab_sim_shot_t shot = lab_sim_scene(index, lv_screen_active());
        if (!shot.name)
            break;
        advance(shot.settle_ms);
        lv_obj_invalidate(lv_screen_active());
        lv_refr_now(display);
        char path[512];
        snprintf(path, sizeof(path), "%s/%s.rgb565", out, shot.name);
        FILE *file = fopen(path, "wb");
        if (!file || fwrite(s_frame, 1, bytes, file) != bytes) {
            fprintf(stderr, "SIM_FAILED name=%s write=%s\n", shot.name, path);
            return 1;
        }
        fclose(file);
        lv_mem_monitor_t pool;
        lv_mem_monitor(&pool);
        printf("SIM_SHOT name=%s file=%s width=%ld height=%ld hash=%08lx pool_used=%lu pool_biggest=%lu pool_frag=%u\n",
               shot.name, path, (long)width, (long)height, (unsigned long)frame_hash((const uint8_t *)s_frame, bytes),
               (unsigned long)(pool.total_size - pool.free_size), (unsigned long)pool.free_biggest_size,
               (unsigned)pool.frag_pct);
    }
    return 0;
}
