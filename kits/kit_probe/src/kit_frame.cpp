#include "kit_frame.hpp"

#include "esp_log.h"
#include "esp_timer.h"
#include "lvgl.h"
#include "src/display/lv_display_private.h"

namespace kit_frame
{
namespace
{

/* One slow frame, kept so a window can say which redraw cost the most.
 * Areas are LVGL's invalidated areas after joining, read at render start. */
struct Slow {
    uint32_t took_us = 0;
    uint32_t wait_us = 0;
    uint32_t layout_us = 0; // Refresh start to render start: layout and area joining.
    uint32_t at_ms = 0;     // Since the window opened.
    uint32_t pixels = 0;
    uint16_t flushes = 0;
    uint16_t areas = 0;
    lv_area_t box{};    // Bounding box of every area.
    lv_area_t big[2]{}; // The two largest areas.
};

constexpr int kSlowKept = 3;

/* One window of frames. A frame is one refresh that drew something:
 * render start to render ready, which includes the flushes. Wait is the
 * part of it the CPU spent waiting for the display link to take a chunk. */
struct Window {
    int64_t opened_us = 0;
    int64_t frame_start_us = 0;
    int64_t wait_start_us = 0;
    int64_t last_frame_start_us = 0;
    uint64_t frame_sum_us = 0;
    uint64_t wait_sum_us = 0;
    uint32_t frame_wait_us = 0;
    uint32_t frames = 0;
    uint32_t flushes = 0;
    uint32_t pixels = 0;
    uint32_t longest_us = 0;
    uint32_t longest_wait_us = 0;
    uint32_t longest_gap_us = 0; // Start to start, only between frames drawn in a row.
    uint32_t slow = 0;           // Frames over 33 ms, the LVGL refresh period.
    int64_t refr_start_us = 0;
    Slow now{};              // The frame being drawn.
    Slow worst[kSlowKept]{}; // Slowest first.
};

Window w;
lv_display_t *s_display = nullptr;
bool attached = false;

uint32_t area_size(const lv_area_t &a)
{
    return static_cast<uint32_t>(lv_area_get_width(&a) * lv_area_get_height(&a));
}

/* Reads the joined invalidated areas at render start. */
void capture_areas(Slow &f)
{
    if (s_display == nullptr)
        return;
    bool first = true;
    for (uint32_t i = 0; i < s_display->inv_p && i < LV_INV_BUF_SIZE; ++i) {
        if (s_display->inv_area_joined[i])
            continue;
        const lv_area_t &a = s_display->inv_areas[i];
        ++f.areas;
        if (first) {
            f.box = a;
            first = false;
        } else {
            f.box.x1 = LV_MIN(f.box.x1, a.x1);
            f.box.y1 = LV_MIN(f.box.y1, a.y1);
            f.box.x2 = LV_MAX(f.box.x2, a.x2);
            f.box.y2 = LV_MAX(f.box.y2, a.y2);
        }
        if (area_size(a) > area_size(f.big[0])) {
            f.big[1] = f.big[0];
            f.big[0] = a;
        } else if (area_size(a) > area_size(f.big[1])) {
            f.big[1] = a;
        }
    }
}

void keep_if_slow(const Slow &f)
{
    for (int i = 0; i < kSlowKept; ++i) {
        if (f.took_us > w.worst[i].took_us) {
            for (int j = kSlowKept - 1; j > i; --j)
                w.worst[j] = w.worst[j - 1];
            w.worst[i] = f;
            return;
        }
    }
}

/* Gaps longer than this are idle screens, not stutter. */
constexpr int64_t kMotionGapUs = 100000;
constexpr uint32_t kSlowFrameUs = 33000;

void on_event(lv_event_t *event)
{
    const int64_t now = esp_timer_get_time();
    switch (lv_event_get_code(event)) {
        case LV_EVENT_REFR_START:
            w.refr_start_us = now;
            break;
        case LV_EVENT_RENDER_START:
            if (w.last_frame_start_us != 0) {
                const int64_t gap = now - w.last_frame_start_us;
                if (gap < kMotionGapUs && gap > w.longest_gap_us)
                    w.longest_gap_us = static_cast<uint32_t>(gap);
            }
            w.frame_start_us = now;
            w.last_frame_start_us = now;
            w.frame_wait_us = 0;
            w.now = {};
            w.now.layout_us = w.refr_start_us ? static_cast<uint32_t>(now - w.refr_start_us) : 0;
            w.now.at_ms = static_cast<uint32_t>((now - w.opened_us) / 1000);
            capture_areas(w.now);
            break;
        case LV_EVENT_RENDER_READY:
            if (w.frame_start_us != 0) {
                const uint32_t took = static_cast<uint32_t>(now - w.frame_start_us);
                ++w.frames;
                w.frame_sum_us += took;
                if (took > w.longest_us) {
                    w.longest_us = took;
                    w.longest_wait_us = w.frame_wait_us;
                }
                if (took > kSlowFrameUs)
                    ++w.slow;
                w.now.took_us = took;
                w.now.wait_us = w.frame_wait_us;
                keep_if_slow(w.now);
                w.frame_start_us = 0;
            }
            break;
        case LV_EVENT_FLUSH_START: {
            ++w.flushes;
            ++w.now.flushes;
            const auto *area = static_cast<const lv_area_t *>(lv_event_get_param(event));
            if (area) {
                w.pixels += area_size(*area);
                w.now.pixels += area_size(*area);
            }
            break;
        }
        case LV_EVENT_FLUSH_WAIT_START:
            w.wait_start_us = now;
            break;
        case LV_EVENT_FLUSH_WAIT_FINISH:
            if (w.wait_start_us != 0) {
                const uint32_t waited = static_cast<uint32_t>(now - w.wait_start_us);
                w.wait_sum_us += waited;
                w.frame_wait_us += waited;
                w.wait_start_us = 0;
            }
            break;
        default:
            break;
    }
}

} // namespace

void attach(lv_display_t *display)
{
    if (display == nullptr || attached)
        return;
    lv_display_add_event_cb(display, on_event, LV_EVENT_ALL, nullptr);
    s_display = display;
    attached = true;
    w = {};
    w.opened_us = esp_timer_get_time();
}

void mark(const char *label, int32_t cycle, const char *tag)
{
    if (!attached)
        return;
    const int64_t now = esp_timer_get_time();
    const uint32_t window_ms = static_cast<uint32_t>((now - w.opened_us) / 1000);
    const uint32_t avg_us = w.frames ? static_cast<uint32_t>(w.frame_sum_us / w.frames) : 0;
    const uint32_t wait_avg_us = w.frames ? static_cast<uint32_t>(w.wait_sum_us / w.frames) : 0;
    ESP_LOGI(tag ? tag : "kit_frame",
             "KIT_FRAME mark=%s cycle=%ld window_ms=%lu frames=%lu slow=%lu frame_avg_us=%lu frame_max_us=%lu "
             "frame_max_wait_us=%lu wait_avg_us=%lu gap_max_us=%lu flushes=%lu pixels=%lu",
             label, static_cast<long>(cycle), static_cast<unsigned long>(window_ms),
             static_cast<unsigned long>(w.frames), static_cast<unsigned long>(w.slow),
             static_cast<unsigned long>(avg_us), static_cast<unsigned long>(w.longest_us),
             static_cast<unsigned long>(w.longest_wait_us), static_cast<unsigned long>(wait_avg_us),
             static_cast<unsigned long>(w.longest_gap_us), static_cast<unsigned long>(w.flushes),
             static_cast<unsigned long>(w.pixels));
    /* The slowest frames of the window, only those over the refresh period. */
    for (int i = 0; i < kSlowKept; ++i) {
        const Slow &f = w.worst[i];
        if (f.took_us <= kSlowFrameUs)
            break;
        ESP_LOGI(tag ? tag : "kit_frame",
                 "KIT_FRAME_SLOW mark=%s cycle=%ld rank=%d frame_us=%lu wait_us=%lu layout_us=%lu at_ms=%lu "
                 "pixels=%lu flushes=%u areas=%u box=%ld,%ld,%ld,%ld big1=%ld,%ld,%ld,%ld big2=%ld,%ld,%ld,%ld",
                 label, static_cast<long>(cycle), i + 1, static_cast<unsigned long>(f.took_us),
                 static_cast<unsigned long>(f.wait_us), static_cast<unsigned long>(f.layout_us),
                 static_cast<unsigned long>(f.at_ms), static_cast<unsigned long>(f.pixels), f.flushes, f.areas,
                 static_cast<long>(f.box.x1), static_cast<long>(f.box.y1), static_cast<long>(f.box.x2),
                 static_cast<long>(f.box.y2), static_cast<long>(f.big[0].x1), static_cast<long>(f.big[0].y1),
                 static_cast<long>(f.big[0].x2), static_cast<long>(f.big[0].y2), static_cast<long>(f.big[1].x1),
                 static_cast<long>(f.big[1].y1), static_cast<long>(f.big[1].x2), static_cast<long>(f.big[1].y2));
    }
    w = {};
    w.opened_us = now;
}

} // namespace kit_frame
