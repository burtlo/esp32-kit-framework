/*
 * LAB-02 board link: the board joins a relay room (templates/relay) over a WebSocket with kit_link,
 * and answers what browser pages in the room send, the same way the relay's fake_board.py does:
 *
 *   {"type":"ping","t":...}  ->  {"type":"pong","t":...}
 *   {"type":"hello"}         ->  {"type":"hello","board":"<board>","max_bytes":2560}
 *   binary                   ->  {"type":"ack","bytes":n}
 *   other JSON               ->  {"type":"echo","message":...}
 *
 * kit lab run lab02 --board <board> builds it with the board's Wi-Fi, the relay's address (this
 * computer, port 8791) and the room's token; kit lab server lab02 runs the relay. The walk waits for
 * the link and records a checkpoint; the screen then stays up for pages to talk to.
 */
#include "kit_board.hpp"
#include "kit_lab.hpp"
#include "kit_lab_net.hpp"
#include "kit_link.hpp"
#include "kit_link_core.hpp"
#include "kit_ui_layout.hpp"
#include "kit_ui_view_controller.hpp"
#include "link_copy.hpp"
#include "link_screen.hpp"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#ifndef LAB_SOURCE_COMMIT
#define LAB_SOURCE_COMMIT "-"
#endif

namespace
{

namespace core = kit_link_core;

kit_ui::RootViewController *s_root = nullptr;
/* The reply being built, on the LVGL task only: too large for its stack. */
char s_out[core::kMaxPayload + 64];

LinkViewController *screen()
{
    return s_root ? static_cast<LinkViewController *>(s_root->current()) : nullptr;
}

void show_counts()
{
    const auto stats = kit_link::stats();
    if (auto *view = screen())
        view->showCounts(stats.received, stats.sent, stats.dropped);
}

void reply(int length)
{
    if (length > 0 && static_cast<size_t>(length) < sizeof(s_out))
        (void)kit_link::send_text(s_out, static_cast<size_t>(length), 100); /* LVGL task: a short wait */
}

/* LVGL task (kit_link delivers here), so the screen may be touched directly. */
void on_message(const kit_link::Message &message, void *)
{
    if (message.binary) {
        reply(std::snprintf(s_out, sizeof(s_out), R"({"type":"ack","bytes":%u})",
                            static_cast<unsigned>(message.length)));
        show_counts();
        return;
    }
    const char *json = reinterpret_cast<const char *>(message.data);
    const size_t length = message.length;
    const char *value = nullptr;
    size_t valueLength = 0;
    if (core::field_is(json, length, "type", "room")) {
        int pages = 0;
        if (core::json_field(json, length, "pages", &value, &valueLength)) {
            char number[8] = "";
            std::snprintf(number, sizeof(number), "%.*s", static_cast<int>(valueLength), value);
            pages = std::atoi(number);
        }
        if (auto *view = screen())
            view->showRoom(CONFIG_LAB_LINK_ROOM, pages);
        return;
    }
    if (auto *view = screen())
        view->showLast(json, length);
    if (core::field_is(json, length, "type", "ping")) {
        if (!core::json_field(json, length, "t", &value, &valueLength)) {
            value = "null";
            valueLength = 4;
        }
        reply(std::snprintf(s_out, sizeof(s_out), R"({"type":"pong","t":%.*s})", static_cast<int>(valueLength),
                            value));
    } else if (core::field_is(json, length, "type", "hello")) {
        reply(std::snprintf(s_out, sizeof(s_out), R"({"type":"hello","board":"%s","max_bytes":%u})",
                            kit_board::caps().name, static_cast<unsigned>(core::kMaxPayload)));
    } else if (length && json[0] == '{') {
        reply(std::snprintf(s_out, sizeof(s_out), R"({"type":"echo","message":%.*s})", static_cast<int>(length),
                            json));
    }
    show_counts();
}

void on_state(kit_link::State state, void *)
{
    auto *view = screen();
    if (!view)
        return;
    if (state == kit_link::State::Up)
        view->showStatus(link_copy::kUp);
    else if (state == kit_link::State::Down)
        view->showStatus(link_copy::kDown);
    else
        view->showStatus(link_copy::kConnecting);
}

void show_status(const char *text)
{
    if (kit_lab::lock()) {
        if (auto *view = screen())
            view->showStatus(text);
        kit_lab::unlock();
    }
}

bool wait_for_link(int timeoutMs)
{
    for (int waited = 0; waited < timeoutMs; waited += 100) {
        if (kit_link::stats().state == kit_link::State::Up)
            return true;
        vTaskDelay(pdMS_TO_TICKS(100));
    }
    return false;
}

void print_stats()
{
    const auto stats = kit_link::stats();
    std::printf("LAB_LINK_STATS state=%s received=%u sent=%u dropped=%u reconnects=%u stack_free=%u\n",
                kit_link::state_name(stats.state), static_cast<unsigned>(stats.received),
                static_cast<unsigned>(stats.sent), static_cast<unsigned>(stats.dropped),
                static_cast<unsigned>(stats.reconnects), stats.stackFree);
}

/* Ends a run that cannot go on: the reason on screen and as a checkpoint. */
void stop(const char *text, const char *checkpoint, bool walking)
{
    show_status(text);
    kit_lab::checkpoint(checkpoint);
    if (walking)
        kit_lab::done();
}

} /* namespace */

extern "C" void app_main(void)
{
    kit_lab::Options options;
    options.lab = "lab02";
    options.buildId = LAB_SOURCE_COMMIT;
    if (kit_lab::start(options) == nullptr)
        return;
    if (!kit_lab::lock(5000))
        return;
    const auto &caps = kit_board::caps();
    kit_ui_layout::configure(caps.displayWidth, caps.displayHeight, caps.hardwareButtons);
    s_root = new kit_ui::RootViewController(lv_screen_active());
    (void)s_root->replace(std::unique_ptr<kit_ui::ViewController>(new LinkViewController()), false);
    kit_lab::unlock();

    const bool walking = kit_lab::wait_for_walk();
    kit_lab::checkpoint("joining");
    if (!kit_lab_net::connect()) {
        stop(link_copy::kNoWifi, "no-wifi", walking);
        return;
    }
    kit_link::Options link;
    link.relay = kit_lab_net::server_url();
    link.room = CONFIG_LAB_LINK_ROOM;
    link.token = CONFIG_LAB_LINK_TOKEN;
    link.onMessage = on_message;
    link.onState = on_state;
    bool started = false;
    if (kit_lab::lock()) {
        started = kit_link::start(link);
        if (auto *view = screen())
            view->showRoom(CONFIG_LAB_LINK_ROOM, 0);
        kit_lab::unlock();
    }
    if (!started) {
        stop(link_copy::kNoLink, "no-link", walking);
        return;
    }
    kit_lab::checkpoint(wait_for_link(20000) ? "linked" : "not-linked");
    print_stats();
    if (walking)
        kit_lab::done();
    /* The screen stays up: pages in the room can keep talking to the board. */
    for (;;) {
        vTaskDelay(pdMS_TO_TICKS(30000));
        print_stats();
    }
}
