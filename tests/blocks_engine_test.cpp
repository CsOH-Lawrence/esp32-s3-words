// SPDX-License-Identifier: MIT
#include "blocks_engine.hpp"
#include <cassert>
#include <iostream>
#include <set>
using blocks::Engine;
namespace blocks {
struct EngineTestAccess {
    static void piece(Engine &g, int type, int x, int y, int rotation = 0) {
        g.type_ = type; g.x_ = x; g.y_ = y; g.rotation_ = rotation; g.paused_ = false; g.over_ = false;
    }
    static Engine::Board &board(Engine &g) { return g.board_; }
    static void lines(Engine &g, int value) { g.lines_ = value; }
    static int take(Engine &g) { return g.take(); }
};
}
using Access = blocks::EngineTestAccess;
int count(uint16_t value) { int n = 0; while(value) { n += value & 1; value >>= 1; } return n; }
int main() {
    // Every piece always consists of four cells, including after rotation.
    for (int t = 0; t < 7; ++t) for (int r = 0; r < 4; ++r) assert(count(Engine::shape(t, r)) == 4);
    Engine g; g.reset(123);
    const int initialX = g.x(); const int initialY = g.y();
    assert(!g.move(-1)); assert(!g.rotate()); assert(!g.step()); g.drop();
    assert(g.x() == initialX && g.y() == initialY && g.score() == 0);
    Access::piece(g, 1, 3, 0); const int landing = g.ghostY(); g.drop();
    assert(landing == 18); assert(g.score() == 36);
    assert(g.board()[19][4] == 2 && g.board()[18][5] == 2);
    // Single-line clear keeps the surviving part and shifts it down once.
    g.reset(1); auto &b = Access::board(g); b[19].fill(7); b[19][4] = b[19][5] = 0;
    Access::piece(g, 1, 3, 18); g.step();
    assert(g.lines() == 1 && g.score() == 100);
    assert(g.board()[19][4] == 2 && g.board()[19][5] == 2 && g.board()[18][4] == 0);
    // Four-line clear, including row zero-fill, and scoring across a level boundary.
    g.reset(2); auto &four = Access::board(g);
    for (int y = 16; y < 20; ++y) { four[y].fill(3); four[y][4] = 0; }
    Access::lines(g, 9); Access::piece(g, 0, 2, 16, 1); g.step();
    assert(g.lines() == 13 && g.level() == 2 && g.score() == 800);
    for (auto &row : g.board()) for (auto cell : row) assert(cell == 0);
    // Cannot pass through walls or settled cells.
    g.reset(3); Access::piece(g, 1, -1, 2); assert(!g.move(-1));
    Access::board(g)[2][2] = 1; assert(!g.move(1));
    // Rotation next to a wall applies a legal kick.
    g.reset(4); Access::piece(g, 0, -2, 5, 1); assert(g.fits(g.x(), g.y(), g.rotation()));
    assert(g.rotate()); assert(g.fits(g.x(), g.y(), g.rotation()));
    // Top-out never writes a negative board index or a partial piece.
    g.reset(5); Access::board(g)[1][4] = 1; Access::piece(g, 1, 3, -1);
    const auto before = g.board(); g.step(); assert(g.over()); assert(g.board() == before);
    // Each seven-bag contains all seven piece types exactly once.
    g.reset(6); for (int i = 0; i < 5; ++i) Access::take(g); // consume the remainder of the first bag
    for (int batch = 0; batch < 100; ++batch) {
        std::set<int> seen; for (int i = 0; i < 7; ++i) seen.insert(Access::take(g)); assert(seen.size() == 7);
    }
    // Paused state freezes even a filled board.
    g.reset(7); g.setPaused(true); const auto frozen = g.board(); g.drop(); g.step();
    assert(g.board() == frozen && g.score() == 0);
    // Long deterministic input sequence checks collision and board invariants.
    uint32_t random = 0x12345678;
    for (int game = 0; game < 100; ++game) {
        g.reset(game + 1); g.setPaused(false);
        for (int i = 0; i < 1000 && !g.over(); ++i) {
            random = random * 1664525u + 1013904223u;
            switch ((random >> 24) % 6) {
            case 0: g.move(-1); break; case 1: g.move(1); break;
            case 2: g.rotate(); break; case 3: g.drop(); break;
            default: g.step(); break;
            }
            if (!g.over()) assert(g.fits(g.x(), g.y(), g.rotation()));
            for (auto &row : g.board()) for (auto cell : row) assert(cell <= 7);
            assert(g.score() >= 0 && g.interval() >= 100);
        }
    }
    std::cout << "PASS: pieces, pause, ghost/drop, collisions, wall kicks, 1/4-line clears, scoring, top-out, 7-bag and 100 simulated games\n";
}
