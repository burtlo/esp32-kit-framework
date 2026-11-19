/*
 * APP_TITLE: a new project on esp32-kit-framework.
 *
 * Boots to one screen on the BOX-3 or the Tab5 through the kits:
 *   kit_board  display, touch and the LVGL task (the only code that knows the hardware)
 *   kit_ui     a root view controller that owns the screen shown, and the screen itself
 *   kit_probe  screenshots over USB serial and memory lines, each behind a setting that is
 *              off by default (menuconfig: App > Diagnostics); kit shot and the memory report read them
 *
 * Replace HomeViewController with the app's screens.
 */
#include "home_screen.hpp"
#include "kit_board.hpp"
#include "kit_mem.hpp"
#include "kit_shot.hpp"
#include "kit_ui_layout.hpp"
#include "kit_ui_view_controller.hpp"

#include <memory>

#include "esp_log.h"
#include "sdkconfig.h"

#ifndef APP_SOURCE_COMMIT
#define APP_SOURCE_COMMIT "-"
#endif

namespace
{
const char *kTag = "app";
kit_ui::RootViewController *s_root = nullptr;

/* BOX-3: two 40-line draw buffers in internal DMA RAM (see docs/lessons/box3-display.md).
 * The Tab5 ignores these and uses its own MIPI-DSI buffers. */
constexpr unsigned kLvglTaskStack = 12288;
constexpr unsigned kDrawLines = 40;
constexpr bool kDoubleBuffer = true;
} // namespace

extern "C" void app_main(void)
{
    if (kit_board::display_start(kLvglTaskStack, kDrawLines, kDoubleBuffer) == nullptr) {
        ESP_LOGE(kTag, "Unable to start the display");
        return;
    }
    kit_board::backlight_on();
#if CONFIG_APP_SCREENSHOT
    kit_shot::Config shots;
    shots.buildId = APP_SOURCE_COMMIT;
    kit_shot::start(shots);
#endif
    if (!kit_board::display_lock(5000))
        return;
    /* Screens are designed on the 320 x 240 grid; the layout scales them to this display. */
    const auto &caps = kit_board::caps();
    kit_ui_layout::configure(caps.displayWidth, caps.displayHeight, caps.hardwareButtons);
    s_root = new kit_ui::RootViewController(lv_screen_active());
    (void)s_root->replace(std::unique_ptr<kit_ui::ViewController>(new HomeViewController()), false);
#if CONFIG_APP_MEM_PROBE
    kit_mem::sample(kTag, "home", 0, true); /* the LVGL pool is read on the LVGL task or under the lock */
#endif
    kit_board::display_unlock();
    ESP_LOGI(kTag, "APP_READY build=%s board=%s", APP_SOURCE_COMMIT, caps.name);
}
