// SPDX-License-Identifier: MIT
#include "vocab_audio.hpp"

#include <cstring>

#include "bsp/esp-bsp.h"
#include "esp_codec_dev.h"
#include "esp_heap_caps.h"
#include "esp_log.h"

#define MINIMP3_IMPLEMENTATION
#include "minimp3.h"
#undef MINIMP3_IMPLEMENTATION
#include "music_stream.hpp"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <new>

namespace vocab {
namespace {
constexpr const char *Tag = "VocabAudio";
constexpr int TargetRate = 22050;
constexpr std::size_t PcmCapacity = 22050 * 12;  // 12 s mono, plenty for one word

int16_t *pcmBuffer() {
    static int16_t *buffer = nullptr;
    if (!buffer) {
        buffer = static_cast<int16_t *>(heap_caps_malloc(PcmCapacity * sizeof(int16_t), MALLOC_CAP_SPIRAM));
        if (!buffer) buffer = static_cast<int16_t *>(heap_caps_malloc(PcmCapacity * sizeof(int16_t), MALLOC_CAP_8BIT));
    }
    return buffer;
}
}  // namespace

Speaker &Speaker::get() {
    static Speaker speaker;
    return speaker;
}

bool Speaker::begin() {
    std::lock_guard<std::recursive_mutex> lock(audioLock_);
    if (dev_) return true;
    esp_codec_dev_handle_t dev = bsp_audio_codec_speaker_init();
    if (!dev) {
        ESP_LOGW(Tag, "speaker codec init failed");
        return false;
    }
    esp_codec_dev_set_out_vol(dev, volume_);
    dev_ = dev;
    ESP_LOGI(Tag, "speaker ready (ES8311, %d Hz)", TargetRate);
    return true;
}

void Speaker::setVolume(uint8_t volume) {
    if (volume > 100) volume = 100;
    volume_ = volume;
    std::unique_lock<std::recursive_mutex> lock(audioLock_,std::try_to_lock);
    if (lock && dev_) esp_codec_dev_set_out_vol(static_cast<esp_codec_dev_handle_t>(dev_.load()), volume);
}

bool Speaker::playMp3(const uint8_t *data, std::size_t len) {
    std::lock_guard<std::recursive_mutex> lock(audioLock_);
    if (!dev_ || !data || len < 64) return false;
    int16_t *pcm = pcmBuffer();
    if (!pcm) return false;

    static mp3dec_t decoder;
    mp3dec_init(&decoder);
    std::size_t offset = 0;
    std::size_t outCount = 0;
    int rate = 0;
    double position = 0;
    static mp3d_sample_t frame[MINIMP3_MAX_SAMPLES_PER_FRAME];  // ~9 KB, keep it off the task stack

    while (offset + 4 < len && outCount + 4 < PcmCapacity) {
        mp3dec_frame_info_t info{};
        const int samples = mp3dec_decode_frame(&decoder, data + offset, static_cast<int>(len - offset), frame, &info);
        if (info.frame_bytes <= 0) break;
        offset += static_cast<std::size_t>(info.frame_bytes);
        if (samples <= 0) continue;
        if (rate == 0) rate = info.hz;
        const int channels = info.channels;

        if (rate == TargetRate) {
            for (int i = 0; i < samples && outCount < PcmCapacity; ++i) {
                int32_t v = frame[i * channels];
                if (channels == 2) v = (v + frame[i * channels + 1]) / 2;
                pcm[outCount++] = static_cast<int16_t>(v);
            }
        } else {
            // Linear resampler; the board's I2S clock is fixed at 22.05 kHz.
            const double step = static_cast<double>(rate) / TargetRate;
            while (position < samples - 1 && outCount < PcmCapacity) {
                const int idx = static_cast<int>(position);
                const double frac = position - idx;
                auto sampleAt = [&](int i) {
                    int32_t v = frame[i * channels];
                    if (channels == 2) v = (v + frame[i * channels + 1]) / 2;
                    return static_cast<double>(v);
                };
                const double value = sampleAt(idx) * (1.0 - frac) + sampleAt(idx + 1) * frac;
                pcm[outCount++] = static_cast<int16_t>(value);
                position += step;
            }
            position -= samples;
            if (position < 0) position = 0;
        }
    }

    if (outCount < 256) {
        ESP_LOGW(Tag, "decode produced %u samples (rate %d)", static_cast<unsigned>(outCount), rate);
        return false;
    }

    esp_codec_dev_sample_info_t fs{};
    fs.bits_per_sample = 16;
    fs.channel = 1;
    fs.channel_mask = 0;
    fs.sample_rate = TargetRate;
    fs.mclk_multiple = 256;
    auto codec = static_cast<esp_codec_dev_handle_t>(dev_.load());
    esp_codec_dev_set_out_vol(codec, volume_);
    esp_err_t err = esp_codec_dev_open(codec, &fs);
    if (err != ESP_OK) {
        ESP_LOGW(Tag, "codec open failed: %s", esp_err_to_name(err));
        return false;
    }
    const std::size_t bytes = outCount * sizeof(int16_t);
    std::size_t sent = 0;
    while (sent < bytes) {
        const std::size_t chunk = (bytes - sent) > 8192 ? 8192 : (bytes - sent);
        if (esp_codec_dev_write(codec, pcm + sent / 2, chunk) != ESP_OK) break;
        sent += chunk;
    }
    esp_codec_dev_close(codec);
    ESP_LOGI(Tag, "played %u samples @%d Hz (source %d Hz)", static_cast<unsigned>(outCount), TargetRate, rate);
    return sent == bytes;
}

bool Speaker::playFile(const std::string &path, unsigned ticket) {
    std::lock_guard<std::recursive_mutex> lock(audioLock_);
    if (generation != ticket || !begin()) return false;
    FILE *file = fopen(path.c_str(), "rb");
    if (!file) return false;
    auto memory = heap_caps_malloc(sizeof(music::Stream), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (!memory) { fclose(file); return false; }
    auto stream = new (memory) music::Stream;
    esp_codec_dev_sample_info_t fmt{};
    fmt.sample_rate = TargetRate;
    fmt.bits_per_sample = 16;
    fmt.channel = 1;
    fmt.mclk_multiple = 256;
    auto codec = static_cast<esp_codec_dev_handle_t>(dev_.load());
    esp_codec_dev_set_out_vol(codec, volume_);
    bool ok = false;
    uint64_t samples = 0;
    if (esp_codec_dev_open(codec, &fmt) == ESP_OK) {
        ok = stream->decode(file, [&] {
            while (generation == ticket && paused) vTaskDelay(pdMS_TO_TICKS(40));
            return generation == ticket;
        }, [&](int16_t *data, size_t n) {
            if (generation != ticket || esp_codec_dev_write(codec, data, n * 2) != ESP_OK) return false;
            samples += n;
            seconds = samples / TargetRate;
            return true;
        });
        esp_codec_dev_close(codec);
    }
    stream->~Stream();
    heap_caps_free(memory);
    fclose(file);
    return ok;
}
}  // namespace vocab
