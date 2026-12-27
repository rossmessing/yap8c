// yap8c - Copyright (C) 2026 yap8c contributors. GPL-3.0-or-later.
#pragma once
#include <cstdint>
// How PICO-8 paces frames, in its virtual CPU cycles. All measured on PICO-8 0.2.7: when a new version comes out, run
// tools/timing_check.p8 in it first, then tools/check_costs.sh and tools/check_pace.py against it, and the start test, whose expected answers are PICO-8's.
// Costs that belong to one function are next to it, in api.cpp, api_draw.cpp and draw.cpp. Those of Lua's instructions
// are the table yap8c_opcost in z8lua.
namespace yap8c::timing {

constexpr uint32_t CYCLES_PER_SECOND = 8u << 20;

// What PICO-8's own loop costs beyond ours. 30 and 60 frames a second differ, and so do slow frames (two updates, one picture).
struct Loop {
    int update, update_slow; // before the first update of a frame
    int first;               // ... and this much more in a cart's first frame
    int second_update;       // before the other update of a slow frame
    int flip, flip_slow;     // at the end of a frame
    int due, due_slow;       // when it is time to draw
    int whole;               // of the last update's work, what doesn't count towards a frame that is too long
};
constexpr Loop AT_30 = {124, 154, 41, -10, 130, 132, 52, 50, 24};
constexpr Loop AT_60 = {48, 86, 51, -6, 131, 132, 52, 52, 23};
constexpr const Loop &loop(uint32_t fps) { return fps == 60 ? AT_60 : AT_30; }
constexpr int NO_UPDATE = 26, NO_UPDATE_SLOW = -9; // a cart that only has _draw

// A frame is too long when it goes over its budget. After a slow one, this part of the budget is enough.
constexpr uint32_t slow_limit(uint32_t budget) { return budget - budget / 200 * 3; }

constexpr uint32_t CART_START = 317;   // on the clock when a cart's code begins
// Between a cart's own code and its first update, when the cart has this many constants: up to 14 of them are loaded one by one.
constexpr int loop_start(int constants) { return constants < 225 ? 0 : constants > 253 ? 28 : (constants - 225) / 2 * 2; }
constexpr uint32_t AFTER_FLIP = 2;     // ... and after the cart's own flip()
constexpr uint32_t NEXT_THIRTIETH = 4; // in long work outside _update and _draw: from where our cart stops to where PICO-8's next 1/30 s begins

} // namespace yap8c::timing
