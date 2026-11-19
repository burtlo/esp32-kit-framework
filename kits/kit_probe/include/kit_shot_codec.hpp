#pragma once

/*
 * The screenshot wire encoding, kept free of ESP-IDF and LVGL so host tests
 * can check it (tests/test_kits.py).
 *
 * Pixels are RGB565, two bytes each, low byte first, in rows that may carry
 * padding (stride). RLE runs are [count 1..255][pixel low][pixel high], rows
 * packed end to end. Base64 is the standard alphabet with '=' padding.
 */

#include <cstddef>
#include <cstdint>

namespace kit_shot_codec
{

constexpr size_t kChunk = 765; /* RLE bytes per line: a multiple of 3, so runs never split; 1020 base64 characters */

struct Pixels {
    const uint8_t *data;
    uint32_t width;
    uint32_t height;
    uint32_t stride; /* bytes per row, at least width * 2 */

    size_t count() const
    {
        return static_cast<size_t>(width) * height;
    }

    uint16_t at(size_t index) const
    {
        const uint8_t *p = data + (index / width) * stride + (index % width) * 2;
        return static_cast<uint16_t>(p[0] | (p[1] << 8));
    }

    /* End of the run that starts at index: same pixel, at most 255 long. */
    size_t run_end(size_t index) const
    {
        const uint16_t value = at(index);
        size_t end = index + 1;
        while (end < count() && end - index < 255 && at(end) == value)
            ++end;
        return end;
    }

    /* Bytes the whole frame takes once RLE coded. */
    size_t coded_size() const
    {
        size_t total = 0;
        for (size_t i = 0; i < count(); i = run_end(i))
            total += 3;
        return total;
    }
};

/* Writes 4 * ceil(length / 3) characters to out, no terminator. Returns the count. */
inline size_t base64(const uint8_t *data, size_t length, char *out)
{
    static const char kAlphabet[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    size_t written = 0;
    for (size_t i = 0; i < length; i += 3) {
        const uint32_t a = data[i];
        const uint32_t b = i + 1 < length ? data[i + 1] : 0;
        const uint32_t c = i + 2 < length ? data[i + 2] : 0;
        const uint32_t triple = (a << 16) | (b << 8) | c;
        out[written++] = kAlphabet[(triple >> 18) & 63];
        out[written++] = kAlphabet[(triple >> 12) & 63];
        out[written++] = i + 1 < length ? kAlphabet[(triple >> 6) & 63] : '=';
        out[written++] = i + 2 < length ? kAlphabet[triple & 63] : '=';
    }
    return written;
}

/* Room for one "KIT_SHOT <seq> <base64>\n" line. */
constexpr size_t kLine = 16 + kChunk / 3 * 4 + 2;

/* CRC-32 (IEEE, as zlib and esp_rom_crc32_le) of the packed rows, without padding. */
template <typename Crc>
uint32_t packed_crc(const Pixels &pixels, Crc crc)
{
    uint32_t value = 0;
    for (uint32_t y = 0; y < pixels.height; ++y)
        value = crc(value, pixels.data + y * pixels.stride, static_cast<size_t>(pixels.width) * 2);
    return value;
}

/*
 * Builds the frame's "KIT_SHOT <seq> <base64>" lines, each ending in '\n', and
 * hands each to emit(line, length, seq). chunk needs kChunk bytes and line
 * needs kLine. Returns the number of lines.
 */
template <typename Emit>
unsigned encode_lines(const Pixels &pixels, uint8_t *chunk, char *line, Emit emit)
{
    unsigned seq = 0;
    size_t fill = 0;
    const size_t count = pixels.count();
    for (size_t at = 0; at < count;) {
        const size_t end = pixels.run_end(at);
        const uint16_t value = pixels.at(at);
        chunk[fill++] = static_cast<uint8_t>(end - at);
        chunk[fill++] = static_cast<uint8_t>(value & 0xFF);
        chunk[fill++] = static_cast<uint8_t>(value >> 8);
        at = end;
        if (fill < kChunk && at < count)
            continue; /* kChunk is a multiple of 3, so a run never splits across lines. */
        static const char kHead[] = "KIT_SHOT ";
        size_t length = 0;
        for (const char *c = kHead; *c; ++c)
            line[length++] = *c;
        char digits[12];
        size_t n = 0;
        unsigned v = seq;
        do {
            digits[n++] = static_cast<char>('0' + v % 10);
            v /= 10;
        } while (v);
        while (n)
            line[length++] = digits[--n];
        line[length++] = ' ';
        length += base64(chunk, fill, line + length);
        line[length++] = '\n';
        emit(line, length, seq);
        ++seq;
        fill = 0;
    }
    return seq;
}

} /* namespace kit_shot_codec */
