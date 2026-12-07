#include "kit_shot.hpp"
#include "kit_shot_codec.hpp"

#include "kit_board.hpp"
#include "driver/usb_serial_jtag.h"
#include "driver/usb_serial_jtag_vfs.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_rom_crc.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "lvgl.h"
#include "esp_timer.h"

#include <cstdio>
#include <cstdarg>
#include <cstring>

namespace kit_shot
{

namespace
{

const char *kTag = "screenshot";
constexpr int kLockMs = 2000;
using kit_shot_codec::kChunk;

const char *(*s_describe)() = nullptr;
void (*s_on_command)(const char *) = nullptr;
unsigned s_sequence = 0;
const char *s_build_id = "-";

/* While a frame streams, other tasks keep running (a tour moves on as soon as
 * the pixels are captured), and a log line printed mid-frame would land inside
 * a frame line. Logs are held here and printed after KIT_SHOT END. */
vprintf_like_t s_log_previous = nullptr;
volatile bool s_holding = false;
char s_held[4096];
size_t s_held_length = 0;
unsigned s_held_dropped = 0;
portMUX_TYPE s_held_lock = portMUX_INITIALIZER_UNLOCKED;

int held_vprintf(const char *format, va_list args)
{
    if (!s_holding)
        return s_log_previous ? s_log_previous(format, args) : std::vprintf(format, args);
    char text[240]; /* Callers include tasks with small stacks; longer lines are cut. */
    int length = std::vsnprintf(text, sizeof(text), format, args);
    if (length <= 0)
        return length;
    size_t count = static_cast<size_t>(length) < sizeof(text) ? length : sizeof(text) - 1;
    if (static_cast<size_t>(length) >= sizeof(text))
        text[count - 1] = '\n'; /* A cut line keeps its end, so the next one does not join it. */
    portENTER_CRITICAL(&s_held_lock);
    if (s_held_length + count <= sizeof(s_held)) {
        std::memcpy(s_held + s_held_length, text, count);
        s_held_length += count;
    } else {
        ++s_held_dropped;
    }
    portEXIT_CRITICAL(&s_held_lock);
    return length;
}

void hold_logs(bool hold)
{
    if (hold) {
        s_held_length = 0;
        s_held_dropped = 0;
        s_log_previous = esp_log_set_vprintf(held_vprintf);
        s_holding = true;
        return;
    }
    s_holding = false;
    esp_log_set_vprintf(s_log_previous);
    std::fwrite(s_held, 1, s_held_length, stdout);
    if (s_held_dropped)
        std::printf("W screenshot: %u log lines dropped while a frame was sent\n", s_held_dropped);
    std::fflush(stdout);
}

constexpr int kStallMs = 3000;

/* Puts one whole line in the USB serial driver's TX ring, waiting up to kStallMs
 * for room. The driver takes a line all or nothing, so a line is never cut.
 * False when it did not fit in time (nobody is reading the port). While this
 * waits it holds the driver's lock, so another task's raw printf (not ESP_LOG,
 * which hold_logs keeps) can be dropped during a frame. */
bool write_all(const char *text, size_t length)
{
    return usb_serial_jtag_write_bytes(text, length, pdMS_TO_TICKS(kStallMs)) == static_cast<int>(length);
}

/* Labels and names go on one space-separated line, so spaces become '_'. */
void token(char *out, size_t size, const char *text)
{
    size_t i = 0;
    for (; text && text[i] && i + 1 < size; ++i)
        out[i] = text[i] == ' ' ? '_' : text[i];
    out[i] = 0;
    if (i == 0 && size > 1)
        std::snprintf(out, size, "-");
}

/* A captured frame and the names that tie it back to its controller. Pixels
 * go in PSRAM: lv_snapshot_take uses LVGL's own heap, which on the BOX3 has
 * no room for a 150 KB frame. */
struct Frame {
    lv_draw_buf_t buf;
    lv_draw_buf_t *shot = nullptr; /* &buf when ours, else from lv_snapshot_take */
    char label[48];
    char controller[32];
};

/* Must run on the LVGL task. */
bool capture(Frame &frame, const char *label, const char *controller)
{
    lv_obj_t *screen = lv_screen_active();
    token(frame.label, sizeof(frame.label), label);
    token(frame.controller, sizeof(frame.controller),
          controller && controller[0] ? controller : s_describe ? s_describe()
                                                                : "");
    const int32_t width = lv_obj_get_width(screen);
    const int32_t height = lv_obj_get_height(screen);
    const uint32_t stride = lv_draw_buf_width_to_stride(width, LV_COLOR_FORMAT_RGB565);
    const uint32_t size = stride * height;
    void *data = heap_caps_aligned_alloc(LV_DRAW_BUF_ALIGN, size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (data != nullptr) {
        if (lv_draw_buf_init(&frame.buf, width, height, LV_COLOR_FORMAT_RGB565, stride, data, size) == LV_RESULT_OK &&
            lv_snapshot_take_to_draw_buf(screen, LV_COLOR_FORMAT_RGB565, &frame.buf) == LV_RESULT_OK) {
            frame.shot = &frame.buf;
            return true;
        }
        heap_caps_free(data);
    }
    frame.shot = lv_snapshot_take(screen, LV_COLOR_FORMAT_RGB565);
    return frame.shot != nullptr;
}

void release(Frame &frame)
{
    if (frame.shot == &frame.buf)
        heap_caps_free(frame.buf.data);
    else if (frame.shot)
        lv_draw_buf_destroy(frame.shot);
    frame.shot = nullptr;
}

/* Streams one captured frame and releases it. Any task but LVGL's. */
void stream(Frame &frame)
{
    lv_draw_buf_t *shot = frame.shot;
    const uint32_t width = shot->header.w;
    const uint32_t height = shot->header.h;
    const uint32_t stride = shot->header.stride;
    /* Pixels go out run-length coded: [count 1..255][pixel low][pixel high],
     * rows packed end to end. UI screens are mostly flat colour, so a frame
     * shrinks 8x to 50x (a Tab5 frame from about 17 s to 1 to 2 s). The CRC
     * still covers the decoded packed bytes. A first pass counts the runs so
     * BEGIN can give the coded size. */
    const kit_shot_codec::Pixels source{shot->data, width, height, stride};
    const size_t total = source.coded_size();
    /* Rows are sent packed; the CRC covers the packed bytes. */
    const uint32_t crc = kit_shot_codec::packed_crc(source, [](uint32_t value, const uint8_t *bytes, size_t length) {
        return esp_rom_crc32_le(value, bytes, length);
    });
    /* Heap, not static: on the Tab5 internal RAM at boot has under 2 KB to
     * spare before esp_hosted's early task stacks fall into PSRAM and assert. */
    using kit_shot_codec::kLine;
    auto *chunk = static_cast<uint8_t *>(heap_caps_malloc(kChunk + kLine, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
    if (chunk == nullptr)
        chunk = static_cast<uint8_t *>(heap_caps_malloc(kChunk + kLine, MALLOC_CAP_8BIT));
    if (chunk == nullptr) {
        release(frame);
        std::printf("KIT_SHOT FAIL memory\n");
        return;
    }
    char *line = reinterpret_cast<char *>(chunk + kChunk);
    hold_logs(true);
    /* Ties the picture back to the controller that drew it. */
    std::printf("\nKIT_SHOT INFO seq=%u controller=%s label=%s board=%s build=%s uptime_ms=%lld\n", s_sequence++,
                frame.controller, frame.label, kit_board::caps().name, s_build_id,
                static_cast<long long>(esp_timer_get_time() / 1000));
    std::printf("KIT_SHOT BEGIN %lu %lu RGB565RLE %u %08lx\n", (unsigned long)width, (unsigned long)height,
                (unsigned)total, (unsigned long)crc);
    /* Frame lines go straight to the driver and wait for room. Through stdout the
     * driver's VFS layer drops bytes once its TX buffer has been full for 50 ms
     * (usbjtag_tx_char_via_driver), which cut bytes out of lines and lost whole
     * chunks whenever the host read slowly. A line that makes no progress for
     * kStallMs ends the frame with FAIL. */
    std::fflush(stdout);
    usb_serial_jtag_wait_tx_done(pdMS_TO_TICKS(kStallMs));
    bool sent = true;
    kit_shot_codec::encode_lines(source, chunk, line, [&sent](const char *text, size_t length, unsigned seq) {
        if (!sent)
            return;
        sent = write_all(text, length);
        /* Without a pause a long frame starves the idle task, and the task
         * watchdog prints its warning into the middle of a frame line. */
        if ((seq + 1) % 16 == 0)
            vTaskDelay(1);
    });
    if (sent)
        write_all("KIT_SHOT END\n", 13); /* If this stalls too, the host times the frame out itself. */
    else
        write_all("\nKIT_SHOT FAIL stalled\n", 23); /* Best effort: the host stopped reading. */
    hold_logs(false);
    heap_caps_free(chunk);
    release(frame);
    ESP_LOGI(kTag, "sent %lux%lu", (unsigned long)width, (unsigned long)height);
}

/* Host request: capture on the LVGL task, then stream from this one. */
void send_requested()
{
    struct Request {
        TaskHandle_t waiter;
        Frame frame;
        bool ok;
    };
    static Request request;
    request.waiter = xTaskGetCurrentTaskHandle();
    request.ok = false;
    {
        if (!kit_board::display_lock(kLockMs)) {
            std::printf("KIT_SHOT FAIL lock\n");
            return;
        }
        lv_async_call(
            [](void *data) {
                auto *pending = static_cast<Request *>(data);
                pending->ok = capture(pending->frame, "request", nullptr);
                xTaskNotifyGive(pending->waiter);
            },
            &request);
        kit_board::display_unlock();
    }
    if (ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(5000)) == 0) {
        /* The LVGL task may still capture into request.frame; leave it rather than free it under the render. */
        std::printf("KIT_SHOT FAIL timeout\n");
        return;
    }
    if (!request.ok) {
        std::printf("KIT_SHOT FAIL memory\n");
        return;
    }
    stream(request.frame);
}

void listen(void *)
{
    char command[32];
    size_t length = 0;
    for (;;) {
        const int c = std::fgetc(stdin);
        if (c == EOF) {
            std::clearerr(stdin); /* otherwise the EOF flag sticks and every later read fails */
            vTaskDelay(pdMS_TO_TICKS(20));
            continue;
        }
        if (c != '\n' && c != '\r') {
            if (length < sizeof(command) - 1)
                command[length++] = static_cast<char>(c);
            continue;
        }
        command[length] = 0;
        length = 0;
        if (std::strcmp(command, "KIT_SHOT") == 0)
            send_requested();
        else if (command[0] != 0 && s_on_command != nullptr)
            s_on_command(command);
    }
}

/* Tour frames are captured at once on the LVGL task and queued; this task
 * streams them in order (a Tab5 frame takes about 17 s), so short-lived
 * states such as a wrong PIN are caught. The listener sits blocked in fgetc
 * while the host is silent, so streaming has its own task. */
constexpr unsigned kMaxQueue = 8;
unsigned s_queue_size = 0; /* 0: tours off */
Frame s_queue[kMaxQueue];
volatile unsigned s_head = 0; /* next to stream; only the tour task moves it */
volatile unsigned s_tail = 0; /* next free; only the LVGL task moves it */

void tour(void *)
{
    for (;;) {
        if (s_head != s_tail) {
            stream(s_queue[s_head % s_queue_size]);
            s_head = s_head + 1;
            /* Short on purpose: held log lines are cut at 240 characters. */
            ESP_LOGI(kTag, "KIT_SHOTQ left=%u", s_tail - s_head);
            continue;
        }
        vTaskDelay(pdMS_TO_TICKS(50));
    }
}

} /* namespace */

void set_describer(const char *(*describe)())
{
    s_describe = describe;
}

void set_command_handler(void (*handler)(const char *line))
{
    s_on_command = handler;
}

bool tour_request(const char *label, const char *controller)
{
    if (s_queue_size == 0) {
        (void)label;
        (void)controller;
        return false;
    }
    if (s_tail - s_head >= s_queue_size)
        return false; /* Queue full; the step retries. */
    if (!capture(s_queue[s_tail % s_queue_size], label, controller)) {
        ESP_LOGW(kTag, "tour capture failed label=%s", label);
        return false;
    }
    s_tail = s_tail + 1;
    ESP_LOGI(kTag, "KIT_SHOTQ left=%u", s_tail - s_head);
    return true;
}

bool wait_sent(int timeoutMs)
{
    for (int waited = 0; s_head != s_tail; waited += 50) {
        if (waited >= timeoutMs)
            return false;
        vTaskDelay(pdMS_TO_TICKS(50));
    }
    return true;
}

void start(const Config &config)
{
    s_build_id = config.buildId ? config.buildId : "-";
    s_queue_size = config.tourQueue > kMaxQueue ? kMaxQueue : config.tourQueue;
    usb_serial_jtag_driver_config_t usb = USB_SERIAL_JTAG_DRIVER_CONFIG_DEFAULT();
    usb.tx_buffer_size = 4096;
    if (usb_serial_jtag_driver_install(&usb) != ESP_OK) {
        ESP_LOGE(kTag, "usb serial driver install failed");
        return;
    }
    usb_serial_jtag_vfs_use_driver();
    if (xTaskCreate(listen, "screenshot", 4096, nullptr, 2, nullptr) != pdPASS)
        ESP_LOGE(kTag, "task create failed");
    else
        ESP_LOGI(kTag, "listening for KIT_SHOT");
    if (s_queue_size > 0 && xTaskCreate(tour, "screen_tour", 4096, nullptr, 2, nullptr) != pdPASS)
        ESP_LOGE(kTag, "tour task create failed");
}

} /* namespace kit_shot */
