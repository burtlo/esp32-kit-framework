#pragma once

#include <cstdint>

/*
 * Cue recipes and the synthesizer that renders them (sound_kit v1), shared by the app and the labs.
 *
 * A cue is up to four notes with a wave, a ring (decay) and a gap between notes. Recipes are
 * synthesized at play time into 16 kHz mono 16-bit PCM, so a cue costs a few bytes and no audio
 * file. An app's sound packs are rows of these recipes.
 *
 * No speaker, task or app code here: callers own the output and decide when a cue plays.
 */
namespace kit_sound
{

constexpr int kCueSteps = 4;
constexpr int kSampleRate = 16000;
// A step with this note is silence for its ms (a rest).
constexpr uint8_t kRest = 0xFF;

enum class Wave : uint8_t { Sine,
                            Triangle,
                            SoftSquare,
                            Bell,
                            Count };
enum class Ring : uint8_t { Short,
                            Medium,
                            Long,
                            Hold,
                            Count };

// A step with ms == 0 is off. note is a MIDI note number (C4 = 60, A4 = 69) or kRest.
struct CueStep {
    uint8_t note;
    uint16_t ms;
};

struct Cue {
    CueStep steps[kCueSteps];
    Wave wave;
    Ring ring;
    uint16_t gapMs;
};

// Total sound length including gaps, in ms. 0 for an empty cue.
uint32_t cueMs(const Cue &cue);

// Short lowercase names, as recipes and docs write them.
const char *waveName(Wave wave);
const char *ringName(Ring ring);
// Writes e.g. "C#5", or "rest", into out.
void noteName(uint8_t note, char *out, unsigned size);

/*
 * Renders one cue a frame at a time, so the caller never holds the whole sound. Plain value
 * type: a speaker worker keeps one and copies nothing else.
 */
class CueRenderer
{
  public:
    void begin(const Cue &cue);
    void stop()
    {
        active_ = false;
    }
    bool active() const
    {
        return active_;
    }
    // Fills up to count samples and returns how many were written; 0 when the cue is over.
    unsigned render(int16_t *out, unsigned count);

  private:
    bool nextSegment();
    Cue cue_{};
    bool active_ = false;
    int step_ = -1;
    bool inGap_ = false;
    bool rest_ = false;
    uint32_t segmentSamples_ = 0;
    uint32_t position_ = 0;
    float frequency_ = 0;
};

} // namespace kit_sound
