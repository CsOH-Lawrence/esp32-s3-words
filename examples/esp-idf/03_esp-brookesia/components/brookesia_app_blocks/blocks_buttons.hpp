// SPDX-License-Identifier: MIT
#pragma once
#include <array>
#include <cstdint>

namespace blocks {
// Hardware-independent filtering: input bits are logical pressed states.
class Buttons {
public:
    enum : uint8_t { Left = 1, Right = 2, Rotate = 4 };
    void reset() { initialized_ = false; }
    uint8_t poll(uint8_t pressed, uint32_t now, bool enabled) {
        if (!enabled) { reset(); return 0; }
        if (!initialized_) {
            for (unsigned i = 0; i < keys_.size(); ++i) {
                const bool down = (pressed & (1u << i)) != 0;
                keys_[i] = {down, down, !down, now, now, now};
            }
            initialized_ = true;
            return 0;
        }
        uint8_t events = 0;
        for (unsigned i = 0; i < keys_.size(); ++i) {
            auto &key = keys_[i];
            const bool down = (pressed & (1u << i)) != 0;
            if (down != key.candidate) { key.candidate = down; key.changed = now; }
            if (key.stable != key.candidate && now - key.changed >= 30) {
                key.stable = key.candidate;
                if (!key.stable) key.armed = true;
                else if (key.armed) {
                    events |= static_cast<uint8_t>(1u << i);
                    key.pressed_at = key.repeated_at = now;
                }
            }
            if (i < 2 && key.stable && key.candidate && key.armed &&
                now - key.pressed_at >= 300 && now - key.repeated_at >= 100) {
                events |= static_cast<uint8_t>(1u << i);
                key.repeated_at = now;
            }
        }
        // Opposite directions held together cancel; rotation remains available.
        if (keys_[0].stable && keys_[1].stable) {
            events &= static_cast<uint8_t>(~(Left | Right));
            keys_[0].repeated_at = keys_[1].repeated_at = now;
        }
        return events;
    }
private:
    struct Key {
        bool candidate = false, stable = false, armed = false;
        uint32_t changed = 0, pressed_at = 0, repeated_at = 0;
    };
    std::array<Key, 3> keys_{};
    bool initialized_ = false;
};
}
