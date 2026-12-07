#pragma once

/*
 * A WebSocket from the board to a relay room: the board joins ws(s)://<relay>/link/<room>/board with a
 * Bearer token; browser pages in the same room send to it and get what it sends (templates/relay).
 *
 * Threads: esp_websocket_client delivers on its own task. Whole messages go into a queue
 * (kit_link_core::Queue: 8 entries of 2.5 KB in PSRAM; the oldest dropped and counted when full). An
 * LVGL timer drains it and calls onMessage on the LVGL task, so handlers may touch LVGL directly.
 * State changes reach onState the same way.
 *
 * Staying in the room: the client pings every pingSeconds, and a board that only listens sends a
 * small {"type":"alive"} at half that period, because pings alone did not keep a busy receiver in a
 * relay with a quiet limit. After the server closes the link (a close frame, which the client does
 * not recover from by itself) the link is started again after reconnectMs.
 *
 * Wi-Fi comes first: join a network (kit_lab_net::connect() or the app's own) before start().
 *
 * Status lines for the host:
 *   KIT_LINK state=<connecting|up|down> url=<ws url> reconnects=<n>
 *   KIT_LINK_FAILED reason=<no_url|no_token|no_psram|init|start>
 */

#include <cstddef>
#include <cstdint>

namespace kit_link
{

enum class State { Off, Connecting, Up, Down };

struct Message {
    bool binary;
    const uint8_t *data; /* valid only during the call */
    size_t length;
};

struct Options {
    /* The room address. Either url (ws:// or wss://), or relay ("http(s)://host:port") and room. */
    const char *url = "";
    const char *relay = "";
    const char *room = "";
    const char *token = ""; /* sent as Authorization: Bearer; required */
    /* Both run on the LVGL task. */
    void (*onMessage)(const Message &message, void *user) = nullptr;
    void (*onState)(State state, void *user) = nullptr;
    void *user = nullptr;
    unsigned drainMs = 30; /* LVGL timer period */
    /* Client task stack. 0: 4 KB for ws:// (2.1 KB used of 6 KB, measured), 6 KB for wss:// (TLS). */
    unsigned taskStack = 0;
    unsigned taskPriority = 5;
    unsigned bufferSize = 1024; /* client receive and send buffer */
    int pingSeconds = 10;
    int reconnectMs = 3000;
};

/* Allocates the queue, starts the client and the drain timer. Call once, with the display lock held
 * (it creates an LVGL timer), after the board has joined a network. */
bool start(const Options &options);

/* Sends one message. Safe from any task; waits at most timeoutMs for the socket. From onMessage (the
 * LVGL task) pass a short wait, so a slow socket cannot freeze the screen. */
bool send_text(const char *text, size_t length, int timeoutMs = 500);
bool send_binary(const uint8_t *data, size_t length, int timeoutMs = 500);

struct Stats {
    State state;
    uint32_t received; /* whole messages queued */
    uint32_t sent;
    uint32_t dropped; /* queue overflow, too large, or out of order */
    uint32_t reconnects;
    /* The link task's lowest free stack in bytes, seen at its events and kept across restarts;
     * 0 before its first event. */
    unsigned stackFree;
};
Stats stats();

const char *state_name(State state);

} /* namespace kit_link */
