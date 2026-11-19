/*
 * Host tests for the probe kit's screenshot encoding (kit_shot_codec.hpp).
 * Run through tests/test_kits.py, 32-bit like the other host tests.
 *
 *   kit_probe_test          unit checks; prints "ok" and exits 0 on success
 *   kit_probe_test frame    prints a test frame as the kit would send it,
 *                            plus "EXPECT <base64 of packed pixels>", so the
 *                            Python test can decode it with kitfw/shot.py
 */
#include "kit_shot_codec.hpp"

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace codec = kit_shot_codec;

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

uint32_t crc32(uint32_t crc, const uint8_t *bytes, size_t length)
{
    crc = ~crc;
    for (size_t i = 0; i < length; ++i) {
        crc ^= bytes[i];
        for (int bit = 0; bit < 8; ++bit)
            crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1u)));
    }
    return ~crc;
}

std::string b64(const std::string &text)
{
    std::vector<char> out(text.size() / 3 * 4 + 8);
    size_t n = codec::base64(reinterpret_cast<const uint8_t *>(text.data()), text.size(), out.data());
    return std::string(out.data(), n);
}

/* A frame with padded rows (pad bytes 0xEE, so a stride mistake shows), a
 * flat row longer than one run, and busy rows that need several lines. */
struct TestFrame {
    static constexpr uint32_t kWidth = 301;
    static constexpr uint32_t kHeight = 6;
    static constexpr uint32_t kStride = 640;
    std::vector<uint8_t> bytes = std::vector<uint8_t>(kStride * kHeight, 0xEE);

    TestFrame()
    {
        for (uint32_t y = 0; y < kHeight; ++y)
            for (uint32_t x = 0; x < kWidth; ++x) {
                uint16_t value = y == 0 ? 0x1234 : static_cast<uint16_t>((x * 2654435761u + y) >> 16);
                if (y == 1)
                    value = x % 2 ? 0xFFFF : 0x0000;
                bytes[y * kStride + x * 2] = static_cast<uint8_t>(value & 0xFF);
                bytes[y * kStride + x * 2 + 1] = static_cast<uint8_t>(value >> 8);
            }
    }

    codec::Pixels pixels() const
    {
        return codec::Pixels{bytes.data(), kWidth, kHeight, kStride};
    }

    std::vector<uint8_t> packed() const
    {
        std::vector<uint8_t> out;
        for (uint32_t y = 0; y < kHeight; ++y)
            out.insert(out.end(), bytes.begin() + y * kStride, bytes.begin() + y * kStride + kWidth * 2);
        return out;
    }
};

void test_base64()
{
    CHECK(b64("") == "");
    CHECK(b64("f") == "Zg==");
    CHECK(b64("fo") == "Zm8=");
    CHECK(b64("foo") == "Zm9v");
    CHECK(b64("foobar") == "Zm9vYmFy");
}

void test_runs()
{
    const uint8_t flat[] = {1, 2, 1, 2, 1, 2};
    codec::Pixels three{flat, 3, 1, 6};
    CHECK(three.run_end(0) == 3);
    CHECK(three.coded_size() == 3);

    /* 600 identical pixels split into runs of 255, 255 and 90. */
    std::vector<uint8_t> wide(600 * 2, 7);
    codec::Pixels long_row{wide.data(), 600, 1, 1200};
    CHECK(long_row.run_end(0) == 255);
    CHECK(long_row.run_end(255) == 510);
    CHECK(long_row.run_end(510) == 600);
    CHECK(long_row.coded_size() == 9);

    /* Padding between rows is never read as pixels. */
    const uint8_t padded[] = {5, 0, 9, 9, 5, 0, 9, 9};
    codec::Pixels column{padded, 1, 2, 4};
    CHECK(column.at(1) == 5);
    CHECK(column.run_end(0) == 2);
}

void test_lines()
{
    TestFrame frame;
    const codec::Pixels pixels = frame.pixels();
    std::vector<uint8_t> chunk(codec::kChunk);
    std::vector<char> line(codec::kLine);
    std::string all;
    unsigned expected_seq = 0;
    bool ordered = true;
    const unsigned lines = codec::encode_lines(pixels, chunk.data(), line.data(),
                                               [&](const char *text, size_t length, unsigned seq) {
                                                   ordered = ordered && seq == expected_seq++;
                                                   CHECK(length <= codec::kLine);
                                                   CHECK(text[length - 1] == '\n');
                                                   all.append(text, length);
                                               });
    CHECK(ordered);
    CHECK(lines > 1);
    CHECK(all.rfind("KIT_SHOT 0 ", 0) == 0);

    const std::vector<uint8_t> packed = frame.packed();
    CHECK(codec::packed_crc(pixels, crc32) == crc32(0, packed.data(), packed.size()));
}

void print_frame()
{
    TestFrame frame;
    const codec::Pixels pixels = frame.pixels();
    std::printf("KIT_SHOT BEGIN %u %u RGB565RLE %u %08lx\n", TestFrame::kWidth, TestFrame::kHeight,
                static_cast<unsigned>(pixels.coded_size()),
                static_cast<unsigned long>(codec::packed_crc(pixels, crc32)));
    std::vector<uint8_t> chunk(codec::kChunk);
    std::vector<char> line(codec::kLine);
    codec::encode_lines(pixels, chunk.data(), line.data(),
                        [](const char *text, size_t length, unsigned) { std::fwrite(text, 1, length, stdout); });
    std::printf("KIT_SHOT END\n");
    const std::vector<uint8_t> packed = frame.packed();
    std::vector<char> expect(packed.size() / 3 * 4 + 8);
    const size_t n = codec::base64(packed.data(), packed.size(), expect.data());
    std::printf("EXPECT %.*s\n", static_cast<int>(n), expect.data());
}

} /* namespace */

int main(int argc, char **argv)
{
    if (argc > 1 && std::strcmp(argv[1], "frame") == 0) {
        print_frame();
        return 0;
    }
    test_base64();
    test_runs();
    test_lines();
    if (g_failures)
        return 1;
    std::printf("ok\n");
    return 0;
}
