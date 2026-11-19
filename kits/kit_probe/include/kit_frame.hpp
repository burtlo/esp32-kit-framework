#pragma once

#include <cstdint>

typedef struct _lv_display_t lv_display_t;

namespace kit_frame
{

/*
 * Frame timing between marks, shared by apps and labs. Apps turn it on behind
 * their own default-off setting.
 *
 * attach hooks the display's refresh events. mark logs one KIT_FRAME line for
 * the window since the last mark, plus KIT_FRAME_SLOW lines for its slowest
 * frames (over 33 ms), then starts a new window. kitfw/frame_report.py reads
 * them. A frame is render start to render ready, flushes included; wait is the
 * part spent blocked on the display link.
 *
 * Both run on the LVGL task, or with the display lock held. Nothing is hooked
 * until attach is called, so linking this costs no time.
 */
void attach(lv_display_t *display);

/* tag is the log tag; an app may pass its own. */
void mark(const char *label, int32_t cycle, const char *tag = "kit_frame");

} /* namespace kit_frame */
