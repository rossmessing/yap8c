// yap8c - Copyright (C) 2026 yap8c contributors. GPL-3.0-or-later.
// The side of the box that is inside: compiled to WebAssembly along with the machine, and from there to C, by tools/make_box.py.
// Whatever goes wrong here, by a damaged or malicious save state for example, stays in the box's own memory.
#include "front.h"
#include "../machine.h"
#include <cstring>
#include <memory>
#include <string>
using namespace yap8c;

#define FROM_OUTSIDE(name) extern "C" __attribute__((import_module("env"), import_name(#name)))
#define INSIDE(name) extern "C" __attribute__((export_name(#name)))
FROM_OUTSIDE(host_read) int host_read(const char *name, int size);     // bytes, or -1
FROM_OUTSIDE(host_take) void host_take(char *to);                      // those bytes
FROM_OUTSIDE(host_find) int host_find(const char *name, int size, uint8_t *bytes);
FROM_OUTSIDE(host_keep) int host_keep(const char *name, int size, const uint8_t *bytes);
FROM_OUTSIDE(host_seen) void host_seen(uint8_t *buttons);

static Front s_front;
static std::unique_ptr<Machine> s_machine;
static std::unique_ptr<Cart> s_cart;
static std::string s_buffer, s_error; // s_error: why there is no cart
static uint16_t s_picture[128 * 128];

static uint32_t at(const void *p) { return uint32_t(reinterpret_cast<uintptr_t>(p)); }

static void show()
{
    Front &f = s_front;
    const std::string &e = s_machine && s_error.empty() ? s_machine->error : s_error;
    f.error = at(e.data()); f.error_size = uint32_t(e.size());
    if (!s_machine) return;
    const Core &c = s_machine->core();
    f.quit = c.quit;
    f.boost = c.boost; f.spread = c.spread; f.swapped = c.swapped;
    f.mouse_x = c.mouse_x; f.mouse_y = c.mouse_y;
    f.ticks = c.ticks; f.frames = c.frames; f.dropped = c.dropped; f.finished = c.finished; f.time60 = c.time60; f.seed = s_machine->seed;
    f.used = c.arena.high;
    f.heard_count = c.heard_count;
    std::memcpy(f.name, c.name, sizeof f.name);
    f.output = at(s_machine->output.data()); f.output_size = uint32_t(s_machine->output.size());
    f.block = at(&c); f.ram_at = at(c.ram); f.heard_at = at(c.heard); f.picture = at(s_picture);
}

INSIDE(box_front) Front *box_front() { return &s_front; }
INSIDE(box_buffer) char *box_buffer(int size) { s_buffer.assign(size_t(size), 0); return &s_buffer[0]; }

// The buffer holds the cart's name and its file. 0: can't be read, 1: there is something wrong with its code, 2: fine
INSIDE(box_load) int box_load(int name_size, uint32_t seed)
{
    static const ReadFile read = [](const std::string &name, std::string &data) {
        const int n = host_read(name.data(), int(name.size()));
        if (n < 0) return false;
        data.assign(size_t(n), 0);
        host_take(&data[0]);
        return true;
    };
    s_error.clear();
    s_cart = std::make_unique<Cart>();
    const std::string name = s_buffer.substr(0, size_t(name_size)), data = s_buffer.substr(size_t(name_size));
    std::string().swap(s_buffer);
    if (!parse_cart(data, name, read, *s_cart, s_error)) { show(); return 0; }
    s_error.clear();
    s_machine = std::make_unique<Machine>();
    s_machine->read = read;
    s_machine->seed = seed;
    s_machine->find_saved = [](const std::string &n, uint8_t *bytes) { show(); return Machine::Found(host_find(n.data(), int(n.size()), bytes)); };
    s_machine->keep_saved = [](const std::string &n, const uint8_t *bytes) { return host_keep(n.data(), int(n.size()), bytes) != 0; };
    s_machine->seen = [](uint8_t *buttons) { show(); host_seen(buttons); };
    const bool ok = s_machine->load(*s_cart);
    show();
    return ok ? 2 : 1;
}

INSIDE(box_reset) void box_reset() { s_machine->own_clock = s_front.own_clock; s_machine->load(*s_cart); show(); }

INSIDE(box_tick) void box_tick()
{
    Core &c = s_machine->core();
    const Front &f = s_front;
    std::memcpy(c.input, f.input, sizeof c.input);
    std::memcpy(c.keys, f.keys, sizeof c.keys);
    c.mouse_x = f.mouse_x; c.mouse_y = f.mouse_y; c.mouse_buttons = f.mouse_buttons; c.mouse_wheel = f.mouse_wheel;
    s_machine->set_boost(f.boost);
    s_machine->set_spread(f.spread);
    c.swapped = f.swapped;
    c.quit = f.quit;
    s_machine->own_clock = f.own_clock;
    s_machine->tick();
    s_machine->video(s_picture, 128);
    show();
}

INSIDE(box_type) void box_type(int c) { s_machine->type(c); }
INSIDE(box_said) void box_said() { s_machine->output.clear(); s_machine->error.clear(); show(); } // outside has read them
INSIDE(box_store) void box_store() { s_machine->store_now(); }
INSIDE(box_forget) void box_forget() { s_machine->forget_saves(); }

// A state is copied into the block from outside, between these two. The buffer holds its first part.
INSIDE(box_accepts) int box_accepts(uint32_t used)
{
    return s_buffer.size() >= sizeof(Core) && s_machine->accept(s_buffer.data(), used);
}
INSIDE(box_core_size) uint32_t box_core_size() { return sizeof(Core); }
INSIDE(box_accepted) void box_accepted(uint32_t used, uint32_t before)
{
    if (before > used) std::memset(reinterpret_cast<char *>(&s_machine->core()) + used, 0, before - used);
    show();
}

// For errors in Lua: see ldo.c. The outside calls this while it keeps the way back.
INSIDE(box_call) void box_call(void (*f)(void *, void *), void *L, void *ud) { f(L, ud); }
