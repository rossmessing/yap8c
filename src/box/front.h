// yap8c - Copyright (C) 2026 yap8c contributors. GPL-3.0-or-later.
// What the two sides of the box see of each other: guest.cpp is inside, box.cpp outside. Plain numbers of fixed size.
#pragma once
#include <cstdint>

namespace yap8c {
struct Front {
    // From outside, before each tick
    uint8_t input[8];
    uint8_t keys[32];
    int32_t mouse_x, mouse_y, mouse_buttons, mouse_wheel;
    uint32_t boost, spread, swapped, own_clock;
    uint32_t quit; // the cart asked to be closed. Stays until outside says no
    // From inside, after each call
    uint32_t ticks, frames, dropped, finished, time60, seed;
    uint32_t used;                  // bytes of the block that a state has to hold
    uint32_t heard_count;
    char name[128];
    uint32_t error, error_size, output, output_size; // where in the box, and how long
    uint32_t block, ram_at, heard_at, picture;
};
} // namespace yap8c
