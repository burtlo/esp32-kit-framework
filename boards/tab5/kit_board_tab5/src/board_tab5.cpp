#include "kit_board.hpp"

#include "bsp/display.h"
#include "bmi270.h"
#include "sdmmc_cmd.h"
#include "bsp/m5stack_tab5.h"
#include "esp_heap_caps.h"
#include "esp_io_expander.h"
#include "esp_log.h"
#include "esp_lvgl_port.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

/*
 * M5Stack Tab5: ESP32-P4 with a 720x1280 MIPI-DSI panel shown in landscape,
 * an ESP32-C6 radio over SDIO (esp_hosted), ES8388/ES7210 audio, microSD.
 * No physical keys and no mute switch.
 *
 * esp_hosted starts the SDIO link from its own constructor. Keep the default
 * FreeRTOS idle and timer stacks: with 8448-byte stacks that early start leaves
 * no internal RAM for the timer task and boot asserts.
 */

namespace kit_board
{

namespace
{

const char *kTag = "board_tab5";

constexpr Capabilities kCaps = {
    .name = "tab5",
    .displayWidth = 1280,
    .displayHeight = 720,
    .hardwareButtons = false,
    .muteLatch = false,
    .sdCard = true,
    .accelerometer = true,
};

/* Landscape the normal way up is the portrait panel turned 90 degrees
 * counter-clockwise; upside down is the other quarter turn. */
constexpr lv_display_rotation_t kRotationUp = LV_DISPLAY_ROTATION_270;
constexpr lv_display_rotation_t kRotationDown = LV_DISPLAY_ROTATION_90;

bmi270_handle_t *s_imu = nullptr;

/*
 * The P4 heap includes 8 KB of TCM at 0x30100000 tagged MALLOC_CAP_INTERNAL,
 * but FreeRTOS rejects task stacks there (xPortcheckValidStackMem). esp_hosted
 * starts from a constructor, and depending on link layout a stack it or the
 * timer task asks for lands in TCM and boot asserts. Take the whole TCM block
 * first; nothing in this firmware wants TCM.
 */
void *s_tcm_hold = nullptr;
__attribute__((constructor(101))) void hold_tcm()
{
    const size_t free = heap_caps_get_largest_free_block(MALLOC_CAP_TCM);
    if (free > 0)
        s_tcm_hold = heap_caps_malloc(free, MALLOC_CAP_TCM);
}

} /* namespace */

const Capabilities &caps()
{
    return kCaps;
}

esp_err_t radio_power_on()
{
    esp_err_t err = bsp_feature_enable(BSP_FEATURE_WIFI, true);
    if (err != ESP_OK) {
        ESP_LOGE(kTag, "c6 power: %s", esp_err_to_name(err));
        return err;
    }
    /* Tab5 manual: expander 0x43 E1.P0 low selects the internal antenna.
     * BSP_FEATURE_WIFI only powers the C6 through expander 0x44. */
    esp_io_expander_handle_t expander = bsp_io_expander_init();
    if (expander == nullptr) {
        ESP_LOGE(kTag, "antenna: no io expander");
        return ESP_ERR_INVALID_STATE;
    }
    err = esp_io_expander_set_dir(expander, IO_EXPANDER_PIN_NUM_0, IO_EXPANDER_OUTPUT);
    if (err == ESP_OK)
        err = esp_io_expander_set_output_mode(expander, IO_EXPANDER_PIN_NUM_0, IO_EXPANDER_OUTPUT_MODE_PUSH_PULL);
    if (err == ESP_OK)
        err = esp_io_expander_set_level(expander, IO_EXPANDER_PIN_NUM_0, false);
    if (err != ESP_OK) {
        ESP_LOGE(kTag, "antenna: %s", esp_err_to_name(err));
        return err;
    }
    vTaskDelay(pdMS_TO_TICKS(100)); /* C6 boot after power-on */
    return ESP_OK;
}

lv_display_t *display_start(unsigned lvglTaskStack, unsigned drawLines, bool doubleBuffer)
{
    (void)drawLines; /* Tab5 keeps its own two 50-line buffers. */
    (void)doubleBuffer;
    bsp_display_cfg_t cfg = {
        .lvgl_port_cfg = ESP_LVGL_PORT_INIT_CONFIG(),
        .buffer_size = (uint32_t)BSP_LCD_H_RES * (uint32_t)CONFIG_BSP_LCD_DRAW_BUF_HEIGHT,
        .double_buffer = CONFIG_BSP_LCD_DRAW_BUF_DOUBLE,
        .flags = {
            .buff_dma = true,
            .buff_spiram = false,
            .sw_rotate = true,
        },
    };
    cfg.lvgl_port_cfg.task_stack = lvglTaskStack;
    lv_display_t *display = bsp_display_start_with_config(&cfg);
    if (display == nullptr)
        return nullptr;
    /* The panel is portrait 720x1280. Landscape on this unit is that
     * framebuffer turned 90 degrees counter-clockwise. */
    bsp_display_lock(0);
    bsp_display_rotate(display, kRotationUp);
    bsp_display_unlock();
    return display;
}

lv_indev_t *touch_input()
{
    return bsp_display_get_input_dev();
}

bool display_lock(int timeoutMs)
{
    return bsp_display_lock(timeoutMs);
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

void display_upside_down(bool upsideDown)
{
    lv_display_t *display = lv_display_get_default();
    const lv_display_rotation_t rotation = upsideDown ? kRotationDown : kRotationUp;
    if (display != nullptr && lv_display_get_rotation(display) != rotation)
        bsp_display_rotate(display, rotation);
}

esp_err_t accelerometer_start()
{
    if (s_imu != nullptr)
        return ESP_OK;
    i2c_master_bus_handle_t bus = bsp_i2c_get_handle();
    if (bus == nullptr)
        return ESP_ERR_INVALID_STATE;
    bmi270_driver_config_t driver = {};
    driver.addr = BMI270_I2C_ADDRESS_L;
    driver.interface = BMI270_USE_I2C;
    driver.i2c_bus = bus;
    /* A chip reset (flash, crash) can cut an I2C transfer short and leave the
     * BMI270 holding the bus; it keeps power, so only a full power-off cleared
     * it (tab-a, 2026-11-08). Resetting the bus clocks it free; then retry.
     * bmi270_create soft-resets the chip and cleans up after itself on failure. */
    constexpr int kAttempts = 3;
    esp_err_t err = ESP_FAIL;
    for (int attempt = 1; attempt <= kAttempts; ++attempt) {
        s_imu = nullptr;
        err = bmi270_create(&driver, &s_imu);
        if (err == ESP_OK)
            break;
        ESP_LOGW(kTag, "imu create attempt=%d: %s", attempt, esp_err_to_name(err));
        if (attempt < kAttempts) {
            const esp_err_t reset = i2c_master_bus_reset(bus);
            if (reset != ESP_OK)
                ESP_LOGW(kTag, "i2c bus reset: %s", esp_err_to_name(reset));
            vTaskDelay(pdMS_TO_TICKS(20));
        }
    }
    if (err != ESP_OK) {
        ESP_LOGE(kTag, "imu create: %s", esp_err_to_name(err));
        s_imu = nullptr;
        return err;
    }
    const bmi270_config_t config = {
        .acce_odr = BMI270_ACC_ODR_25_HZ,
        .acce_range = BMI270_ACC_RANGE_2_G,
        .gyro_odr = BMI270_GYR_ODR_25_HZ,
        .gyro_range = BMI270_GYR_RANGE_250_DPS,
    };
    err = bmi270_start(s_imu, &config);
    if (err != ESP_OK)
        ESP_LOGE(kTag, "imu start: %s", esp_err_to_name(err));
    return err;
}

esp_err_t accelerometer_read(float &x, float &y, float &z)
{
    if (s_imu == nullptr)
        return ESP_ERR_INVALID_STATE;
    float px = 0, py = 0, pz = 0; /* panel frame: portrait, as the chip is mounted */
    const esp_err_t err = bmi270_get_acce_data(s_imu, &px, &py, &pz);
    if (err != ESP_OK)
        return err;
    /* The chip reports the push against gravity (+1 g pointing up), and its
     * axes are the portrait panel's. Negate for gravity and turn into the
     * landscape frame. Checked on tab-a: camera edge up, USB-C on the right
     * reads y = +1. */
    x = py;
    y = -px;
    z = -pz;
    return ESP_OK;
}

esp_err_t sd_mount()
{
    const esp_err_t err = bsp_sdcard_mount();
    if (err != ESP_OK && bsp_sdcard_get_handle() == nullptr) {
        /* The Tab5 BSP takes the SD card's on-chip LDO channel before it
         * mounts and keeps it when the mount fails, so every later probe stops
         * at "can't acquire the channel" and a card inserted after boot never
         * mounts. bsp_sdcard_unmount() frees that channel; its own result is
         * ignored because there is no mounted card to unmount. */
        (void)bsp_sdcard_unmount();
    }
    return err;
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

} /* namespace kit_board */
