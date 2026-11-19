#include "kit_sound.hpp"

#include <math.h>
#include <stdio.h>

namespace kit_sound
{
namespace
{
constexpr float kTwoPi = 6.2831853f;
constexpr float kPeak = 30000.0f;
constexpr uint32_t kAttack = kSampleRate * 4 / 1000; // 4 ms
// 30 ms: a held low note cut in 8 ms crunched on the BOX-3 speaker. Short notes use a third.
constexpr uint32_t kRelease = kSampleRate * 30 / 1000;

float ringSeconds(Ring ring)
{
    switch (ring) {
        case Ring::Short:
            return 0.05f;
        case Ring::Medium:
            return 0.14f;
        case Ring::Long:
            return 0.40f;
        default:
            return 0.0f; // Hold: no decay.
    }
}

// t is seconds since the note began, x is 2*pi*f*t. Output is roughly -1..1.
float voice(Wave wave, float x, float t)
{
    switch (wave) {
        case Wave::Triangle: {
            float p = x / kTwoPi;
            p -= floorf(p);
            return 1.0f - 4.0f * fabsf(p - 0.5f);
        }
        case Wave::SoftSquare:
            // First three odd harmonics only: square-ish without the buzz above 6 kHz.
            return 0.8f * (sinf(x) + sinf(3.0f * x) / 3.0f + sinf(5.0f * x) / 5.0f);
        case Wave::Bell:
            // Fundamental plus quickly fading upper partials (one slightly inharmonic) for a strike.
            return (sinf(x) + 0.35f * sinf(2.0f * x) * expf(-t / 0.04f) +
                    0.2f * sinf(4.07f * x) * expf(-t / 0.025f)) /
                   1.3f;
        default:
            return sinf(x);
    }
}
} // namespace

uint32_t cueMs(const Cue &cue)
{
    uint32_t total = 0;
    bool first = true;
    for (const auto &step : cue.steps) {
        if (!step.ms)
            continue;
        if (!first)
            total += cue.gapMs;
        first = false;
        total += step.ms;
    }
    return total;
}

const char *waveName(Wave wave)
{
    static const char *const names[] = {"sine", "triangle", "soft_square", "bell"};
    return wave < Wave::Count ? names[static_cast<int>(wave)] : "?";
}

const char *ringName(Ring ring)
{
    static const char *const names[] = {"short", "medium", "long", "hold"};
    return ring < Ring::Count ? names[static_cast<int>(ring)] : "?";
}

void noteName(uint8_t note, char *out, unsigned size)
{
    static const char *const names[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
    if (!out || !size)
        return;
    if (note == kRest || note > 127) {
        snprintf(out, size, "rest");
        return;
    }
    snprintf(out, size, "%s%d", names[note % 12], note / 12 - 1);
}

void CueRenderer::begin(const Cue &cue)
{
    cue_ = cue;
    step_ = -1;
    inGap_ = false;
    rest_ = false;
    position_ = segmentSamples_ = 0;
    active_ = true;
    active_ = nextSegment();
}

bool CueRenderer::nextSegment()
{
    // After a sounded step, a gap comes first if another step follows.
    int next = step_ + 1;
    while (next < kCueSteps && !cue_.steps[next].ms)
        ++next;
    if (next >= kCueSteps)
        return false;
    position_ = 0;
    if (!inGap_ && step_ >= 0 && cue_.gapMs) {
        inGap_ = true;
        segmentSamples_ = kSampleRate * cue_.gapMs / 1000;
        return true;
    }
    inGap_ = false;
    step_ = next;
    segmentSamples_ = kSampleRate * cue_.steps[step_].ms / 1000;
    rest_ = cue_.steps[step_].note == kRest;
    if (!rest_)
        frequency_ = 440.0f * powf(2.0f, (cue_.steps[step_].note - 69) / 12.0f);
    return true;
}

unsigned CueRenderer::render(int16_t *out, unsigned count)
{
    unsigned written = 0;
    while (active_ && written < count) {
        if (position_ >= segmentSamples_) {
            active_ = nextSegment();
            continue;
        }
        if (inGap_ || rest_) {
            out[written++] = 0;
            ++position_;
            continue;
        }
        const float tau = ringSeconds(cue_.ring);
        const float t = static_cast<float>(position_) / kSampleRate;
        float env = tau > 0 ? expf(-t / tau) : 1.0f;
        if (position_ < kAttack)
            env *= static_cast<float>(position_) / kAttack;
        const uint32_t release = segmentSamples_ / 3 < kRelease ? segmentSamples_ / 3 : kRelease;
        const uint32_t left = segmentSamples_ - position_;
        if (left < release)
            env *= static_cast<float>(left) / release;
        float sample = kPeak * env * voice(cue_.wave, kTwoPi * frequency_ * t, t);
        if (sample > 32767.0f)
            sample = 32767.0f;
        else if (sample < -32767.0f)
            sample = -32767.0f;
        out[written++] = static_cast<int16_t>(sample);
        ++position_;
    }
    return written;
}

} // namespace kit_sound
