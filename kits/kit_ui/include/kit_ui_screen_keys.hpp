#pragma once

#include "lvgl.h"

namespace kit_ui
{

/* On-screen RED and BOOT for a kit without keys (Tab5). Screens place them:
 * split-pane headers carry both at the right; the sketch screen carries Send
 * and Back left of the canvas. A press goes to the host's pressRed / pressBoot (kit_ui_view_kit.hpp), so the
 * runtime treats it like the physical key. */

/* Sizes on the grid. RED and Back meet the 44 px touch minimum. */
struct ScreenKeys {
    static constexpr int32_t kGap = 6;
    static constexpr int32_t kRedSize = 44;
    static constexpr int32_t kBackWidth = 52;
};

/* Round red key, diameter display pixels. Fires on touch down, like the key. */
lv_obj_t *createRedKey(lv_obj_t *parent, int32_t diameter);

/* Red rounded button labelled Send: RED where it finishes and sends (sketch).
 * Fires on touch down, like the key. */
lv_obj_t *createSendKey(lv_obj_t *parent, int32_t width, int32_t height);

/* Button standing in for BOOT, labelled with what BOOT does on that screen
 * (nullptr: Back). Fires on click. */
lv_obj_t *createBackKey(lv_obj_t *parent, int32_t width, int32_t height, const char *text = nullptr);

} // namespace kit_ui
