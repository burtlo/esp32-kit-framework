// Sound kit v1 host checks, built 32-bit like the app's host tests.
#include "kit_sound.hpp"

#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

using namespace kit_sound;

namespace
{
constexpr CueStep kOff = {48, 0};

std::vector<int16_t> renderAll(const Cue &cue)
{
    std::vector<int16_t> out;
    CueRenderer renderer;
    renderer.begin(cue);
    int16_t frame[320];
    for (;;) {
        const unsigned n = renderer.render(frame, 320);
        if (!n)
            break;
        out.insert(out.end(), frame, frame + n);
    }
    assert(!renderer.active());
    return out;
}

uint32_t samples(uint32_t ms)
{
    return static_cast<uint32_t>(kSampleRate) * ms / 1000;
}

bool silentRange(const std::vector<int16_t> &pcm, uint32_t from, uint32_t to)
{
    for (uint32_t i = from; i < to; ++i)
        if (pcm[i] != 0)
            return false;
    return true;
}

void lengthMatchesTheRecipe()
{
    const Cue cue = {{{72, 90}, {76, 90}, {79, 260}, kOff}, Wave::Bell, Ring::Medium, 30};
    assert(cueMs(cue) == 90 + 30 + 90 + 30 + 260);
    assert(renderAll(cue).size() == samples(cueMs(cue)));
    const Cue empty = {{kOff, kOff, kOff, kOff}, Wave::Sine, Ring::Short, 40};
    assert(cueMs(empty) == 0 && renderAll(empty).empty());
}

void gapsAndRestsAreSilence()
{
    const Cue cue = {{{69, 100}, {kRest, 50}, {69, 100}, kOff}, Wave::Sine, Ring::Hold, 20};
    const auto pcm = renderAll(cue);
    assert(pcm.size() == samples(100 + 20 + 50 + 20 + 100));
    assert(!silentRange(pcm, samples(10), samples(90)));                 // First note sounds.
    assert(silentRange(pcm, samples(100), samples(100 + 20 + 50 + 20))); // Gap, rest, gap.
    assert(!silentRange(pcm, samples(200), samples(280)));               // Second note sounds.
}

void notesRampInAndOut()
{
    const Cue cue = {{{69, 200}, kOff, kOff, kOff}, Wave::Sine, Ring::Hold, 0};
    const auto pcm = renderAll(cue);
    assert(pcm.front() == 0);            // Attack starts from silence: no click.
    assert(std::abs(pcm.back()) < 2000); // Release ends near silence.
    int peak = 0;
    for (int16_t s : pcm)
        peak = std::abs(s) > peak ? std::abs(s) : peak;
    assert(peak > 20000 && peak <= 32767);
}

void namesMatchLab21Recipes()
{
    char note[8];
    noteName(60, note, sizeof(note));
    assert(!std::strcmp(note, "C4"));
    noteName(73, note, sizeof(note));
    assert(!std::strcmp(note, "C#5"));
    noteName(kRest, note, sizeof(note));
    assert(!std::strcmp(note, "rest"));
    assert(!std::strcmp(waveName(Wave::SoftSquare), "soft_square"));
    assert(!std::strcmp(ringName(Ring::Hold), "hold"));
    assert(!std::strcmp(waveName(Wave::Count), "?"));
}
} // namespace

int main()
{
    lengthMatchesTheRecipe();
    gapsAndRestsAreSilence();
    notesRampInAndOut();
    namesMatchLab21Recipes();
    std::puts("kit_sound_test ok");
    return 0;
}
