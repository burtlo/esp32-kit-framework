#pragma once

/*
 * Simple recording and playback for labs: 16 kHz, mono, 16-bit, as the app
 * records. Both calls block, so run them on a lab task, never the LVGL task.
 */

#include <atomic>
#include <cstddef>
#include <cstdint>

namespace kit_lab_audio
{

constexpr int kSampleRate = 16000;

/* Samples in PSRAM. Free with release(). */
struct Clip {
    int16_t *samples = nullptr;
    size_t count = 0;
};
void release(Clip &clip);

/* Records until stop is set or maxSeconds pass. level, when given, gets the
 * peak of each 20 ms block (0..32767) for a level meter. */
bool record(Clip &clip, int maxSeconds, const std::atomic<bool> &stop, std::atomic<int> *level = nullptr);

/* Plays samples at volume (0..100). Stops early when stop is set. */
bool play(const int16_t *samples, size_t count, int volume, const std::atomic<bool> &stop);

} /* namespace kit_lab_audio */
