// yap8c - Copyright (C) 2026 yap8c contributors. GPL-3.0-or-later.
#pragma once
#include "machine.h"

namespace yap8c {
void open_api(lua_State *L);
// Functions the heap may point at that are not globals.
extern const void *const api_hidden[];
extern const size_t api_hidden_count;
int api_flip(lua_State *L);
int api_step(lua_State *L);
int api_due(lua_State *L);
int print_continue(lua_State *L);
void open_draw_api(lua_State *L);
enum Request { NOTHING, FLIPPED, RESTART, LOAD, BACK, STOP };
Machine *machine_of(lua_State *L); // valid only while a cart is running
void seed_random(Core &c, uint32_t seed);
struct Running { explicit Running(Machine *m); ~Running(); Machine *was; };
} // namespace yap8c
