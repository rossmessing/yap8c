// yap8c - Copyright (C) 2026 yap8c contributors. GPL-3.0-or-later.
// Coroutines, tables, memory, random numbers and strings.
#include "api.h"
#include "yap8c_memory.h"
#include "lua.h"
#include "lauxlib.h"
#include "lualib.h"
#include "lstate.h"
#include "ldebug.h"
#include "lgc.h"
#include "ltable.h"
#include "lvm.h"
#include <cstring>

extern const lua_CFunction yap8c_basecont[];
int luaopen_pico8(lua_State *L);

namespace yap8c {

static void charge(lua_State *L, int cycles) { G(L)->cpu += cycles; } // measured on PICO-8 0.2.7
static int at_least(int least, int n) { return n < least ? least : n; }

static thread_local Machine *running;
Running::Running(Machine *m) : was(running) { running = m; }
Running::~Running() { running = was; }
Machine *machine_of(lua_State *) { return running; }

// ---- coroutines, able to pass a preemption out through every level ----

static int co_continue(lua_State *L);

static int co_done(lua_State *L, lua_State *co, int status)
{
    global_State *g = G(L);
    while (status == LUA_YIELD && g->preempting) {
        if (L->nny == 0) return lua_yieldk(L, 0, 0, co_continue);
        g->preempting = 0;      // inside a C call: finish it, then stop
        luaG_overtime(L);
        status = lua_resume(co, L, 0);
    }
    if (status == LUA_OK || status == LUA_YIELD) {
        const int n = lua_gettop(co);
        luaL_checkstack(L, n + 1, "too many results");
        lua_pushboolean(L, 1);
        lua_xmove(co, L, n);
        // PICO-8 passes the results through a table and back. If the last is nil, what is left is what #table finds.
        if (!n || !lua_isnil(L, -1)) return n + 1;
        const int first = lua_gettop(L) - n;
        int i = 0, j = n + 1;
        while (j - i > 1) { const int m = (i + j) / 2; if (lua_isnil(L, first + m - 1)) j = m; else i = m; }
        lua_settop(L, first + i - 1);
        return i;
    }
    lua_pushboolean(L, 0);
    lua_xmove(co, L, 1);
    return 2;
}

static int co_continue(lua_State *L)
{
    lua_State *co = lua_tothread(L, 1);
    return co_done(L, co, lua_resume(co, L, 0));
}

static int co_resume(lua_State *L)
{
    lua_State *co = lua_tothread(L, 1);
    luaL_argcheck(L, co, 1, "coroutine expected");
    const int narg = lua_gettop(L) - 1;
    charge(L, 38);
    if (co == L || (lua_status(co) == LUA_OK && lua_gettop(co) == 0)) {
        charge(L, 4);
        lua_pushboolean(L, 0);
        lua_pushstring(L, co == L ? "cannot resume non-suspended coroutine" : "corolib: cannot resume dead coroutine"); // as in PICO-8
        return 2;
    }
    if (!lua_checkstack(co, narg)) return luaL_error(L, "too many arguments"); // an error in co itself would have no handler
    lua_xmove(L, co, narg);
    return co_done(L, co, lua_resume(co, L, narg));
}

static int co_create(lua_State *L)
{
    luaL_checktype(L, 1, LUA_TFUNCTION);
    lua_State *co = lua_newthread(L);
    lua_pushvalue(L, 1);
    lua_xmove(L, co, 1);
    return 1;
}

static int co_yield(lua_State *L)
{
    G(L)->preempting = 0;
    charge(L, 4 * lua_gettop(L));
    return lua_yield(L, lua_gettop(L));
}

static int co_status(lua_State *L)
{
    lua_State *co = lua_tothread(L, 1);
    luaL_argcheck(L, co, 1, "coroutine expected");
    lua_Debug ar;
    const char *s = "dead";
    if (co == L) s = "running";
    else if (lua_status(co) == LUA_YIELD) s = "suspended";
    else if (lua_status(co) == LUA_OK) {
        if (lua_getstack(co, 0, &ar) > 0) s = "normal";
        else if (lua_gettop(co)) s = "suspended";
    }
    lua_pushstring(L, s);
    return 1;
}

// ---- tables ----

static int t_add(lua_State *L)
{
    if (!lua_istable(L, 1) || lua_isnone(L, 2)) return 0;
    lua_settop(L, 3);
    int n = int(lua_rawlen(L, 1)) + 1, at = n;
    if (!lua_isnil(L, 3)) {
        at = int(lua_tointeger(L, 3));
        if (at < 1 || at > n) return luaL_error(L, "bad argument to 'add' (position out of bounds)");
        charge(L, at_least(0, 2 * (n - at)));
    }
    for (int i = n; i > at; --i) { lua_rawgeti(L, 1, i - 1); lua_rawseti(L, 1, i); }
    lua_pushvalue(L, 2);
    lua_rawseti(L, 1, at);
    lua_pushvalue(L, 2);
    return 1;
}

static int remove_at(lua_State *L, int i, int n)
{
    lua_rawgeti(L, 1, i);
    for (; i < n; ++i) { lua_rawgeti(L, 1, i + 1); lua_rawseti(L, 1, i); }
    lua_pushnil(L);
    lua_rawseti(L, 1, n);
    return 1;
}

static int t_del(lua_State *L)
{
    if (!lua_istable(L, 1)) return 0;
    lua_settop(L, 2);
    const int n = int(lua_rawlen(L, 1));
    charge(L, 2 * n);
    for (int i = 1; i <= n; ++i) {
        lua_rawgeti(L, 1, i);
        const bool same = lua_compare(L, -1, 2, LUA_OPEQ);
        lua_pop(L, 1);
        if (same) return remove_at(L, i, n);
    }
    return 0;
}

static int t_deli(lua_State *L)
{
    if (!lua_istable(L, 1) || lua_isnil(L, 2)) return 0; // deli(t, nil) does nothing
    const int n = int(lua_rawlen(L, 1));
    const int i = lua_isnone(L, 2) ? n : int(lua_tointeger(L, 2));
    charge(L, at_least(2, 2 * (n - i)));
    return i >= 1 && i <= n ? remove_at(L, i, n) : 0;
}

// Pushes item i of what all() goes through: a table's, or a string's letter.
static void push_item(lua_State *L, int i)
{
    const int from = lua_upvalueindex(1);
    if (lua_istable(L, from)) { lua_rawgeti(L, from, i); return; }
    size_t n;
    const char *s = lua_tolstring(L, from, &n);
    if (i >= 1 && size_t(i) <= n) lua_pushlstring(L, s + i - 1, 1);
    else lua_pushnil(L);
}

// What PICO-8 charges for a pass depends on whether it steps on, how many holes it skips, and if it is the end.
static int all_next(lua_State *L)
{
    TValue *up = clCvalue(L->ci->func)->upvalue;
    if (ttistable(up)) { // as below, straight from the table: some carts spend most of their time here
        Table *t = hvalue(up);
        int i = nvalue(up + 1).bits(), cost = -5;
        const TValue *v = luaH_getint(t, i);
        if (luaV_rawequalobj(v, up + 2)) { v = luaH_getint(t, ++i); cost = 0; }
        if (ttisnil(v)) for (const int n = luaH_getn(t); ttisnil(v) && i <= n; cost += 21) v = luaH_getint(t, ++i);
        setnvalue(up + 1, z8::fix32::frombits(i));
        setobj(L, up + 2, v);
        luaC_barrier(L, clCvalue(L->ci->func), v);
        const bool end = ttisnil(v);
        charge(L, end ? cost + 8 : cost);
        if (end) return 0;
        setobj2s(L, L->top, v);
        ++L->top;
        return 1;
    }
    int i = lua_tonumber(L, lua_upvalueindex(2)).bits(); // as bits: tables can have more than 32767 items
    lua_settop(L, 0);
    push_item(L, i);
    int cost = -5;
    if (lua_rawequal(L, 1, lua_upvalueindex(3))) { ++i; cost = 0; } // else it was deleted, or this is the first
    lua_settop(L, 0);
    push_item(L, i);
    for (const int n = int(lua_rawlen(L, lua_upvalueindex(1))); lua_isnil(L, 1) && i <= n; cost += 21) { // a hole
        lua_settop(L, 0);
        push_item(L, ++i);
    }
    lua_pushnumber(L, z8::fix32::frombits(i));
    lua_replace(L, lua_upvalueindex(2));
    const bool end = lua_isnil(L, 1);
    charge(L, end ? cost + 8 : cost);
    lua_pushvalue(L, 1);
    lua_replace(L, lua_upvalueindex(3));
    return end ? 0 : 1;
}

static int all_none(lua_State *L)
{
    charge(L, 2);
    return 0;
}

static int t_all(lua_State *L)
{
    lua_settop(L, 1);
    const bool nothing = lua_isnil(L, 1);
    if (!nothing && !lua_istable(L, 1) && lua_type(L, 1) != LUA_TSTRING)
        return luaL_error(L, "attempt to index a %s value", luaL_typename(L, 1));
    const int n = nothing ? 0 : int(lua_rawlen(L, 1));
    if (!n) {
        charge(L, nothing ? 6 : 10);
        lua_pushcfunction(L, all_none);
        return 1;
    }
    charge(L, 24 - 2 * std::min(n, 16)); // the first 16 items are cheaper
    lua_pushnumber(L, z8::fix32::frombits(1));
    lua_pushnil(L);
    lua_pushcclosure(L, all_next, 3);
    return 1;
}

// ---- memory, maths, text ----

template<int SIZE> static int m_peek(lua_State *L)
{
    const uint8_t *ram = running->core().ram;
    uint32_t at = uint32_t(lua_tointeger(L, 1));
    const int n = lua_isnoneornil(L, 2) ? 1 : int(lua_tointeger(L, 2));
    if (n < 1 || n > 32767) return 0;
    charge(L, at_least(0, 2 * n - 4));
    luaL_checkstack(L, n, "too many values");
    for (int i = 0; i < n; ++i) {
        uint32_t v = 0;
        for (int b = 0; b < SIZE; ++b) v |= uint32_t(ram[yap8c_where(ram, at++)]) << 8 * b;
        if (SIZE == 4) lua_pushnumber(L, z8::fix32::frombits(int32_t(v)));
        else lua_pushinteger(L, SIZE == 2 ? int16_t(v) : int(v));
    }
    return n;
}

template<int SIZE> static int m_poke(lua_State *L)
{
    uint8_t *ram = running->core().ram;
    uint32_t at = uint32_t(lua_tointeger(L, 1));
    const int n = std::max(lua_gettop(L) - 1, 1); // poke(a) writes a 0
    charge(L, at_least(0, 2 * n - 4));
    for (int i = 0; i < n; ++i) {
        uint32_t v = uint32_t(lua_tonumber(L, i + 2).bits());
        if (SIZE != 4) v >>= 16;
        if ((at & 0xffff) - 0x5f20 < 8) wrote(ram, int(at & 0xffff), SIZE);
        for (int b = 0; b < SIZE; ++b) ram[yap8c_where(ram, at++)] = uint8_t(v >> 8 * b);
    }
    lua_pushinteger(L, 0);
    return 1;
}

static int m_memcpy(lua_State *L)
{
    const int to = int(lua_tointeger(L, 1)) & 0xffff, from = int(lua_tointeger(L, 2)) & 0xffff;
    int n = int(int16_t(lua_tointeger(L, 3)));
    if (n <= 0) return 0; // lengths over 32767 are negative numbers, and do nothing
    if (to == from) return 0; // costs nothing
    charge(L, at_least(2, (n + 1) / 4 * 2));
    if (n > 0x10000 - to) n = 0x10000 - to;
    if (n > 0x10000 - from) n = 0x10000 - from;
    copy_memory(running->core().ram, to, from, n);
    wrote(running->core().ram, to, n);
    return 0;
}

static int m_memset(lua_State *L)
{
    const int to = int(lua_tointeger(L, 1)) & 0xffff;
    int n = int(int16_t(lua_tointeger(L, 3)));
    if (n <= 0) return 0; // lengths over 32767 are negative numbers, and do nothing
    charge(L, at_least(2, (n + 1) / 4 * 2));
    if (n > 0x10000 - to) n = 0x10000 - to;
    fill_memory(running->core().ram, to, int(lua_tointeger(L, 2)), n);
    wrote(running->core().ram, to, n);
    return 0;
}

static int t_pack(lua_State *L)
{
    const int n = lua_gettop(L);
    charge(L, at_least(2, 4 * n));
    lua_createtable(L, n, 1);
    lua_insert(L, 1);
    for (int i = n; i >= 1; --i) lua_rawseti(L, 1, i);
    lua_pushinteger(L, n);
    lua_setfield(L, 1, "n");
    return 1;
}

static int t_unpack(lua_State *L)
{
    luaL_checktype(L, 1, LUA_TTABLE);
    const int a = lua_isnoneornil(L, 2) ? 1 : int(lua_tointeger(L, 2));
    const int b = lua_isnoneornil(L, 3) ? int(lua_rawlen(L, 1)) : int(lua_tointeger(L, 3));
    if (a > b) return 0;
    charge(L, 4 * (b - a + 1));
    luaL_checkstack(L, b - a + 1, "too many results to unpack");
    for (int i = a; i <= b; ++i) lua_rawgeti(L, 1, i);
    return b - a + 1;
}

static int t_count(lua_State *L)
{
    if (!lua_istable(L, 1)) return 0;
    lua_settop(L, 2);
    const int n = int(lua_rawlen(L, 1));
    charge(L, lua_isnil(L, 2) ? 2 : 2 * n);
    if (lua_isnil(L, 2)) { lua_pushinteger(L, n); return 1; }
    int found = 0;
    for (int i = 1; i <= n; ++i) {
        lua_rawgeti(L, 1, i);
        found += lua_compare(L, -1, 2, LUA_OPEQ);
        lua_pop(L, 1);
    }
    lua_pushinteger(L, found);
    return 1;
}

// The state is at 0x5f44, where carts can see it.
static uint32_t next_random(Core &c)
{
    uint32_t r[2];
    std::memcpy(r, c.ram + 0x5f44, 8);
    r[0] = (r[0] << 16 | r[0] >> 16) + r[1];
    r[1] += r[0];
    std::memcpy(c.ram + 0x5f44, r, 8);
    return r[0];
}

void seed_random(Core &c, uint32_t seed)
{
    seed &= 0x7fffffffU;
    if (!seed) seed = 0xdeadbeefU;
    const uint32_t r[2] = {seed ^ 0xbead29baU, seed};
    std::memcpy(c.ram + 0x5f44, r, 8);
    for (int i = 0; i < 32; ++i) next_random(c);
}

static int m_srand(lua_State *L)
{
    charge(L, 16);
    seed_random(running->core(), uint32_t(lua_tonumber(L, 1).bits()));
    lua_pushinteger(L, 0);
    return 1;
}

static int m_rnd(lua_State *L)
{
    charge(L, 8);
    Core &c = running->core();
    if (lua_istable(L, 1)) {
        const uint32_t n = uint32_t(lua_rawlen(L, 1));
        if (n) lua_rawgeti(L, 1, int((next_random(c) >> 8) % n) + 1);
        else lua_pushnil(L);
        return 1;
    }
    const uint32_t range = lua_isnone(L, 1) ? 0x10000u : uint32_t(lua_tonumber(L, 1).bits());
    lua_pushnumber(L, z8::fix32::frombits(range ? int32_t(next_random(c) % range) : 0));
    return 1;
}

static int s_sub(lua_State *L)
{
    size_t len;
    const char *s = lua_tolstring(L, 1, &len);
    if (!s) return 0;
    int a = lua_isnoneornil(L, 2) ? 1 : int(lua_tointeger(L, 2));
    int b = lua_type(L, 3) != LUA_TNUMBER ? -1 : int(lua_tointeger(L, 3));
    if (a < 0) a += int(len) + 1;
    if (b < 0) b += int(len) + 1;
    if (a < 1) a = 1;
    if (b > int(len)) b = int(len);
    if (a <= b) charge(L, at_least(2, (b - a + 1) & ~1));
    if (a > b) lua_pushliteral(L, "");
    else lua_pushlstring(L, s + a - 1, size_t(b - a + 1));
    return 1;
}

static const luaL_Reg api[] = {
    {"cocreate", co_create}, {"coresume", co_resume}, {"yield", co_yield}, {"costatus", co_status},
    {"add", t_add}, {"del", t_del}, {"deli", t_deli}, {"all", t_all},
    {"peek", m_peek<1>}, {"peek2", m_peek<2>}, {"peek4", m_peek<4>},
    {"poke", m_poke<1>}, {"poke2", m_poke<2>}, {"poke4", m_poke<4>}, {"memcpy", m_memcpy}, {"memset", m_memset},
    {"pack", t_pack}, {"unpack", t_unpack}, {"count", t_count}, {"rnd", m_rnd}, {"srand", m_srand},
    {"sub", s_sub},
    {nullptr, nullptr}
};

const void *const api_hidden[] = {
    reinterpret_cast<const void *>(co_continue), reinterpret_cast<const void *>(all_next), reinterpret_cast<const void *>(all_none),
    reinterpret_cast<const void *>(api_step), reinterpret_cast<const void *>(api_due),
    reinterpret_cast<const void *>(print_continue),
    reinterpret_cast<const void *>(yap8c_basecont[0]), reinterpret_cast<const void *>(yap8c_basecont[1]),
    reinterpret_cast<const void *>(yap8c_basecont[2]),
};
const size_t api_hidden_count = sizeof(api_hidden) / sizeof(*api_hidden);

void open_api(lua_State *L)
{
    luaL_requiref(L, "_G", luaopen_base, 1);
    lua_pop(L, 1);
    luaopen_pico8(L);
    luaL_setfuncs(L, api, 0);
    open_draw_api(L);
    for (const char *name : {"dofile", "loadfile", "loadstring", "collectgarbage", 
                             "pcall", "xpcall", "error", "tonumber", "_G", "_VERSION"}) {
        lua_pushnil(L);
        lua_setfield(L, -2, name);
    }
    lua_pop(L, 1);
}

} // namespace yap8c
