// SPDX-License-Identifier: MIT
#pragma once
#include <algorithm>
#include <array>
#include <cstdint>

namespace blocks {
// Platform independent rules; the LVGL app and native tests use this exact engine.
class Engine {
public:
    static constexpr int Width = 10, Height = 20;
    using Board = std::array<std::array<uint8_t, Width>, Height>;
    void reset(uint32_t seed) {
        board_ = {}; rng_ = seed ? seed : 1; bag_index_ = 7;
        score_ = lines_ = 0; over_ = false; paused_ = true;
        next_ = take(); spawn();
    }
    static uint16_t shape(int type, int rotation) {
        constexpr uint16_t masks[] = {0x00f0, 0x0066, 0x0072, 0x0036, 0x0063, 0x0071, 0x0074};
        if (type < 0 || type > 6) return 0;
        uint16_t mask = masks[type];
        const int size = type == 0 ? 4 : 3;
        if (type == 1) return mask;
        for (int r = 0; r < (rotation & 3); ++r) {
            uint16_t rotated = 0;
            for (int y = 0; y < size; ++y)
                for (int x = 0; x < size; ++x)
                    if (mask & (1u << (y * 4 + x)))
                        rotated |= static_cast<uint16_t>(1u << (x * 4 + size - 1 - y));
            mask = rotated;
        }
        return mask;
    }
    bool fits(int x, int y, int rotation) const {
        auto mask = shape(type_, rotation);
        for (int row = 0; row < 4; ++row) for (int col = 0; col < 4; ++col) {
            if (!(mask & (1u << (row * 4 + col)))) continue;
            const int bx = x + col, by = y + row;
            if (bx < 0 || bx >= Width || by >= Height) return false;
            if (by >= 0 && board_[by][bx]) return false;
        }
        return true;
    }
    bool move(int dx) {
        if (!active() || !fits(x_ + dx, y_, rotation_)) return false;
        x_ += dx; return true;
    }
    bool rotate() {
        if (!active()) return false;
        const int target = (rotation_ + 1) & 3;
        // Simple wall/floor kicks, intentionally not a claim of full SRS support.
        constexpr int offsets[][2] = {{0,0},{-1,0},{1,0},{-2,0},{2,0},{0,-1},{0,-2}};
        for (auto &offset : offsets) {
            if (fits(x_ + offset[0], y_ + offset[1], target)) {
                x_ += offset[0]; y_ += offset[1]; rotation_ = target; return true;
            }
        }
        return false;
    }
    bool step(bool manual = false) {
        if (!active()) return false;
        if (fits(x_, y_ + 1, rotation_)) { ++y_; if (manual) ++score_; }
        else lock();
        return true;
    }
    void drop() {
        if (!active()) return;
        const int landing = ghostY(); score_ += 2 * (landing - y_); y_ = landing; lock();
    }
    int ghostY() const {
        int y = y_; while (fits(x_, y + 1, rotation_)) ++y; return y;
    }
    void setPaused(bool value) { paused_ = value; }
    bool active() const { return !over_ && !paused_; }
    bool paused() const { return paused_; }
    bool over() const { return over_; }
    int x() const { return x_; } int y() const { return y_; }
    int type() const { return type_; } int rotation() const { return rotation_; }
    int next() const { return next_; } int score() const { return score_; }
    int lines() const { return lines_; } int level() const { return lines_ / 10 + 1; }
    int interval() const { return std::max(100, 750 - (level() - 1) * 55); }
    const Board &board() const { return board_; }
private:
    friend struct EngineTestAccess;
    uint32_t random() { rng_ ^= rng_ << 13; rng_ ^= rng_ >> 17; rng_ ^= rng_ << 5; return rng_; }
    int take() {
        if (bag_index_ == 7) {
            for (int i = 0; i < 7; ++i) bag_[i] = i;
            for (int i = 6; i > 0; --i) std::swap(bag_[i], bag_[random() % (i + 1)]);
            bag_index_ = 0;
        }
        return bag_[bag_index_++];
    }
    void spawn() {
        type_ = next_; next_ = take(); x_ = 3; y_ = -1; rotation_ = 0;
        if (!fits(x_, y_, rotation_)) over_ = true;
    }
    void lock() {
        const auto mask = shape(type_, rotation_);
        // Top-out is checked before touching the board, so no partial piece is stored.
        for (int row = 0; row < 4; ++row) for (int col = 0; col < 4; ++col)
            if ((mask & (1u << (row * 4 + col))) && y_ + row < 0) { over_ = true; return; }
        for (int row = 0; row < 4; ++row) for (int col = 0; col < 4; ++col)
            if (mask & (1u << (row * 4 + col))) board_[y_ + row][x_ + col] = static_cast<uint8_t>(type_ + 1);
        int write = Height - 1, cleared = 0;
        for (int read = Height - 1; read >= 0; --read) {
            bool full = true;
            for (auto cell : board_[read]) if (!cell) { full = false; break; }
            if (full) ++cleared;
            else board_[write--] = board_[read];
        }
        while (write >= 0) board_[write--].fill(0);
        constexpr int points[] = {0, 100, 300, 500, 800};
        score_ += points[cleared] * level(); lines_ += cleared; spawn();
    }
    Board board_{};
    std::array<int, 7> bag_{};
    uint32_t rng_ = 1;
    int bag_index_ = 7, type_ = 0, next_ = 0, x_ = 3, y_ = -1, rotation_ = 0;
    int score_ = 0, lines_ = 0;
    bool paused_ = true, over_ = false;
};
} // namespace blocks
