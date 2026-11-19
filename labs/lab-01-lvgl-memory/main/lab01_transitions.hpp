#pragma once

#include "kit_ui_view_controller.hpp"

#include <cstdint>
#include <memory>

/*
 * Candidate transitions the 32 KB pool could not hold, to measure what they cost on the
 * BOX-3 once LVGL has room (see README.md).
 *
 *   cross_fade   the old screen's snapshot fades out over the new screen (full screen)
 *   card_zoom    the centred card grows and fades as a group (a transform layer), then
 *                the next screen is shown
 *   card_fly     the centred card's snapshot flies and shrinks to a corner of the next
 *                screen (a shared element; an image scale, no layer)
 *
 * Each has a start (with the display lock held) and a finish called after durationMs,
 * also with the lock held. Snapshots live in PSRAM, as the UI kit's do.
 */
namespace lab01
{

constexpr uint32_t kFadeMs = 400;
constexpr uint32_t kZoomMs = 350;
constexpr uint32_t kFlyMs = 450;

bool cross_fade_start(kit_ui::RootViewController &root, std::unique_ptr<kit_ui::ViewController> next);
bool card_zoom_start(lv_obj_t *card);
bool card_fly_start(kit_ui::RootViewController &root, lv_obj_t *card, std::unique_ptr<kit_ui::ViewController> next);

/* Ends whichever transition is running: removes overlays and frees snapshots. */
void transition_finish();

} /* namespace lab01 */
