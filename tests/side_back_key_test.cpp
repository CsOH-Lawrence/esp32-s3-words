#include "side_back_key.hpp"
#include <cassert>
#include <iostream>
int main() {
    navigation::SideBackKey k;
    int app1 = 0, app2 = 0;
    assert(navigation::ownsSideKey("Blocks"));
    assert(navigation::ownsSideKey("Words"));
    for (auto name : {"Physics", "Chemistry", "Calculator", "Equations", "Graph", "Squareline"})
        assert(!navigation::ownsSideKey(name));
    assert(!k.poll(false, 0, &app1, true));
    assert(!k.poll(true, 20, &app1, true));
    assert(!k.poll(false, 30, &app1, true));
    assert(!k.poll(true, 40, &app1, true));
    assert(!k.poll(true, 60, &app1, true));
    assert(k.poll(true, 80, &app1, true));
    for (uint32_t t = 100; t < 2000; t += 20) assert(!k.poll(true, t, &app1, true));
    // An app switch while held must not back out of the new app.
    assert(!k.poll(true, 2000, &app2, true));
    assert(!k.poll(true, 2100, &app2, true));
    assert(!k.poll(false, 2120, &app2, true));
    assert(!k.poll(false, 2160, &app2, true));
    assert(!k.poll(true, 2180, &app2, true));
    assert(k.poll(true, 2220, &app2, true));
    // Reserved app / desktop -> enabled app requires release after a held key.
    assert(!k.poll(true, 2240, &app2, false));
    assert(!k.poll(true, 2260, &app2, true));
    assert(!k.poll(true, 3000, &app2, true));
    assert(!k.poll(false, 3020, &app2, true));
    assert(!k.poll(false, 3060, &app2, true));
    assert(!k.poll(true, 3080, &app2, true));
    assert(k.poll(true, 3120, &app2, true));
    navigation::SideBackKey wrap;
    assert(!wrap.poll(false, 0xffffffc0u, &app1, true));
    assert(!wrap.poll(true, 0xfffffff0u, &app1, true));
    assert(wrap.poll(true, 0x18u, &app1, true));
    std::cout << "PASS: ownership, debounce, one action per hold, app switches, disabled/resume, tick wrap\n";
}
