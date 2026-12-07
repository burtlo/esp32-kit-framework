/*
 * Host checks for kit_link's queue, frame assembler, room URL and JSON field reader
 * (kit_link_core.hpp), built 32-bit like the boards. Prints "kit_link_test ok" and exits 0 on success.
 */
#include "kit_link_core.hpp"

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace core = kit_link_core;

namespace
{

int g_failures = 0;

#define CHECK(condition)                                                    \
    do {                                                                    \
        if (!(condition)) {                                                 \
            std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #condition); \
            ++g_failures;                                                   \
        }                                                                   \
    } while (0)

const uint8_t *bytes(const char *text)
{
    return reinterpret_cast<const uint8_t *>(text);
}

std::string text(const core::Slot &slot)
{
    return std::string(reinterpret_cast<const char *>(slot.data), slot.length);
}

void queue_keeps_order_and_drops_the_oldest()
{
    std::vector<core::Slot> slots(core::kDepth);
    core::Queue queue(slots.data(), slots.size());
    core::Slot out;
    CHECK(!queue.pop(out));
    for (int i = 0; i < 10; ++i) {
        const std::string message = "m" + std::to_string(i);
        const auto result = queue.push(i % 2 == 1, bytes(message.c_str()), message.size());
        CHECK(result == (i < 8 ? core::Queue::Push::Ok : core::Queue::Push::DroppedOldest));
    }
    CHECK(queue.size() == core::kDepth);
    CHECK(queue.dropped() == 2);
    for (int i = 2; i < 10; ++i) {
        CHECK(queue.pop(out));
        CHECK(text(out) == "m" + std::to_string(i));
        CHECK(out.binary == (i % 2 == 1));
    }
    CHECK(!queue.pop(out));
    CHECK(queue.size() == 0);
}

void queue_refuses_payloads_over_the_cap()
{
    std::vector<core::Slot> slots(2);
    core::Queue queue(slots.data(), slots.size());
    std::vector<uint8_t> big(core::kMaxPayload + 1, 0x41);
    CHECK(queue.push(false, big.data(), big.size()) == core::Queue::Push::TooLarge);
    CHECK(queue.dropped() == 1);
    CHECK(queue.size() == 0);
    CHECK(queue.push(true, big.data(), core::kMaxPayload) == core::Queue::Push::Ok);
    core::Slot out;
    CHECK(queue.pop(out) && out.length == core::kMaxPayload && out.binary);
    CHECK(queue.push(false, nullptr, 0) == core::Queue::Push::Ok);
    CHECK(queue.pop(out) && out.length == 0);
}

void assembler_joins_pieces()
{
    std::vector<uint8_t> buffer(16);
    core::Assembler assembler(buffer.data(), buffer.size());
    CHECK(assembler.add(0, bytes("hello"), 5, 5) == core::Assembler::Step::Done);
    CHECK(assembler.length() == 5 && std::memcmp(assembler.data(), "hello", 5) == 0);
    CHECK(assembler.add(0, bytes("abcd"), 4, 10) == core::Assembler::Step::Partial);
    CHECK(assembler.add(4, bytes("efgh"), 4, 10) == core::Assembler::Step::Partial);
    CHECK(assembler.add(8, bytes("ij"), 2, 10) == core::Assembler::Step::Done);
    CHECK(assembler.length() == 10 && std::memcmp(assembler.data(), "abcdefghij", 10) == 0);
    /* A frame over the cap is refused piece by piece, and the next one starts clean. */
    CHECK(assembler.add(0, bytes("x"), 1, 17) == core::Assembler::Step::TooLarge);
    CHECK(assembler.add(1, bytes("x"), 1, 17) == core::Assembler::Step::TooLarge);
    CHECK(assembler.add(0, bytes("ok"), 2, 2) == core::Assembler::Step::Done);
    /* A missing piece resets, so a new frame from offset 0 still works. */
    CHECK(assembler.add(0, bytes("ab"), 2, 6) == core::Assembler::Step::Partial);
    CHECK(assembler.add(4, bytes("ef"), 2, 6) == core::Assembler::Step::OutOfOrder);
    CHECK(assembler.add(0, bytes("zz"), 2, 2) == core::Assembler::Step::Done);
    /* A frame cut off by a dropped socket: the next frame at offset 0 still arrives whole. */
    CHECK(assembler.add(0, bytes("abcd"), 4, 12) == core::Assembler::Step::Partial);
    CHECK(assembler.add(0, bytes("new"), 3, 3) == core::Assembler::Step::Done);
    CHECK(assembler.length() == 3 && std::memcmp(assembler.data(), "new", 3) == 0);
    CHECK(assembler.add(0, nullptr, 0, 0) == core::Assembler::Step::Done && assembler.length() == 0);
}

void room_url_from_the_relay_url()
{
    char out[96];
    CHECK(core::room_url("http://192.168.1.20:8791", "board-1", out, sizeof(out)));
    CHECK(std::strcmp(out, "ws://192.168.1.20:8791/link/board-1/board") == 0);
    CHECK(core::room_url("https://relay.example.com/", "box", out, sizeof(out)));
    CHECK(std::strcmp(out, "wss://relay.example.com/link/box/board") == 0);
    CHECK(!core::room_url("", "board-1", out, sizeof(out)));
    CHECK(!core::room_url(nullptr, "board-1", out, sizeof(out)));
    CHECK(!core::room_url("ftp://x", "board-1", out, sizeof(out)));
    CHECK(!core::room_url("http://", "board-1", out, sizeof(out)));
    CHECK(!core::room_url("http://x:1", "", out, sizeof(out)));
    CHECK(!core::room_url("http://x:1", "a/b", out, sizeof(out)));
    char small[20];
    CHECK(!core::room_url("http://192.168.1.20:8791", "board-1", small, sizeof(small)));
    /* Exactly enough room: "ws://x/link/r/board" is 19 characters plus the terminator. */
    char exact[20];
    CHECK(core::room_url("http://x", "r", exact, sizeof(exact)) && std::strcmp(exact, "ws://x/link/r/board") == 0);
}

std::string field(const char *json, const char *key)
{
    const char *value = nullptr;
    size_t length = 0;
    if (!core::json_field(json, std::strlen(json), key, &value, &length))
        return "<missing>";
    return std::string(value, length);
}

void json_fields()
{
    CHECK(field(R"({"type":"ping","t":1234.5})", "type") == "ping");
    CHECK(field(R"({"type":"ping","t":1234.5})", "t") == "1234.5");
    CHECK(field(R"({ "type" : "room" , "pages" : 2 })", "pages") == "2");
    CHECK(field(R"({"type":"hello","text":"say \"hi\""})", "text") == R"(say \"hi\")");
    CHECK(field(R"({"ok":true,"n":null})", "ok") == "true");
    CHECK(field(R"({"ok":true,"n":null})", "n") == "null");
    CHECK(field(R"({"type":"x"})", "t") == "<missing>");
    CHECK(field(R"({"a":{"t":1}})", "a") == "<missing>");
    CHECK(field(R"({"type":"unterminated)", "type") == "<missing>");
    CHECK(field(R"({"type")", "type") == "<missing>");
    /* "type" as a value is not a key. */
    CHECK(field(R"({"kind":"type","type":"echo"})", "type") == "echo");
    CHECK(core::field_is(R"({"type":"ping"})", 15, "type", "ping"));
    CHECK(!core::field_is(R"({"type":"pings"})", 16, "type", "ping"));
}

} /* namespace */

int main()
{
    queue_keeps_order_and_drops_the_oldest();
    queue_refuses_payloads_over_the_cap();
    assembler_joins_pieces();
    room_url_from_the_relay_url();
    json_fields();
    if (g_failures) {
        std::printf("%d failures\n", g_failures);
        return 1;
    }
    std::printf("kit_link_test ok\n");
    return 0;
}
