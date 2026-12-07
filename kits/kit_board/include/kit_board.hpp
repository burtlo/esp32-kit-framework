#pragma once

#include "esp_codec_dev.h"
#include "esp_err.h"
#include "lvgl.h"

/*
 * The one seam between app code and the board hardware.
 *
 * Exactly one board_<name>.cpp is compiled in, picked by the build target.
 * App code includes this header and never a BSP header. When a kit lacks a
 * part, caps() says so; callers branch on that instead of calling stubs that
 * pretend the part exists.
 */

namespace kit_board
{

struct Capabilities {
    const char *name;
    int32_t displayWidth; /* landscape pixels, after any rotation */
    int32_t displayHeight;
    bool hardwareButtons; /* main, boot/config and mute keys */
    bool muteLatch;       /* a physical switch that holds mute across boot */
    bool sdCard;
    bool accelerometer;
};

const Capabilities &caps();

/* Powers the Wi-Fi radio before esp_wifi_init. On-chip radios have nothing to do. */
esp_err_t radio_power_on();

/* Display, touch and LVGL port. lvglTaskStack is the LVGL task's stack in bytes.
 * drawLines is the BOX-3 draw buffer height in lines (internal DMA RAM, 640 bytes
 * a line, per buffer); 0 keeps the board default of 16. doubleBuffer gives the
 * BOX-3 two such buffers, so LVGL draws one while the other is sent. Tab5 ignores
 * both. */
lv_display_t *display_start(unsigned lvglTaskStack, unsigned drawLines = 0, bool doubleBuffer = false);
lv_indev_t *touch_input();
bool display_lock(int timeoutMs);
void display_unlock();
/* On turns the backlight on at the last brightness_set() value (100 until one is set). */
void backlight_on();
void backlight_off();
esp_err_t brightness_set(int percent);

/* Turns the drawn screen half a turn, for a kit held the other way up.
 * Touch follows. Call with the display lock held. No-op where the screen is fixed. */
void display_upside_down(bool upsideDown);

/* Gravity in g, in the frame of the screen as drawn the normal way up:
 * +x toward its right edge, +y toward its bottom edge, +z out of the glass.
 * Only when caps().accelerometer; otherwise ESP_ERR_NOT_SUPPORTED. */
esp_err_t accelerometer_start();
esp_err_t accelerometer_read(float &x, float &y, float &z);

/* Removable storage for recordings. */
esp_err_t sd_mount();
/* Unmounts and frees the card. Files still open on it become invalid. */
esp_err_t sd_unmount();
/* Asks the mounted card for its status (CMD13). False when it does not answer. */
bool sd_present();
const char *sd_mount_point();

/* Audio codecs. Callers keep the handle; each call creates a new codec device. */
esp_codec_dev_handle_t microphone();
esp_codec_dev_handle_t speaker();

} /* namespace kit_board */
