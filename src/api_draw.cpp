// yap8c - Copyright (C) 2026 yap8c contributors. GPL-3.0-or-later.
// Drawing, map, input and system functions as carts see them.
#include "api.h"
#include "charset.h"
#include "draw.h"
#include "yap8c_memory.h"
#include "yap8c_num.h"
#include "lua.h"
#include "lauxlib.h"
#include "lstate.h"
#include <algorithm>
#include <cstring>
#include <ctime>

namespace yap8c {

static Core &core() { return machine_of(nullptr)->core(); }
static uint8_t *ram() { return core().ram; }
static void charge(lua_State *L, int cycles) { G(L)->cpu += uint32_t(cycles); }
static bool given(lua_State *L, int i) { return !lua_isnoneornil(L, i); }
// Most functions count their arguments: a nil that is passed means 0, not the default.
static bool passed(lua_State *L, int i) { return i <= lua_gettop(L); }
static int32_t bits(lua_State *L, int i) { return lua_tonumber(L, i).bits(); }
static int integer(lua_State *L, int i, int otherwise = 0) { return given(L, i) ? bits(L, i) >> 16 : otherwise; }
static Ink ink(lua_State *L, Draw &d, int i) { return passed(L, i) ? d.ink(bits(L, i)) : d.ink(); }
static void push_bits(lua_State *L, int32_t v) { lua_pushnumber(L, z8::fix32::frombits(v)); }

// ---- shapes ----

static int g_cls(lua_State *L) { charge(L, Draw(ram()).cls(integer(L, 1))); return 0; }

static int g_pset(lua_State *L)
{
    if (!passed(L, 2)) { lua_pushinteger(L, 0); return 1; }
    Draw d(ram());
    const Ink k = ink(L, d, 3);
    d.dot(d.across(integer(L, 1)), d.down(integer(L, 2)), k);
    lua_pushinteger(L, 0); // as PICO-8 does
    return 1;
}

static int g_pget(lua_State *L)
{
    if (!passed(L, 2)) { lua_pushinteger(L, 0); return 1; }
    const Draw d(ram());
    const int x = d.across(integer(L, 1)), y = d.down(integer(L, 2));
    const bool in = !((x | y) & ~127);
    // Outside the clip area it sees black, and beyond the screen what 0x5f5b says.
    if (in && (x < d.x0 || x >= d.x1 || y < d.y0 || y >= d.y1)) lua_pushinteger(L, 0);
    else lua_pushinteger(L, in ? d.screen[y * 64 + x / 2] >> (x & 1) * 4 & 15 : ram()[0x5f36] & 0x10 ? ram()[0x5f5b] : 0);
    return 1;
}

template<int (Draw::*SHAPE)(int, int, int, int, const Ink &)> static int g_box(lua_State *L)
{
    Draw d(ram());
    const Ink k = ink(L, d, 5);
    charge(L, (d.*SHAPE)(d.across(integer(L, 1)), d.down(integer(L, 2)), d.across(integer(L, 3)), d.down(integer(L, 4)), k));
    if (SHAPE != &Draw::rect && SHAPE != &Draw::rectfill) return 0;
    lua_pushinteger(L, 0); // as PICO-8 does
    return 1;
}

template<int (Draw::*SHAPE)(int, int, int, int, int, const Ink &)> static int g_rounded(lua_State *L)
{
    Draw d(ram());
    const Ink k = ink(L, d, 6);
    charge(L, (d.*SHAPE)(d.across(integer(L, 1)), d.down(integer(L, 2)), integer(L, 3), integer(L, 4), integer(L, 5), k));
    return 0;
}

template<int (Draw::*SHAPE)(int, int, int, int, const Ink &)> static int g_round(lua_State *L)
{
    if (lua_gettop(L) < 2) return 0;
    Draw d(ram());
    const Ink k = ink(L, d, 4);
    const int more = ram()[0x5f36] & 2 && passed(L, 3) ? bits(L, 3) >> 15 & 1 : 0; // poke(0x5f36,2): halves count
    charge(L, (d.*SHAPE)(d.across(integer(L, 1)), d.down(integer(L, 2)), passed(L, 3) ? integer(L, 3) : 4, more, k));
    return 0;
}

static int g_line(lua_State *L)
{
    Draw d(ram());
    uint8_t *r = ram();
    auto put = [&](int at, int v) { r[at] = uint8_t(v); r[at + 1] = uint8_t(v >> 8); };
    auto get = [&](int at) { return int16_t(r[at] | r[at + 1] << 8); };
    int ax, ay, bx, by;
    Ink k;
    if (!passed(L, 2)) { // line() or line(colour): start again somewhere else
        ink(L, d, 1);
        r[0x5f35] = 1;
        return 0;
    }
    if (!passed(L, 4)) {
        ax = get(0x5f3c); ay = get(0x5f3e); bx = integer(L, 1); by = integer(L, 2);
        k = ink(L, d, 3);
        if (r[0x5f35] & 1) {
            r[0x5f35] = 0;
            put(0x5f3c, bx); put(0x5f3e, by);
            return 0;
        }
    }
    else {
        ax = integer(L, 1); ay = integer(L, 2); bx = integer(L, 3); by = integer(L, 4);
        k = ink(L, d, 5);
        r[0x5f35] = 0;
    }
    put(0x5f3c, bx);
    put(0x5f3e, by);
    charge(L, d.line(d.across(ax), d.down(ay), d.across(bx), d.down(by), k));
    return 0;
}

// ---- sprites and map ----

static int g_spr(lua_State *L)
{
    Draw d(ram());
    const int n = integer(L, 1);
    // With any size given, one that is missing is 0.
    int w = passed(L, 4) ? int(int64_t(bits(L, 4)) * 8 >> 16) : 8, h = passed(L, 4) ? int(int64_t(bits(L, 5)) * 8 >> 16) : 8;
    const int sx = (n & 15) * 8, sy = (n >> 4) * 8;
    w = std::min(w, 128 - sx); // trimmed to the sheet before any flip
    h = std::min(h, 128 - sy);
    if (w <= 0 || h <= 0 || sy < 0) return 0;
    charge(L, d.sspr(sx, sy, w, h, d.across(integer(L, 2)), d.down(integer(L, 3)), w, h,
                     lua_toboolean(L, 6), lua_toboolean(L, 7)));
    return 0;
}

static int g_sspr(lua_State *L)
{
    Draw d(ram());
    const int sw = integer(L, 3), sh = integer(L, 4);
    charge(L, d.sspr(integer(L, 1), integer(L, 2), sw, sh, d.across(integer(L, 5)), d.down(integer(L, 6)),
                     passed(L, 7) ? integer(L, 7) : sw, passed(L, 7) ? integer(L, 8) : sh, lua_toboolean(L, 9), lua_toboolean(L, 10)));
    return 0;
}

static int g_map(lua_State *L)
{
    Draw d(ram());
    charge(L, d.map(integer(L, 1), integer(L, 2), d.across(integer(L, 3)), d.down(integer(L, 4)),
                    integer(L, 5, d.map_width()), integer(L, 6, d.map_height()), integer(L, 7)));
    return 0;
}

static int g_tline(lua_State *L)
{
    Draw d(ram());
    if (!passed(L, 2)) { // tline(n): how many bits of the map position are for less than a pixel. 0 and less are 13
        int &bits = core().tline_bits;
        const int was = bits;
        if (given(L, 1)) bits = integer(L, 1) ? integer(L, 1) : 13;
        lua_pushinteger(L, was);
        return 1;
    }
    const int fine = core().tline_bits;
    charge(L, d.tline(d.across(integer(L, 1)), d.down(integer(L, 2)), d.across(integer(L, 3)), d.down(integer(L, 4)),
                      bits(L, 5), bits(L, 6), passed(L, 7) ? bits(L, 7) : 0x2000, bits(L, 8), integer(L, 9), fine < 0 ? 13 : fine & 31));
    return 0;
}

static int g_mget(lua_State *L)
{
    const Draw d(ram());
    const int x = integer(L, 1), y = integer(L, 2);
    const bool in = x >= 0 && y >= 0 && x < d.map_width() && y < d.map_height();
    lua_pushinteger(L, in ? d.map_get(x, y) : ram()[0x5f36] & 0x10 ? ram()[0x5f5a] : 0);
    return 1;
}

static int g_mset(lua_State *L)
{
    const Draw d(ram());
    const int x = integer(L, 1), y = integer(L, 2);
    const int at = x >= 0 && y >= 0 && x < d.map_width() && y < d.map_height() ? d.map_cell(x, y) : -1;
    if (at >= 0) ram()[at] = ram()[yap8c_where(ram(), unsigned(at))] = uint8_t(integer(L, 3)); // with moved sprites, there too
    return 0;
}

static int g_sget(lua_State *L)
{
    const Draw d(ram());
    const int x = integer(L, 1), y = integer(L, 2);
    lua_pushinteger(L, (x | y) & ~127 && ram()[0x5f36] & 0x10 ? ram()[0x5f59] : d.sheet_get(x, y));
    return 1;
}

static int g_sset(lua_State *L)
{
    const Draw d(ram());
    const int x = integer(L, 1), y = integer(L, 2);
    const int c = (passed(L, 3) ? integer(L, 3) : ram()[0x5f25]) & 15; // the palette plays no part here
    if ((x | y) & ~127) return 0;
    uint8_t &b = d.sheet[y * 64 + x / 2];
    b = x & 1 ? uint8_t((b & 15) | c << 4) : uint8_t((b & 0xf0) | c);
    return 0;
}

static int g_fget(lua_State *L)
{
    const int n = integer(L, 1), v = n >= 0 && n < 256 ? ram()[0x3000 + n] : 0;
    if (!passed(L, 1)) return 0;
    if (passed(L, 2)) lua_pushboolean(L, integer(L, 2) >= 0 && integer(L, 2) < 8 && v >> integer(L, 2) & 1);
    else lua_pushinteger(L, v);
    return 1;
}

static int g_fset(lua_State *L)
{
    const int n = integer(L, 1);
    if (n < 0 || n > 255 || !passed(L, 2)) return 0;
    uint8_t &v = ram()[0x3000 + n];
    if (!lua_isnone(L, 3) && (integer(L, 2) & ~7)) return 0; // no such flag
    const int b = 1 << (integer(L, 2) & 7);
    if (lua_isnone(L, 3)) v = uint8_t(integer(L, 2));
    else v = uint8_t(lua_toboolean(L, 3) ? v | b : v & ~b);
    return 0;
}

// ---- draw state ----

static int g_camera(lua_State *L)
{
    const Draw d(ram());
    const int x = integer(L, 1), y = integer(L, 2);
    uint8_t *r = ram() + 0x5f28;
    r[0] = uint8_t(x); r[1] = uint8_t(x >> 8); r[2] = uint8_t(y); r[3] = uint8_t(y >> 8);
    lua_pushinteger(L, d.camx);
    lua_pushinteger(L, d.camy);
    return 2;
}

static int g_clip(lua_State *L)
{
    uint8_t *r = ram() + 0x5f20;
    const uint8_t was[4] = {r[0], r[1], r[2], r[3]};
    int x0 = 0, y0 = 0, x1 = 128, y1 = 128;
    if (passed(L, 4)) {
        const int x = integer(L, 1), y = integer(L, 2), w = integer(L, 3), h = integer(L, 4);
        if (lua_toboolean(L, 5)) { x0 = was[0]; y0 = was[1]; x1 = was[2]; y1 = was[3]; }
        auto within = [](int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; };
        const int nx = within(x, x0, x1), ny = within(y, y0, y1);
        x1 = within(x + w, x0, x1); // can end before it starts
        y1 = within(y + h, y0, y1);
        x0 = nx;
        y0 = ny;
    }
    r[0] = uint8_t(x0); r[1] = uint8_t(y0); r[2] = uint8_t(x1); r[3] = uint8_t(y1);
    for (int v : {int(was[0]), int(was[1]), was[2] - was[0], was[3] - was[1]}) lua_pushinteger(L, v);
    return 4;
}

static int g_color(lua_State *L)
{
    const int was = ram()[0x5f25];
    if (passed(L, 1)) Draw(ram()).ink(bits(L, 1));
    else ram()[0x5f25] = 6;
    lua_pushinteger(L, was);
    return 1;
}

static int g_cursor(lua_State *L)
{
    uint8_t *r = ram();
    const int x = get_cursor(r, 0x5f26), y = get_cursor(r, 0x5f27), c = r[0x5f25];
    set_cursor(r, 0x5f24, integer(L, 1));
    set_cursor(r, 0x5f26, integer(L, 1));
    set_cursor(r, 0x5f27, integer(L, 2));
    if (passed(L, 3)) Draw(r).ink(bits(L, 3));
    lua_pushinteger(L, x);
    lua_pushinteger(L, y);
    lua_pushinteger(L, c);
    return 3;
}

static int g_fillp(lua_State *L)
{
    uint8_t *r = ram() + 0x5f31;
    const uint32_t v = uint32_t(bits(L, 1));
    const uint32_t was = uint32_t(r[0]) << 16 | uint32_t(r[1]) << 24 | uint32_t(r[2] & 1) << 15 | uint32_t(r[2] & 2) << 13 | uint32_t(r[2] & 4) << 11;
    r[0] = uint8_t(v >> 16);
    r[1] = uint8_t(v >> 24);
    r[2] = uint8_t((v >> 15 & 1) | (v >> 13 & 2) | (v >> 11 & 4));
    push_bits(L, int32_t(was & ~0x2000u)); // 0x.2 is kept, but not told
    return 1;
}

static int set_colour(int c0, int c1, int p)
{
    if (p < 0 || p > 2) return 0;
    uint8_t &v = ram()[(p == 1 ? 0x5f10 : p == 2 ? 0x5f60 : 0x5f00) + (c0 & 15)];
    const int was = v;
    v = uint8_t(p ? c1 : (v & 0x10) | (c1 & 15));
    return p ? was : was & 15;
}

static int g_pal(lua_State *L)
{
    if (lua_istable(L, 1)) {
        const int p = integer(L, 2);
        for (lua_pushnil(L); lua_next(L, 1); lua_pop(L, 1)) {
            set_colour(lua_type(L, -2) == LUA_TNUMBER ? bits(L, -2) >> 16 : 0, bits(L, -1) >> 16, p);
            charge(L, 4);
        }
        return 0;
    }
    if (!passed(L, 2)) {
        // pal(0), pal(1) and pal(2) reset one palette; pal(), pal(-1) and things like pal"" reset them all.
        static const uint8_t second[16] = {0x00, 0x01, 0x12, 0x13, 0x24, 0x15, 0xd6, 0x67, 0x48, 0x49, 0x9a, 0x3b, 0xdc, 0x5d, 0x8e, 0xef};
        const int which = lua_type(L, 1) == LUA_TNUMBER ? integer(L, 1) : -1;
        uint8_t *r = ram() + 0x5f00;
        for (int i = 0; i < 16; ++i) {
            if (which == 0 || which == -1) r[i] = uint8_t(i ? i : 0x10);
            if (which == 1 || which == -1) r[0x10 + i] = uint8_t(i);
            if (which == 2 || which == -1) r[0x60 + i] = second[i];
        }
        return 0;
    }
    lua_pushinteger(L, set_colour(integer(L, 1), integer(L, 2), integer(L, 3)));
    return 1;
}

static int g_palt(lua_State *L)
{
    uint8_t *r = ram() + 0x5f00;
    if (passed(L, 2)) {
        uint8_t &v = r[integer(L, 1) & 15];
        lua_pushboolean(L, v & 0x10);
        v = uint8_t((v & 15) | (lua_toboolean(L, 2) ? 0x10 : 0));
        return 1;
    }
    if (passed(L, 1)) charge(L, 4);
    const int want = passed(L, 1) ? integer(L, 1) : 0x8000;
    int was = 0;
    for (int i = 0; i < 16; ++i) {
        was |= (r[i] >> 4 & 1) << (15 - i);
        r[i] = uint8_t((r[i] & 15) | (want >> (15 - i) & 1) << 4);
    }
    lua_pushinteger(L, int16_t(was));
    return 1;
}

// ---- text ----

// What print() shows for a value. Returns a pointer that lives as long as the value or `tmp`.
static const char *shown_as(lua_State *L, int i, char *tmp, size_t &n)
{
    const char *s = nullptr;
    switch (lua_type(L, i)) {
    case LUA_TSTRING: return lua_tolstring(L, i, &n);
    case LUA_TNUMBER: n = size_t(yap8c_num2str(tmp, bits(L, i))); return tmp;
    case LUA_TBOOLEAN: s = lua_toboolean(L, i) ? "true" : "false"; break;
    case LUA_TTABLE: s = "[table]"; break;
    case LUA_TFUNCTION: s = "[function]"; break;
    case LUA_TTHREAD: s = "[thread]"; break;
    default: s = "[nil]";
    }
    n = std::strlen(s);
    return s;
}

static int flip_now(lua_State *L, lua_CFunction next);

// "\^1" to "\^9" and "\^d" make print() show the picture and wait, then go on.
static int print_on(lua_State *L, const char *s, size_t n)
{
    TextState &t = core().text;
    Draw d(ram());
    while (t.wait || !d.go_on(t, s, n, &core().sound)) {
        if (L->nny) { t.wait = 0; continue; } // can't stop here
        t.waited = true;
        --t.wait;
        return flip_now(L, print_continue);
    }
    int x, y;
    charge(L, d.end_text(t, x, y));
    if (t.waited) return 0;
    lua_pushinteger(L, x);
    lua_pushinteger(L, y);
    return 2;
}

int print_continue(lua_State *L)
{
    char tmp[32];
    size_t n;
    const char *s = shown_as(L, 1, tmp, n);
    return print_on(L, s, n);
}

static int g_print(lua_State *L)
{
    if (lua_isnone(L, 1)) return 0;
    char tmp[32];
    size_t n;
    const char *s = shown_as(L, 1, tmp, n);
    Draw d(ram());
    const bool placed = passed(L, 3);
    ink(L, d, placed ? 4 : 2);
    d.begin_text(core().text, placed, integer(L, 2), integer(L, 3));
    return print_on(L, s, n);
}

static int s_trace(lua_State *L) // ([thread, [message, [level]]])
{
    lua_State *of = lua_isthread(L, 1) ? lua_tothread(L, 1) : L;
    const int k = of == L ? 0 : 1;
    charge(L, 94);
    luaL_traceback(L, of, lua_tostring(L, k + 1), of == L ? 1 : 0);
    return 1;
}

static int s_printh(lua_State *L)
{
    charge(L, 74);
    char tmp[32];
    size_t n;
    const char *s = shown_as(L, 1, tmp, n);
    std::string &out = machine_of(L)->output;
    if (out.size() > 1 << 20) return 0; // more than anyone reads in a frame
    for (size_t i = 0; i < n && s[i]; ++i) { // up to a zero, and spelled as in .p8 files
        const uint8_t ch = uint8_t(s[i]);
        if (UTF8[ch][0] && ch != 9 && ch != 10 && ch != 13) out += UTF8[ch]; else out += s[i];
    }
    out += '\n';
    return 0;
}

// ---- input ----

static bool repeats(uint32_t n)
{
    if (!n--) return false;
    const uint32_t twice = core().fps == 60 ? 2 : 1;
    const uint32_t delay = ram()[0x5f5c] ? ram()[0x5f5c] : 15, rate = ram()[0x5f5d] ? ram()[0x5f5d] : 4;
    if (!n) return true;
    return delay != 255 && n >= delay * twice && (n - delay * twice) % (rate * twice) == 0;
}

template<bool FRESH> static int i_btn(lua_State *L)
{
    const Core &c = core();
    auto down = [&](int p, int b) { return FRESH ? repeats(c.held[p][b]) : bool(c.buttons[p] >> b & 1); };
    if (!given(L, 1)) {
        int v = 0;
        for (int p = 0; p < 2; ++p) for (int b = 0; b < 6; ++b) v |= down(p, b) << (p * 8 + b);
        lua_pushinteger(L, v);
        return 1;
    }
    charge(L, 8);
    const int b = integer(L, 1), p = integer(L, 2);
    lua_pushboolean(L, b >= 0 && b < 7 && p >= 0 && p < 8 && down(p, b));
    return 1;
}

// ---- cartridge data ----

// How many bytes to copy. Only the first 4096 cost anything, and a negative length does nothing.
static int amount(lua_State *L, int each)
{
    const int n = given(L, 3) ? int(int16_t(integer(L, 3))) : int(Cart::DATA);
    if (n > 0) charge(L, std::min(n, 4096) * each);
    return n;
}

static int d_reload(lua_State *L)
{
    Core &c = core();
    const int to = integer(L, 1) & 0xffff, from = integer(L, 2) & 0xffff;
    const int asked = amount(L, 16);
    int n = std::max(asked, 0);
    if (n > 0x10000 - to) n = 0x10000 - to;
    if (from >= int(Cart::DATA)) return 0;
    if (n > int(Cart::DATA) - from) n = int(Cart::DATA) - from;
    bool found = true;
    if (lua_isstring(L, 4)) {
        Cart other;
        found = machine_of(L)->fetch(lua_tostring(L, 4), other);
        if (found) copy_into(c.ram, to, other.rom + from, n);
    }
    else copy_into(c.ram, to, c.rom + from, n);
    lua_pushinteger(L, found ? asked : 0);
    return 1;
}

static int d_cstore(lua_State *L)
{
    Core &c = core();
    const int to = integer(L, 1) & 0xffff, from = integer(L, 2) & 0xffff;
    const int asked = amount(L, 128);
    int n = std::max(asked, 0);
    if (lua_isstring(L, 4) || to >= int(Cart::DATA)) return 0; // other files on disk are left alone
    if (n > int(Cart::DATA) - to) n = int(Cart::DATA) - to;
    if (n > 0x10000 - from) n = 0x10000 - from;
    for (int i = 0; i < n; ++i) c.rom[to + i] = c.ram[yap8c_where(c.ram, unsigned(from + i))];
    lua_pushinteger(L, asked);
    return 1;
}

static int d_cartdata(lua_State *L)
{
    const char *s = luaL_checkstring(L, 1);
    const char *wrong;
    bool known;
    {
        const std::string name(s); // up to a zero, as in PICO-8
        if (name.size() > 64) return 0;
        wrong = Machine::save_name_error(name);
        known = !wrong && machine_of(L)->open_save(name);
    }
    if (wrong) return luaL_error(L, "%s", wrong);
    lua_pushboolean(L, known);
    return 1;
}

static int d_dget(lua_State *L)
{
    const int i = integer(L, 1);
    int32_t v = 0;
    if (i >= 0 && i < 64) std::memcpy(&v, ram() + 0x5e00 + i * 4, 4);
    push_bits(L, v);
    return 1;
}

static int d_dset(lua_State *L)
{
    const int i = integer(L, 1);
    const int32_t v = bits(L, 2);
    if (i >= 0 && i < 64) std::memcpy(ram() + 0x5e00 + i * 4, &v, 4);
    return 0;
}

// ---- system ----

static int ask(lua_State *L, uint32_t what)
{
    core().request = what;
    G(L)->preempting = 2; // out through every coroutine
    return lua_yield(L, 0);
}

static void keep(char *to, size_t room, const char *s)
{
    size_t n = s ? std::strlen(s) : 0;
    if (n >= room) n = room - 1;
    if (n) std::memmove(to, s, n);
    to[n] = 0;
}

static int s_run(lua_State *L)
{
    keep(core().param, sizeof(core().param), lua_tostring(L, 1));
    return ask(L, RESTART);
}

static int s_load(lua_State *L)
{
    keep(core().next, sizeof(core().next), luaL_checkstring(L, 1));
    keep(core().crumb, sizeof(core().crumb), lua_tostring(L, 2));
    keep(core().param, sizeof(core().param), lua_tostring(L, 3));
    return ask(L, LOAD);
}

static int s_stop(lua_State *L)
{
    if (given(L, 1)) g_print(L);
    return ask(L, STOP);
}

static int s_extcmd(lua_State *L)
{
    const char *s = lua_tostring(L, 1);
    if (s && !std::strcmp(s, "reset")) return ask(L, RESTART);
    if (s && !std::strcmp(s, "breadcrumb") && core().crumb[0]) return ask(L, BACK);
    if (s && !std::strcmp(s, "pause")) core().paused = 1;
    lua_pushnil(L);
    return 1;
}

static int s_reset(lua_State *) // all but the cursor
{
    const int x = get_cursor(ram(), 0x5f26), y = get_cursor(ram(), 0x5f27), home = get_cursor(ram(), 0x5f24);
    reset_draw_state(ram());
    set_cursor(ram(), 0x5f24, home); set_cursor(ram(), 0x5f26, x); set_cursor(ram(), 0x5f27, y);
    return 0;
}

static int s_menuitem(lua_State *L)
{
    charge(L, 44);
    const int at = integer(L, 1), i = at & 255;
    if (i < 1 || i > 5) return 0;
    const char *label = lua_tostring(L, 2);
    keep(core().menu[i], sizeof(core().menu[i]), label);
    lua_getfield(L, LUA_REGISTRYINDEX, "yap8c.menu");
    if (label && lua_isfunction(L, 3)) lua_pushvalue(L, 3);
    else lua_pushnil(L);
    lua_rawseti(L, -2, i);
    return 0;
}

static constexpr int MEMORY_SHIFT = sizeof(void *) == 4 ? 6 : 5;
static int s_time(lua_State *L)
{
    push_bits(L, int32_t(uint32_t((uint64_t(core().time60) << 16) / 60)));
    return 1;
}

static int s_sfx(lua_State *L) // (number, channel, first note, how many)
{
    charge(L, 8);
    if (!given(L, 1)) return 0;
    const int n = integer(L, 1), channel = integer(L, 2, -1);
    const int used = core().sound.sfx(ram(), n, channel, integer(L, 3), integer(L, 4));
    if (n == -2 || channel == -2 || channel > 3) return 0;
    lua_pushinteger(L, n > 63 ? 0 : used);
    return 1;
}

static int s_music(lua_State *L) // (pattern, fade in ms, channels to keep)
{
    charge(L, 8);
    core().sound.music(ram(), integer(L, 1), integer(L, 2), integer(L, 3));
    return 0;
}

static int s_serial(lua_State *L) // only 0x808, audio, has something at the other end
{
    const int from = integer(L, 2) & 0xffff, n = std::max(integer(L, 3), 0);
    if (integer(L, 1) != 0x808) { charge(L, 4); lua_pushinteger(L, 0); return 1; }
    charge(L, std::max(n / 4 & ~1, 2));
    lua_pushinteger(L, core().sound.write(ram(), from, n));
    return 1;
}

static int s_nothing(lua_State *) { return 0; }

// What PICO-8's own programs use is there for carts too, mostly to no effect. A cart that calls one shouldn't stop.
static int s_type(lua_State *L) { luaL_checkany(L, 1); lua_pushstring(L, luaL_typename(L, 1)); return 1; }
static int s_map_display(lua_State *L) { lua_pushboolean(L, integer(L, 1) == 0); return 1; } // one screen
static int s_no_files(lua_State *L) { lua_newtable(L); return 1; }
static int s_no_score(lua_State *L) { lua_pushinteger(L, 0); lua_pushnil(L); return 2; }

static int s_stat(lua_State *L)
{
    charge(L, 32);
    const Core &c = core();
    const int n = integer(L, 1);
    const uint32_t budget = machine_of(L)->budget();
    if ((n >= 16 && n <= 26) || (n >= 46 && n <= 56)) { lua_pushinteger(L, c.sound.stat(ram(), n)); return 1; }
    if (n >= 80 && n <= 95) {
        const std::time_t now = std::time_t(core().clock + (n < 90 ? 0 : core().zone));
        const std::tm *t = std::gmtime(&now);
        const int v[6] = {t->tm_year + 1900, t->tm_mon + 1, t->tm_mday, t->tm_hour, t->tm_min, t->tm_sec};
        lua_pushinteger(L, n % 10 < 6 ? v[n % 10] : 0);
        return 1;
    }
    switch (n) {
    // Kilobytes, of which PICO-8 allows 2048. Outside the box, values are twice the size of PICO-8's.
    case 0: lua_gc(L, LUA_GCCOLLECT, 0); [[fallthrough]];
    case 99: push_bits(L, int32_t(uint32_t(gettotalbytes(G(L))) << MEMORY_SHIFT)); break;
    case 1: push_bits(L, int32_t((uint64_t(G(L)->cpu) << 16) / budget)); break;
    case 5: lua_pushinteger(L, 43); break;
    case 6: lua_pushstring(L, c.param); break;
    case 7: lua_pushinteger(L, int(c.fps / c.steps)); break;
    case 8: lua_pushinteger(L, int(c.fps)); break;
    case 28: {
        const int k = integer(L, 2);
        lua_pushboolean(L, ram()[0x5f2d] & 1 && k >= 0 && k < 256 && c.keys[k >> 3] >> (k & 7) & 1);
        break;
    }
    case 30: lua_pushboolean(L, ram()[0x5f2d] & 1 && c.typed_count); break;
    case 31:
        if (ram()[0x5f2d] & 1 && c.typed_count) {
            lua_pushlstring(L, c.typed, 1);
            Core &own = core();
            std::memmove(own.typed, own.typed + 1, --own.typed_count);
        }
        else lua_pushliteral(L, "");
        break;
    case 110: case 120: case 121: lua_pushboolean(L, 0); break;
    case 4: lua_pushliteral(L, ""); break;
    case 32: lua_pushinteger(L, ram()[0x5f2d] & 1 ? c.mouse_x : 0); break;
    case 33: lua_pushinteger(L, ram()[0x5f2d] & 1 ? c.mouse_y : 0); break;
    case 34: lua_pushinteger(L, ram()[0x5f2d] & 1 ? c.mouse_buttons : 0); break;
    case 36: lua_pushinteger(L, ram()[0x5f2d] & 1 ? c.mouse_wheel : 0); break;
    case 57: lua_pushboolean(L, c.sound.pattern >= 0); break;
    case 108: lua_pushinteger(L, int(c.sound.pcm_count)); break;
    case 109: case 111: lua_pushinteger(L, Sound::PCM_FULL); break;
    case 100: if (c.crumb[0]) lua_pushstring(L, c.crumb); else lua_pushnil(L); break;
    case 101: lua_pushnil(L); break;
    case 124: lua_pushliteral(L, "/"); break;
    case 11: lua_pushinteger(L, 1); break; // displays
    // Where PICO-8's pause menu would be: left, top, right, bottom
    case 12: lua_pushinteger(L, 23); break;
    case 14: lua_pushinteger(L, 104); break;
    case 13: case 15: {
        int items = 0;
        for (int i = 1; i <= 5; ++i) items += c.menu[i][0] != 0;
        lua_pushinteger(L, n == 13 ? 39 - 4 * items : 88 + 4 * items);
        break;
    }
    case 64: case 65: case 66: case 67: case 68: case 69: case 70: case 71: return 0;
    case 104: case 122: lua_pushboolean(L, 0); break;
    default: lua_pushinteger(L, 0);
    }
    return 1;
}

// ---- called by the frame loop that is added after the cart's own code ----

int api_step(lua_State *L) // (is_update60): begins one update
{
    Core &c = core();
    if (c.stepped++ == 0) c.fps = lua_toboolean(L, 1) ? 60 : 30;
    machine_of(L)->sample();
    // With these costs, here, in api_due and in api_flip, every stat(1) measured agrees exactly.
    const timing::Loop &cost = timing::loop(c.fps);
    if (c.stepped > 1) charge(L, cost.second_update);
    else charge(L, (c.steps > 1 ? cost.update_slow : cost.update) + (c.looped ? 0 : cost.first + int(c.loop_start)));
    c.mark = G(L)->cpu;
    return 0;
}

int api_due(lua_State *L) // time to draw? Or with an argument: there is no _update
{
    if (!lua_isnone(L, 1)) { charge(L, core().steps > 1 ? timing::NO_UPDATE_SLOW : timing::NO_UPDATE); return 0; }
    const bool due = core().stepped >= core().steps;
    if (due) charge(L, core().steps > 1 ? timing::loop(core().fps).due_slow : timing::loop(core().fps).due);
    lua_pushboolean(L, due);
    return 1;
}

// Has the work since FROM taken more than a frame? While a game draws half as often, the limit is a
// little lower (measured), so it takes some room to speed up again.
static bool over(lua_State *L, uint32_t from, bool slow)
{
    const uint32_t budget = machine_of(L)->budget();
    return G(L)->cpu - from > (slow ? timing::slow_limit(budget) : budget);
}

// At full speed the whole frame counts, otherwise its last update and the drawing.
static bool heavy(lua_State *L) { return over(L, core().steps > 1 ? core().mark : 0, core().steps > 1); }

int api_flip(lua_State *L) // the loop's own flip
{
    Core &c = core();
    // PICO-8 draws half as often once an update and a draw don't fit in one frame.
    const timing::Loop &cost = timing::loop(c.fps);
    charge(L, c.steps > 1 ? cost.flip_slow : cost.flip);
    const bool last = over(L, c.steps > 1 ? c.mark : c.mark + cost.whole, c.steps > 1);
    // A slow frame counts twice: for the next frame, and for the one after it.
    bool next = last, after = heavy(L);
    if (c.flips) after = (next = c.heavy) && last;
    else if (!c.looped) {
        // The first frame counts what _init and the code outside functions did as well. If that makes it slow, or if the
        // cart was started by another, its update and draw have to meet the lower limit already.
        next = c.again || G(L)->cpu - c.since > machine_of(L)->thirtieth();
        after = next && over(L, c.mark - (cost.update_slow - cost.update + cost.first), true);
    }
    c.looped = 1;
    c.steps = next || c.again ? 2 : 1;
    c.again = after;
    c.stepped = c.flips = 0;
    G(L)->preempting = 0;
    return lua_yield(L, 0);
}

static int s_flip(lua_State *L) // the cart's flip()
{
    if (L->nny) return luaL_error(L, "can't flip here");
    return flip_now(L, nullptr);
}

static int flip_now(lua_State *L, lua_CFunction next)
{
    Core &c = core();
    // Inside _update and _draw only the work before the first flip decides how often to draw.
    if (c.stepped) { if (!c.flips++) c.heavy = heavy(L); c.mark = 0; } // the count starts again after a flip
    c.steps = 1;
    c.request = FLIPPED;
    G(L)->preempting = 2; // out through every coroutine
    return lua_yieldk(L, 0, 0, next);
}

static int s_set_fps(lua_State *L)
{
    core().fps = integer(L, 1) == 60 ? 60 : 30;
    return 0;
}

static const luaL_Reg functions[] = {
    {"cls", g_cls}, {"pset", g_pset}, {"pget", g_pget}, {"line", g_line},
    {"rect", g_box<&Draw::rect>}, {"rectfill", g_box<&Draw::rectfill>}, {"oval", g_box<&Draw::oval>}, {"ovalfill", g_box<&Draw::ovalfill>},
    {"rrect", g_rounded<&Draw::rrect>}, {"rrectfill", g_rounded<&Draw::rrectfill>},
    {"circ", g_round<&Draw::circ>}, {"circfill", g_round<&Draw::circfill>},
    {"spr", g_spr}, {"sspr", g_sspr}, {"map", g_map}, {"mapdraw", g_map}, {"tline", g_tline},
    {"mget", g_mget}, {"mset", g_mset}, {"sget", g_sget}, {"sset", g_sset}, {"fget", g_fget}, {"fset", g_fset},
    {"camera", g_camera}, {"clip", g_clip}, {"color", g_color}, {"cursor", g_cursor}, {"fillp", g_fillp},
    {"pal", g_pal}, {"palt", g_palt}, {"print", g_print}, {"printh", s_printh},
    {"btn", i_btn<false>}, {"btnp", i_btn<true>},
    {"reload", d_reload}, {"cstore", d_cstore}, {"cartdata", d_cartdata}, {"dget", d_dget}, {"dset", d_dset},
    {"run", s_run}, {"load", s_load}, {"stop", s_stop}, {"extcmd", s_extcmd}, {"reset", s_reset}, {"menuitem", s_menuitem},
    {"time", s_time}, {"t", s_time}, {"stat", s_stat}, {"flip", s_flip}, {"_set_fps", s_set_fps},
    {"sfx", s_sfx}, {"music", s_music}, {"serial", s_serial},
    {"holdframe", s_nothing}, {"trace", s_trace}, {"_update_buttons", s_nothing}, {"_startframe", s_nothing}, {"_set_mainloop_exists", s_nothing},
    {"__flip", s_flip}, {"__trace", s_trace}, {"__type", s_type}, {"_map_display", s_map_display}, {"ls", s_no_files}, {"dir", s_no_files},
    {"scoresub", s_no_score}, {"set_draw_slice", s_nothing}, {"_mark_cpu", s_nothing}, {"_menuitem", s_nothing},
    {"_get_menu_item_selected", s_nothing}, {"_update_framerate", s_nothing}, {"backup", s_nothing}, {"cd", s_nothing},
    {"exit", s_nothing}, {"export", s_nothing}, {"folder", s_nothing}, {"help", s_nothing}, {"import", s_nothing},
    {"info", s_nothing}, {"install_demos", s_nothing}, {"install_games", s_nothing}, {"keyconfig", s_nothing},
    {"login", s_nothing}, {"mkdir", s_nothing}, {"reboot", s_nothing}, {"save", s_nothing}, {"shutdown", s_nothing},
    {"splore", s_nothing},
    {nullptr, nullptr}
};

void open_draw_api(lua_State *L)
{
    lua_newtable(L);
    lua_setfield(L, LUA_REGISTRYINDEX, "yap8c.menu");
    lua_pushglobaltable(L);
    luaL_setfuncs(L, functions, 0);
    // The symbol keys double as variables: fill patterns, and button numbers.
    static const uint32_t glyphs[26] = {
        0x00008000, 0x5a5a8000, 0x511f8000, 0x00030000, 0x7d7d8000, 0xb81d8000, 0xf99f8000, 0x51bf8000, 0xb5bf8000,
        0x999f8000, 0xb11f8000, 0x00000000, 0xa0e08000, 0x9b3f8000, 0x00040000, 0xb1bf8000, 0xf5ff8000, 0x00010000,
        0xb15f8000, 0x1b1f8000, 0x00020000, 0xf5bf8000, 0x7adf8000, 0x00050000, 0x0f0f8000, 0x55558000};
    for (int i = 0; i < 26; ++i) {
        const char name[2] = {char(0x80 + i), 0};
        push_bits(L, int32_t(glyphs[i]));
        lua_setfield(L, -2, name);
    }
    lua_pop(L, 1);
}

} // namespace yap8c
