#include "kit_touch_stroke.hpp"

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

namespace kit_board
{
namespace
{
lv_indev_t *s_input = nullptr;
lv_indev_read_cb_t s_controller_read = nullptr; // The port's own read: talks to the controller.
portMUX_TYPE s_lock = portMUX_INITIALIZER_UNLOCKED;
TouchStroke s_stroke;
lv_indev_data_t s_latest{};

void sampleTask(void *)
{
    for (;;) {
        lv_indev_data_t data{};
        s_controller_read(s_input, &data);
        const uint32_t now = lv_tick_get();
        portENTER_CRITICAL(&s_lock);
        const bool pressed = data.state == LV_INDEV_STATE_PRESSED;
        if (pressed) {
            if (!s_stroke.down) {
                s_stroke.id += 1;
                s_stroke.down = true;
                s_stroke.downX = s_stroke.lastX = data.point.x;
                s_stroke.downY = s_stroke.lastY = data.point.y;
                s_stroke.widestDx = 0;
                s_stroke.samples = 0;
                s_stroke.downMs = now;
            }
            s_stroke.lastX = data.point.x;
            s_stroke.lastY = data.point.y;
            const int32_t dx = data.point.x - s_stroke.downX;
            if ((dx < 0 ? -dx : dx) > (s_stroke.widestDx < 0 ? -s_stroke.widestDx : s_stroke.widestDx))
                s_stroke.widestDx = dx;
            s_stroke.samples += 1;
            s_stroke.upMs = now;
            s_latest.point = data.point;
        } else if (s_stroke.down) {
            s_stroke.down = false;
            s_stroke.upMs = now;
        }
        s_latest.state = data.state;
        portEXIT_CRITICAL(&s_lock);
        // Every tick (10 ms) while a finger is down; every third tick while the glass is
        // empty, which costs about a third as much and delays a finger-down by 30 ms at most.
        vTaskDelay(pressed ? 1 : 3);
    }
}

// LVGL's read: the latest sampled point, without touching the controller.
void cachedRead(lv_indev_t *, lv_indev_data_t *data)
{
    portENTER_CRITICAL(&s_lock);
    data->point = s_latest.point;
    data->state = s_latest.state;
    portEXIT_CRITICAL(&s_lock);
}
} // namespace

bool touch_stroke_start(lv_indev_t *input)
{
    if (!input || s_input)
        return false;
    lv_indev_read_cb_t original = lv_indev_get_read_cb(input);
    if (!original)
        return false;
    s_controller_read = original;
    s_input = input;
    // Above the LVGL task, so a long frame cannot hold the readings back. Each reading is
    // one short I2C transfer, so the task costs little.
    if (xTaskCreate(sampleTask, "touch_sample", 3072, nullptr, configMAX_PRIORITIES - 4, nullptr) != pdPASS) {
        s_input = nullptr;
        return false;
    }
    // LVGL polls the cached point on its own timer; the controller interrupt no longer drives reads.
    lv_indev_set_mode(input, LV_INDEV_MODE_TIMER);
    lv_indev_set_read_cb(input, cachedRead);
    return true;
}

bool touch_stroke(TouchStroke *out)
{
    if (!s_input || !out)
        return false;
    portENTER_CRITICAL(&s_lock);
    *out = s_stroke;
    portEXIT_CRITICAL(&s_lock);
    lv_display_t *display = lv_indev_get_display(s_input);
    if (display && lv_display_get_rotation(display) == LV_DISPLAY_ROTATION_180) {
        const int32_t w = lv_display_get_horizontal_resolution(display);
        out->downX = w - 1 - out->downX;
        out->lastX = w - 1 - out->lastX;
        out->widestDx = -out->widestDx;
    }
    return true;
}

} /* namespace kit_board */
