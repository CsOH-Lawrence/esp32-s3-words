// SPDX-License-Identifier: MIT
#pragma once
#include <cstddef>
#include <cstdint>

namespace vocab {

class Speaker {
public:
    static Speaker &get();
    bool begin();
    bool ready() const { return dev_ != nullptr; }
    void setVolume(uint8_t volume);
    uint8_t volume() const { return volume_; }
    // Blocking: decodes MP3 into PCM, resamples to the board's 22.05 kHz I2S clock.
    bool playMp3(const uint8_t *data, std::size_t len);

private:
    Speaker() = default;
    void *dev_ = nullptr;
    uint8_t volume_ = 70;
};

}  // namespace vocab
