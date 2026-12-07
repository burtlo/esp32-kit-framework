#include "kit_lab_audio.hpp"

#include "kit_board.hpp"

#include "esp_codec_dev.h"
#include "esp_heap_caps.h"
#include "esp_log.h"

#include <algorithm>
#include <cstdlib>

namespace kit_lab_audio
{

namespace
{

const char *kTag = "kit_lab_audio";
constexpr size_t kBlock = 320;        /* 20 ms */
constexpr float kInputGainDb = 42.0f; /* the level measured for recorded voice */

/* kit_board::microphone() and speaker() make a new codec device on each call, so keep one of each. */
esp_codec_dev_handle_t s_mic = nullptr;
esp_codec_dev_handle_t s_speaker = nullptr;

esp_codec_dev_sample_info_t format()
{
    esp_codec_dev_sample_info_t info = {};
    info.sample_rate = kSampleRate;
    info.channel = 1;
    info.bits_per_sample = 16;
    return info;
}

} /* namespace */

void release(Clip &clip)
{
    heap_caps_free(clip.samples);
    clip.samples = nullptr;
    clip.count = 0;
}

bool record(Clip &clip, int maxSeconds, const std::atomic<bool> &stop, std::atomic<int> *level)
{
    release(clip);
    if (s_mic == nullptr)
        s_mic = kit_board::microphone();
    if (s_mic == nullptr) {
        ESP_LOGE(kTag, "LAB_FAILED stage=mic reason=no_device");
        return false;
    }
    const size_t capacity = static_cast<size_t>(maxSeconds) * kSampleRate;
    clip.samples = static_cast<int16_t *>(heap_caps_malloc(capacity * sizeof(int16_t), MALLOC_CAP_SPIRAM));
    if (clip.samples == nullptr) {
        ESP_LOGE(kTag, "LAB_FAILED stage=mic reason=memory");
        return false;
    }
    esp_codec_dev_sample_info_t info = format();
    if (esp_codec_dev_open(s_mic, &info) != ESP_CODEC_DEV_OK) {
        ESP_LOGE(kTag, "LAB_FAILED stage=mic reason=open");
        release(clip);
        return false;
    }
    esp_codec_dev_set_in_mute(s_mic, false);
    esp_codec_dev_set_in_gain(s_mic, kInputGainDb);
    bool ok = true;
    while (!stop.load() && clip.count + kBlock <= capacity) {
        int16_t *block = clip.samples + clip.count;
        if (esp_codec_dev_read(s_mic, block, kBlock * sizeof(int16_t)) != ESP_CODEC_DEV_OK) {
            ok = false;
            break;
        }
        clip.count += kBlock;
        if (level != nullptr) {
            int peak = 0;
            for (size_t i = 0; i < kBlock; ++i)
                peak = std::max(peak, std::abs(static_cast<int>(block[i])));
            level->store(peak);
        }
    }
    esp_codec_dev_close(s_mic);
    if (level != nullptr)
        level->store(0);
    return ok;
}

bool play(const int16_t *samples, size_t count, int volume, const std::atomic<bool> &stop)
{
    if (s_speaker == nullptr)
        s_speaker = kit_board::speaker();
    if (s_speaker == nullptr) {
        ESP_LOGE(kTag, "LAB_FAILED stage=speaker reason=no_device");
        return false;
    }
    esp_codec_dev_sample_info_t info = format();
    if (esp_codec_dev_open(s_speaker, &info) != ESP_CODEC_DEV_OK) {
        ESP_LOGE(kTag, "LAB_FAILED stage=speaker reason=open");
        return false;
    }
    esp_codec_dev_set_out_vol(s_speaker, volume);
    bool ok = true;
    for (size_t at = 0; at < count && !stop.load(); at += kBlock) {
        const size_t n = std::min(kBlock, count - at);
        if (esp_codec_dev_write(s_speaker, const_cast<int16_t *>(samples + at), n * sizeof(int16_t)) !=
            ESP_CODEC_DEV_OK) {
            ok = false;
            break;
        }
    }
    /* A short tail of silence so the last block is not cut by the close. */
    int16_t silence[kBlock] = {};
    esp_codec_dev_write(s_speaker, silence, sizeof(silence));
    esp_codec_dev_close(s_speaker);
    return ok;
}

} /* namespace kit_lab_audio */
