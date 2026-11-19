#pragma once

/*
 * Screenshots over the USB serial console, shared by the app and labs.
 *
 * The host sends the line "KIT_SHOT". The kit snapshots the active screen and
 * answers, each on its own line:
 *   KIT_SHOT INFO seq=<n> controller=<name> label=<label> board=<board> build=<id> uptime_ms=<ms>
 *   KIT_SHOT BEGIN <width> <height> RGB565RLE <coded bytes> <crc32 hex>
 *     (runs of [count 1..255][pixel low][pixel high]; the CRC covers the
 *     decoded packed RGB565 bytes)
 *   KIT_SHOT <seq> <base64 of up to 765 bytes>   (repeated, seq from 0)
 *   KIT_SHOT END
 * or "KIT_SHOT FAIL <reason>". Log lines from other tasks can fall between
 * frame lines; the host keeps only lines that start with KIT_SHOT.
 * kitfw/shot.py turns the answer into a PNG.
 *
 * Needs LV_USE_SNAPSHOT in the project's sdkconfig.
 */

namespace kit_shot
{

struct Config {
    const char *buildId = "-"; /* shown in KIT_SHOT INFO */
    /* Frames a tour can hold before they are sent. 0 turns tours off.
     * Each held frame is a full screen in PSRAM (about 1.8 MB on the Tab5). */
    unsigned tourQueue = 0;
};

/* Installs the USB serial driver and starts the listener. Call once. */
void start(const Config &config);

/* Names the active controller for KIT_SHOT INFO. Called on the LVGL task. */
void set_describer(const char *(*describe)());

/* Other lines the host sends (up to 31 characters) go to handler, on the
 * listener task. Keep it short; it must not block. */
void set_command_handler(void (*handler)(const char *line));

/* Captures the active screen at once (call on the LVGL task) and queues it to
 * be sent, tagged with label and controller. False when tours are off, the
 * queue is full, or the capture failed; the caller retries. */
bool tour_request(const char *label, const char *controller);

/* Waits until every queued tour frame has been sent. False on timeout. */
bool wait_sent(int timeoutMs);

} /* namespace kit_shot */
