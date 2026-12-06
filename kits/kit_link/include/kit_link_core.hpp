#pragma once

/*
 * The parts of kit_link with no ESP-IDF in them, so host tests reach them
 * (kits/kit_link/test_host/kit_link_test.cpp):
 *
 *   Queue      messages from the socket task to the LVGL timer. Fixed slots, the oldest
 *              dropped (and counted) when full. Not locked: the caller holds a lock.
 *   Assembler  joins the pieces esp_websocket_client delivers for one frame larger than its
 *              receive buffer (payload_offset / payload_len).
 *   room_url   a relay's http(s) base URL to the board's ws(s) room address.
 *   json_field a top-level field of a small flat JSON object, without a parser.
 */

#include <cstddef>
#include <cstdint>
#include <cstring>

namespace kit_link_core
{

/* 8 messages of up to 2.5 KB: 20 KB in PSRAM. A small picture or a burst of small JSON fits;
 * larger payloads belong on an HTTP request. */
constexpr size_t kDepth = 8;
constexpr size_t kMaxPayload = 2560;

struct Slot {
    uint16_t length = 0;
    bool binary = false;
    uint8_t data[kMaxPayload];
};

class Queue
{
public:
    enum class Push { Ok, DroppedOldest, TooLarge };

    Queue(Slot *slots, size_t depth) : slots_(slots), depth_(depth) {}

    Push push(bool binary, const uint8_t *data, size_t length)
    {
        if (length > kMaxPayload || depth_ == 0) {
            ++dropped_;
            return Push::TooLarge;
        }
        Push result = Push::Ok;
        if (count_ == depth_) {
            head_ = (head_ + 1) % depth_;
            --count_;
            ++dropped_;
            result = Push::DroppedOldest;
        }
        Slot &slot = slots_[(head_ + count_) % depth_];
        slot.binary = binary;
        slot.length = static_cast<uint16_t>(length);
        if (length)
            std::memcpy(slot.data, data, length);
        ++count_;
        return result;
    }

    /* Copies the oldest message into out and removes it. The copy happens under the caller's
     * lock, so the producer never overwrites a slot while it is read. */
    bool pop(Slot &out)
    {
        if (count_ == 0)
            return false;
        const Slot &slot = slots_[head_];
        out.binary = slot.binary;
        out.length = slot.length;
        if (slot.length)
            std::memcpy(out.data, slot.data, slot.length);
        head_ = (head_ + 1) % depth_;
        --count_;
        return true;
    }

    size_t size() const { return count_; }
    uint32_t dropped() const { return dropped_; }

private:
    Slot *slots_;
    size_t depth_;
    size_t head_ = 0;
    size_t count_ = 0;
    uint32_t dropped_ = 0;
};

class Assembler
{
public:
    enum class Step { Partial, Done, TooLarge, OutOfOrder };

    Assembler(uint8_t *buffer, size_t capacity) : buffer_(buffer), capacity_(capacity) {}

    /* One piece: its offset in the frame, its bytes, and the whole frame's length. */
    Step add(size_t offset, const uint8_t *data, size_t length, size_t total)
    {
        if (total > capacity_) {
            filled_ = 0;
            return Step::TooLarge;
        }
        /* A piece at offset 0 starts a new frame, even when one was left unfinished (a socket
         * dropped mid-frame): the old pieces are dropped, not the new frame. */
        if (offset == 0)
            filled_ = 0;
        if (offset != filled_ || offset + length > total) {
            filled_ = 0;
            return Step::OutOfOrder;
        }
        if (length)
            std::memcpy(buffer_ + offset, data, length);
        filled_ = offset + length;
        if (filled_ < total)
            return Step::Partial;
        length_ = filled_;
        filled_ = 0;
        return Step::Done;
    }

    const uint8_t *data() const { return buffer_; }
    size_t length() const { return length_; }

private:
    uint8_t *buffer_;
    size_t capacity_;
    size_t filled_ = 0;
    size_t length_ = 0;
};

/* "http://host:8791" + "box-a" -> "ws://host:8791/link/box-a/board" (https -> wss): the board's end
 * of a relay room (templates/relay). Pages join the same room at /link/<room>/page.
 * False when the server is not http(s), the room is empty or has '/', or out is too small. */
inline bool room_url(const char *server, const char *room, char *out, size_t capacity)
{
    if (!server || !room || !out || capacity == 0 || !room[0] || std::strchr(room, '/'))
        return false;
    const char *rest = nullptr;
    const char *scheme = nullptr;
    if (std::strncmp(server, "http://", 7) == 0) {
        rest = server + 7;
        scheme = "ws://";
    } else if (std::strncmp(server, "https://", 8) == 0) {
        rest = server + 8;
        scheme = "wss://";
    } else {
        return false;
    }
    size_t restLength = std::strlen(rest);
    while (restLength && rest[restLength - 1] == '/')
        --restLength;
    if (restLength == 0)
        return false;
    const size_t need = std::strlen(scheme) + restLength + std::strlen("/link/") + std::strlen(room) +
                        std::strlen("/board") + 1;
    if (need > capacity)
        return false;
    out[0] = '\0';
    std::strcat(out, scheme);
    std::strncat(out, rest, restLength);
    std::strcat(out, "/link/");
    std::strcat(out, room);
    std::strcat(out, "/board");
    return true;
}

/* The value of "key" in a flat JSON object: a string's characters without the quotes (escapes
 * left as they are), or a number, true, false or null as written. Objects and arrays as values
 * are not read. False when the key is missing. A key's name inside a string value can confuse
 * it, which is fine for the small messages a board and its relay pass ({"type":"ping","t":123}). */
inline bool json_field(const char *json, size_t length, const char *key, const char **value, size_t *valueLength)
{
    if (!json || !key || !value || !valueLength)
        return false;
    const auto space = [](char c) { return c == ' ' || c == '\t' || c == '\r' || c == '\n'; };
    const size_t keyLength = std::strlen(key);
    for (size_t i = 0; i + keyLength + 2 <= length; ++i) {
        if (json[i] != '"' || std::strncmp(json + i + 1, key, keyLength) != 0 || json[i + 1 + keyLength] != '"')
            continue;
        size_t j = i + keyLength + 2;
        while (j < length && space(json[j]))
            ++j;
        if (j >= length || json[j] != ':')
            continue;
        ++j;
        while (j < length && space(json[j]))
            ++j;
        if (j >= length)
            return false;
        if (json[j] == '"') {
            size_t end = j + 1;
            while (end < length && json[end] != '"')
                end += json[end] == '\\' ? 2 : 1;
            if (end >= length)
                return false;
            *value = json + j + 1;
            *valueLength = end - j - 1;
            return true;
        }
        if (json[j] == '{' || json[j] == '[')
            return false;
        size_t end = j;
        while (end < length && json[end] != ',' && json[end] != '}' && json[end] != ']' && !space(json[end]))
            ++end;
        if (end == j)
            return false;
        *value = json + j;
        *valueLength = end - j;
        return true;
    }
    return false;
}

/* Whether "key" holds exactly expected: field_is(m, n, "type", "ping"). */
inline bool field_is(const char *json, size_t length, const char *key, const char *expected)
{
    const char *value = nullptr;
    size_t valueLength = 0;
    return json_field(json, length, key, &value, &valueLength) && valueLength == std::strlen(expected) &&
           std::strncmp(value, expected, valueLength) == 0;
}

} /* namespace kit_link_core */
