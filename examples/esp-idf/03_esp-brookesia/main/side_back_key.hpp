#pragma once
#include <cstdint>
#include <cstring>

namespace navigation {
inline bool ownsSideKey(const char *name) {
    // These apps already poll KEY3 for game movement / answer selection.
    return name && (!std::strcmp(name, "Blocks") || !std::strcmp(name, "Words"));
}

class SideBackKey {
public:
    bool poll(bool pressed, uint32_t now, const void *context, bool enabled) {
        if (!enabled) { initialized_ = false; return false; }
        if (!initialized_ || context_ != context) {
            initialized_ = true;
            context_ = context;
            candidate_ = stable_ = pressed;
            armed_ = !pressed;
            changed_ = now;
            return false;
        }
        if (pressed != candidate_) { candidate_ = pressed; changed_ = now; }
        if (stable_ == candidate_ || uint32_t(now - changed_) < 30) return false;
        stable_ = candidate_;
        if (!stable_) { armed_ = true; return false; }
        const bool fire = armed_;
        armed_ = false;
        return fire;
    }
private:
    const void *context_ = nullptr;
    uint32_t changed_ = 0;
    bool initialized_ = false, candidate_ = false, stable_ = false, armed_ = false;
};
}
