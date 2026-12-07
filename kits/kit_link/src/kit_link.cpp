#include "kit_link.hpp"

#include "kit_link_core.hpp"

#include <atomic>
#include <cstdio>
#include <cstring>

#include "esp_crt_bundle.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_websocket_client.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "lvgl.h"

namespace kit_link
{
namespace
{

const char *const kTag = "kit_link";
const char *const kTaskName = "kit_link";

namespace core = kit_link_core;

Options s_options;
esp_websocket_client_handle_t s_client = nullptr;
SemaphoreHandle_t s_queueLock = nullptr;
core::Queue *s_queue = nullptr;
core::Assembler *s_assembler = nullptr;
core::Slot *s_out = nullptr; /* the LVGL timer's copy of one message */
lv_timer_t *s_timer = nullptr;
char s_url[192] = "";
char s_headers[192] = "";

std::atomic<State> s_state{State::Off};
State s_shownState = State::Off;
std::atomic<uint32_t> s_received{0};
std::atomic<uint32_t> s_sent{0};
std::atomic<uint32_t> s_tooLarge{0};
std::atomic<uint32_t> s_reconnects{0};
/* The server closed the link (a close frame, not a drop): the client does not reconnect by itself
 * after that, so drain() restarts it once reconnectMs has passed (a board stayed out of its room). */
std::atomic<bool> s_restartWanted{false};
std::atomic<uint32_t> s_closedAtMs{0};
/* When the board last sent anything: a board that only listens (a page streaming to it) sends a
 * small {"type":"alive"} so a relay's quiet limit never drops it. The client's own ping was not
 * enough while frames kept arriving. */
std::atomic<uint32_t> s_lastSendMs{0};
/* The link task's lowest free stack in bytes, read on that task itself: the client deletes and
 * makes its task again on every restart, so a handle kept elsewhere would point at a dead task. */
std::atomic<uint32_t> s_stackFree{0};

void note_stack()
{
    const uint32_t free = static_cast<uint32_t>(uxTaskGetStackHighWaterMark(nullptr)) * sizeof(StackType_t);
    uint32_t seen = s_stackFree.load();
    while ((seen == 0 || free < seen) && !s_stackFree.compare_exchange_weak(seen, free)) {
    }
}

uint32_t now_ms()
{
    return static_cast<uint32_t>(xTaskGetTickCount() * portTICK_PERIOD_MS);
}


/* esp_websocket_client_stop waits for the socket task, so the restart runs here, not on the LVGL
 * task: made on the first restart, kept, woken by a notify. */
TaskHandle_t s_restartTask = nullptr;
void restart_task(void *)
{
    for (;;) {
        (void)ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
        (void)esp_websocket_client_stop(s_client);
        (void)esp_websocket_client_start(s_client);
    }
}
bool s_everUp = false;

void *psram_alloc(size_t size)
{
    /* No fallback to internal RAM: these 20 KB would hide in the link's measured cost. */
    return heap_caps_calloc(1, size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
}

void set_state(State state)
{
    if (s_state.exchange(state) == state)
        return;
    std::printf("KIT_LINK state=%s url=%s reconnects=%u\n", state_name(state), s_url,
                static_cast<unsigned>(s_reconnects.load()));
}

void on_data(const esp_websocket_event_data_t *event)
{
    /* Text 1, binary 2. Control frames (ping, pong, close) are the client's own business;
     * continuation frames (0) only come from fragmenting senders, which the relay template is not. */
    if (event->op_code != 0x1 && event->op_code != 0x2)
        return;
    const size_t total = event->payload_len > 0 ? static_cast<size_t>(event->payload_len)
                                                : static_cast<size_t>(event->data_len);
    const auto step = s_assembler->add(static_cast<size_t>(event->payload_offset),
                                       reinterpret_cast<const uint8_t *>(event->data_ptr),
                                       static_cast<size_t>(event->data_len), total);
    if (step == core::Assembler::Step::TooLarge) {
        if (event->payload_offset == 0) {
            s_tooLarge.fetch_add(1);
            ESP_LOGW(kTag, "message of %u B over the %u B cap: dropped", static_cast<unsigned>(total),
                     static_cast<unsigned>(core::kMaxPayload));
        }
        return;
    }
    if (step == core::Assembler::Step::OutOfOrder) {
        s_tooLarge.fetch_add(1); /* counted with the other drops */
        return;
    }
    if (step != core::Assembler::Step::Done)
        return;
    xSemaphoreTake(s_queueLock, portMAX_DELAY);
    (void)s_queue->push(event->op_code == 0x2, s_assembler->data(), s_assembler->length());
    xSemaphoreGive(s_queueLock);
    s_received.fetch_add(1);
}

void on_event(void *, esp_event_base_t, int32_t id, void *data)
{
    note_stack(); /* events run on the link task */
    switch (id) {
    case WEBSOCKET_EVENT_BEFORE_CONNECT:
        set_state(State::Connecting);
        break;
    case WEBSOCKET_EVENT_CONNECTED:
        if (s_everUp)
            s_reconnects.fetch_add(1);
        s_everUp = true;
        set_state(State::Up);
        break;
    case WEBSOCKET_EVENT_CLOSED:
        s_closedAtMs.store(now_ms());
        s_restartWanted.store(true);
        set_state(State::Down);
        break;
    case WEBSOCKET_EVENT_DISCONNECTED:
    case WEBSOCKET_EVENT_ERROR:
        set_state(State::Down);
        break;
    case WEBSOCKET_EVENT_DATA:
        on_data(static_cast<const esp_websocket_event_data_t *>(data));
        break;
    default:
        break;
    }
}

/* LVGL task: hands queued messages and state changes to the app. */
void drain(lv_timer_t *)
{
    const State state = s_state.load();
    if (state != s_shownState) {
        s_shownState = state;
        if (s_options.onState)
            s_options.onState(state, s_options.user);
    }
    if (s_restartWanted.load() && now_ms() - s_closedAtMs.load() >= static_cast<uint32_t>(s_options.reconnectMs)) {
        s_restartWanted.store(false);
        if (!s_restartTask &&
            xTaskCreatePinnedToCoreWithCaps(restart_task, "link_restart", 3072, nullptr, 3, &s_restartTask,
                                            tskNO_AFFINITY, MALLOC_CAP_SPIRAM) != pdPASS)
            s_restartTask = nullptr;
        if (s_restartTask)
            xTaskNotifyGive(s_restartTask);
    }
    if (state == State::Up && s_options.pingSeconds > 0 &&
        now_ms() - s_lastSendMs.load() >= static_cast<uint32_t>(s_options.pingSeconds) * 500u) {
        static const char kAlive[] = R"({"type":"alive"})";
        (void)send_text(kAlive, sizeof(kAlive) - 1, 0);
        s_lastSendMs.store(now_ms()); /* a failed try waits as long as a sent one */
    }
    /* A few per tick, so a burst cannot hold the LVGL task. */
    for (int i = 0; i < 4; ++i) {
        /* The socket task holds the lock only for a 2 KB copy; never stall the LVGL task on it. */
        if (xSemaphoreTake(s_queueLock, pdMS_TO_TICKS(5)) != pdTRUE)
            return;
        const bool got = s_queue->pop(*s_out);
        xSemaphoreGive(s_queueLock);
        if (!got)
            return;
        if (s_options.onMessage)
            s_options.onMessage(Message{s_out->binary, s_out->data, s_out->length}, s_options.user);
    }
}

bool send(int opcode, const void *data, size_t length, int timeoutMs)
{
    if (!s_client || s_state.load() != State::Up || !esp_websocket_client_is_connected(s_client))
        return false;
    const TickType_t wait = pdMS_TO_TICKS(timeoutMs);
    const int sent = opcode == 0x2
                         ? esp_websocket_client_send_bin(s_client, static_cast<const char *>(data),
                                                         static_cast<int>(length), wait)
                         : esp_websocket_client_send_text(s_client, static_cast<const char *>(data),
                                                          static_cast<int>(length), wait);
    if (sent < 0)
        return false;
    s_lastSendMs.store(now_ms());
    s_sent.fetch_add(1);
    return true;
}

/* Undoes a start() that failed part way, so a later start() can try again. */
void free_all(core::Slot *slots, uint8_t *frame)
{
    if (s_timer) {
        lv_timer_delete(s_timer); /* the caller of start() holds the display lock */
        s_timer = nullptr;
    }
    if (s_client) {
        (void)esp_websocket_client_destroy(s_client);
        s_client = nullptr;
    }
    delete s_queue;
    s_queue = nullptr;
    delete s_assembler;
    s_assembler = nullptr;
    heap_caps_free(slots);
    heap_caps_free(frame);
    heap_caps_free(s_out);
    s_out = nullptr;
    if (s_queueLock) {
        vSemaphoreDelete(s_queueLock);
        s_queueLock = nullptr;
    }
    s_state.store(State::Off);
}

} /* namespace */

const char *state_name(State state)
{
    switch (state) {
    case State::Connecting:
        return "connecting";
    case State::Up:
        return "up";
    case State::Down:
        return "down";
    default:
        return "off";
    }
}

bool start(const Options &options)
{
    if (s_client)
        return false;
    s_options = options;
    if (options.url && options.url[0]) {
        std::snprintf(s_url, sizeof(s_url), "%s", options.url);
    } else if (!core::room_url(options.relay, options.room, s_url, sizeof(s_url))) {
        std::printf("KIT_LINK_FAILED reason=no_url relay=%s room=%s\n", options.relay ? options.relay : "",
                    options.room ? options.room : "");
        return false;
    }
    if (!options.token || !options.token[0]) {
        std::printf("KIT_LINK_FAILED reason=no_token\n");
        return false;
    }
    std::snprintf(s_headers, sizeof(s_headers), "Authorization: Bearer %s\r\n", options.token);

    /* The queue (8 x 2.5 KB), the assembler's frame and the drain copy live in PSRAM. */
    auto *slots = static_cast<core::Slot *>(psram_alloc(sizeof(core::Slot) * core::kDepth));
    auto *frame = static_cast<uint8_t *>(psram_alloc(core::kMaxPayload));
    s_out = static_cast<core::Slot *>(psram_alloc(sizeof(core::Slot)));
    s_queueLock = xSemaphoreCreateMutex();
    if (!slots || !frame || !s_out || !s_queueLock) {
        std::printf("KIT_LINK_FAILED reason=no_psram\n");
        free_all(slots, frame);
        return false;
    }
    s_queue = new core::Queue(slots, core::kDepth);
    s_assembler = new core::Assembler(frame, core::kMaxPayload);

    esp_websocket_client_config_t config = {};
    config.uri = s_url;
    config.headers = s_headers;
    const bool secure = std::strncmp(s_url, "wss://", 6) == 0;
    if (secure)
        config.crt_bundle_attach = esp_crt_bundle_attach;
    config.buffer_size = static_cast<int>(options.bufferSize);
    config.task_prio = static_cast<int>(options.taskPriority);
    config.task_stack = static_cast<int>(options.taskStack ? options.taskStack : (secure ? 6144u : 4096u));
    config.task_name = kTaskName;
    config.network_timeout_ms = 5000;
    config.reconnect_timeout_ms = options.reconnectMs;
    config.ping_interval_sec = options.pingSeconds;
    s_client = esp_websocket_client_init(&config);
    if (!s_client) {
        std::printf("KIT_LINK_FAILED reason=init\n");
        free_all(slots, frame);
        return false;
    }
    (void)esp_websocket_register_events(s_client, WEBSOCKET_EVENT_ANY, on_event, nullptr);
    s_timer = lv_timer_create(drain, options.drainMs, nullptr); /* the caller holds the display lock */
    set_state(State::Connecting);
    if (!s_timer || esp_websocket_client_start(s_client) != ESP_OK) {
        std::printf("KIT_LINK_FAILED reason=start\n");
        free_all(slots, frame);
        return false;
    }
    return true;
}

bool send_text(const char *text, size_t length, int timeoutMs)
{
    return send(0x1, text, length, timeoutMs);
}

bool send_binary(const uint8_t *data, size_t length, int timeoutMs)
{
    return send(0x2, data, length, timeoutMs);
}

Stats stats()
{
    Stats out{};
    out.state = s_state.load();
    out.received = s_received.load();
    out.sent = s_sent.load();
    uint32_t queueDropped = 0;
    if (s_queueLock && s_queue) {
        xSemaphoreTake(s_queueLock, portMAX_DELAY);
        queueDropped = s_queue->dropped();
        xSemaphoreGive(s_queueLock);
    }
    out.dropped = queueDropped + s_tooLarge.load();
    out.reconnects = s_reconnects.load();
    out.stackFree = s_stackFree.load();
    return out;
}

} /* namespace kit_link */
