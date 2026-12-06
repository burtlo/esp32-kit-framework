#include "kit_board.hpp"

#include "bsp/esp-box-3.h"
#include "esp_lvgl_port.h"
#include "kit_touch_stroke.hpp"
#include "sdmmc_cmd.h"
#include "sdkconfig.h"

/* ESP32-S3-BOX-3: 320x240 SPI panel, three keys with a mute latch, microSD. */

/* Default draw buffer height in lines, for callers that pass 0 (the labs).
 * An app passes its own height. */
#define DEFAULT_LCD_DRAW_LINES 16
/* Perf runs only: try another height without changing the app value. */
#ifndef CONFIG_KIT_BOARD_PERF_DRAW_LINES
#define CONFIG_KIT_BOARD_PERF_DRAW_LINES 0
#endif

namespace kit_board
{

namespace
{

constexpr Capabilities kCaps = {
    .name = "box3",
    .displayWidth = BSP_LCD_H_RES,
    .displayHeight = BSP_LCD_V_RES,
    .hardwareButtons = true,
    .muteLatch = true,
    .sdCard = true,
    .accelerometer = false,
};

} /* namespace */

const Capabilities &caps()
{
    return kCaps;
}

esp_err_t radio_power_on()
{
    return ESP_OK; /* the S3 radio is on-chip */
}

lv_display_t *display_start(unsigned lvglTaskStack, unsigned drawLines, bool doubleBuffer)
{
    bsp_display_cfg_t cfg = {
        .lvgl_port_cfg = ESP_LVGL_PORT_INIT_CONFIG(),
        /* A perf-run height (CONFIG_KIT_BOARD_PERF_DRAW_LINES) is one buffer, as
         * those runs measure it; otherwise the caller's height and buffer count. */
        .buffer_size = (uint32_t)BSP_LCD_H_RES * (CONFIG_KIT_BOARD_PERF_DRAW_LINES > 0 ? CONFIG_KIT_BOARD_PERF_DRAW_LINES
                                                                                           : (drawLines ? drawLines : DEFAULT_LCD_DRAW_LINES)),
        .double_buffer = CONFIG_KIT_BOARD_PERF_DRAW_LINES > 0 ? false : doubleBuffer,
        .flags = {
            /* Keep the draw buffer in internal DMA memory. A PSRAM buffer can
             * leave the flush-done interrupt unfinished, and the UI task then
             * spins until touch stops working. */
            .buff_dma = true,
            .buff_spiram = false,
        },
    };
    cfg.lvgl_port_cfg.task_stack = lvglTaskStack;
    lv_display_t *display = bsp_display_start_with_config(&cfg);
    // Touch is read every 10 ms by its own task, not only between LVGL frames (touch_stroke.hpp).
    if (display && bsp_display_lock(0)) {
        (void)touch_stroke_start(bsp_display_get_input_dev());
        bsp_display_unlock();
    }
    return display;
}

lv_indev_t *touch_input()
{
    return bsp_display_get_input_dev();
}

bool display_lock(int timeoutMs)
{
    return bsp_display_lock(timeoutMs) != 0;
}

void display_unlock()
{
    bsp_display_unlock();
}

// The BSP's backlight_on() sets 100 %, which undid any brightness_set() made before it
// (boards ran at full brightness while logging 80). On restores the last brightness instead.
static int s_brightness = 100;

void backlight_on()
{
    (void)bsp_display_brightness_set(s_brightness);
}

void backlight_off()
{
    (void)bsp_display_backlight_off();
}

esp_err_t brightness_set(int percent)
{
    s_brightness = percent < 0 ? 0 : (percent > 100 ? 100 : percent);
    return bsp_display_brightness_set(s_brightness);
}

esp_err_t sd_mount()
{
    return bsp_sdcard_mount();
}

esp_err_t sd_unmount()
{
    return bsp_sdcard_unmount();
}

bool sd_present()
{
    sdmmc_card_t *card = bsp_sdcard_get_handle();
    return card != nullptr && sdmmc_get_status(card) == ESP_OK;
}

const char *sd_mount_point()
{
    return BSP_SD_MOUNT_POINT;
}

esp_codec_dev_handle_t microphone()
{
    return bsp_audio_codec_microphone_init();
}

esp_codec_dev_handle_t speaker()
{
    return bsp_audio_codec_speaker_init();
}

void display_upside_down(bool)
{
}

esp_err_t accelerometer_start()
{
    return ESP_ERR_NOT_SUPPORTED;
}

esp_err_t accelerometer_read(float &, float &, float &)
{
    return ESP_ERR_NOT_SUPPORTED;
}

} /* namespace kit_board */
