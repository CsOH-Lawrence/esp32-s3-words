// SPDX-License-Identifier: MIT
#include "blocks_buttons.hpp"
#include "blocks_engine.hpp"
#include <cassert>
#include <iostream>
using blocks::Buttons;

int main() {
    Buttons keys;
    assert(keys.poll(0, 0, true) == 0);
    // A bouncing switch must not move the piece until the press is stable.
    assert(keys.poll(Buttons::Left, 20, true) == 0);
    assert(keys.poll(0, 40, true) == 0);
    assert(keys.poll(Buttons::Left, 60, true) == 0);
    assert(keys.poll(Buttons::Left, 80, true) == 0);
    assert(keys.poll(Buttons::Left, 100, true) == Buttons::Left);
    assert(keys.poll(Buttons::Left, 399, true) == 0);
    assert(keys.poll(Buttons::Left, 400, true) == Buttons::Left);
    assert(keys.poll(Buttons::Left, 499, true) == 0);
    assert(keys.poll(Buttons::Left, 500, true) == Buttons::Left);
    assert(keys.poll(0, 520, true) == 0);
    assert(keys.poll(0, 560, true) == 0);
    assert(keys.poll(Buttons::Left, 580, true) == 0);
    assert(keys.poll(Buttons::Left, 620, true) == Buttons::Left);

    // Rotation fires once per press, regardless of how long PWR is held.
    keys.reset(); keys.poll(0, 0, true);
    keys.poll(Buttons::Rotate, 20, true);
    assert(keys.poll(Buttons::Rotate, 60, true) == Buttons::Rotate);
    for (uint32_t now = 80; now <= 2000; now += 20)
        assert(keys.poll(Buttons::Rotate, now, true) == 0);
    keys.poll(0, 2020, true); keys.poll(0, 2060, true);
    keys.poll(Buttons::Rotate, 2080, true);
    assert(keys.poll(Buttons::Rotate, 2120, true) == Buttons::Rotate);

    // Pause/background and a held key across resume cannot inject an action.
    assert(keys.poll(7, 2140, false) == 0);
    assert(keys.poll(7, 2160, true) == 0);
    for (uint32_t now = 2180; now <= 3000; now += 20)
        assert(keys.poll(7, now, true) == 0);
    keys.poll(0, 3020, true); keys.poll(0, 3060, true);
    keys.poll(Buttons::Right, 3080, true);
    assert(keys.poll(Buttons::Right, 3120, true) == Buttons::Right);

    // Simultaneous opposite directions cancel without suppressing rotation.
    keys.reset(); keys.poll(0, 0, true); keys.poll(7, 20, true);
    assert(keys.poll(7, 60, true) == Buttons::Rotate);
    assert(keys.poll(7, 360, true) == 0);

    // Unsigned tick subtraction remains valid when the 32-bit clock wraps.
    keys.reset(); keys.poll(0, 0xFFFFFFC0u, true);
    keys.poll(Buttons::Left, 0xFFFFFFF0u, true);
    assert(keys.poll(Buttons::Left, 0x18u, true) == Buttons::Left);
    assert(keys.poll(Buttons::Left, 0x144u, true) == Buttons::Left);

    // Feed filtered physical actions into the same game methods as touch.
    keys.reset(); keys.poll(0, 0, true);
    blocks::Engine game; game.reset(123); game.setPaused(false);
    const int x = game.x();
    keys.poll(Buttons::Left, 20, true);
    const auto action = keys.poll(Buttons::Left, 60, true);
    if (action & Buttons::Left) game.move(-1);
    assert(game.x() == x - 1);
    std::cout << "PASS: debounce, repeat timing, one-shot rotation, pause/resume, opposing keys, tick wrap, game movement\n";
}
