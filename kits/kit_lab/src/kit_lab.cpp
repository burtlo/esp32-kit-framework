#include "kit_lab.hpp"

#include "kit_board.hpp"
#include "kit_mem.hpp"
#include "kit_shot.hpp"

#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include <atomic>
#include <cstring>

/* Status lines go through ESP_LOG, not printf: while a screenshot streams,
 * log lines are held back so they never land inside a frame line. */

namespace kit_lab
{

namespace
{

const char *kTag = "kit_lab";
const char *s_lab = "lab";
bool s_screenshots = false;
std::atomic<bool> s_walk{false};

void on_command(const char *line)
{
    if (std::strcmp(line, "LAB_WALK") == 0)
        s_walk.store(true);
}

/* The app's screens are designed on a 320x240 grid and drawn x3 on the Tab5;
 * its buttons are 44 grid pixels tall. */
constexpr int32_t kGridTouch = 44;

int32_t grid_scale()
{
    return kit_board::caps().displayWidth >= 960 ? 3 : 1;
}

} /* namespace */

lv_display_t *start(const Options &options)
{
    s_lab = options.lab ? options.lab : "lab";
    lv_display_t *display = kit_board::display_start(options.lvglTaskStack, options.drawLines, options.doubleBuffer);
    if (display == nullptr) {
        ESP_LOGE(kTag, "LAB_FAILED lab=%s stage=display", s_lab);
        return nullptr;
    }
    kit_board::backlight_on();
    kit_shot::Config shots;
    shots.buildId = options.buildId;
    shots.tourQueue = options.screenshotQueue;
    kit_shot::start(shots);
    s_screenshots = options.screenshotQueue > 0;
    kit_shot::set_command_handler(on_command);
    const kit_board::Capabilities &caps = kit_board::caps();
    ESP_LOGI(kTag, "LAB_READY lab=%s build=%s board=%s width=%ld height=%ld", s_lab, options.buildId, caps.name,
             (long)caps.displayWidth, (long)caps.displayHeight);
    return display;
}

bool lock(int timeoutMs)
{
    return kit_board::display_lock(timeoutMs);
}

void unlock()
{
    kit_board::display_unlock();
}

void checkpoint(const char *name)
{
    /* Earlier screenshots finish sending first: their buffers stay out of the
     * memory sample, and log lines held during a frame are cut at 240
     * characters, which would clip the KIT_MEM line. */
    if (s_screenshots)
        kit_shot::wait_sent(30000);
    /* Two frames' time for LVGL to draw what the lab just changed. */
    vTaskDelay(pdMS_TO_TICKS(100));
    if (!lock(5000)) {
        ESP_LOGE(kTag, "LAB_FAILED lab=%s stage=checkpoint name=%s", s_lab, name);
        return;
    }
    lv_refr_now(nullptr);
    kit_mem::sample("lab_mem", name, 0, true);
    bool queued = !s_screenshots;
    for (int attempt = 0; !queued && attempt < 600; ++attempt) {
        queued = kit_shot::tour_request(name, s_lab);
        if (!queued) {
            /* The queue is full: let earlier frames go out, then try again. */
            unlock();
            vTaskDelay(pdMS_TO_TICKS(50));
            if (!lock(5000))
                return;
        }
    }
    unlock();
    ESP_LOGI(kTag, "LAB_CHECKPOINT name=%s%s", name, queued ? "" : " screenshot=missed");
}

bool wait_for_walk(int timeoutMs)
{
    ESP_LOGI(kTag, "LAB_IDLE lab=%s", s_lab);
    for (int waited = 0; !s_walk.load() && waited < timeoutMs; waited += 50)
        vTaskDelay(pdMS_TO_TICKS(50));
    if (!s_walk.load())
        return false;
    ESP_LOGI(kTag, "LAB_WALK started lab=%s", s_lab);
    return true;
}

void done()
{
    /* Sending the last queued frame can take a second or two on the Tab5. */
    if (s_screenshots)
        kit_shot::wait_sent(30000);
    ESP_LOGI(kTag, "LAB_DONE lab=%s", s_lab);
}

int32_t min_touch()
{
    return kGridTouch * grid_scale();
}

} /* namespace kit_lab */
