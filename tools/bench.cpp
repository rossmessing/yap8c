// yap8c - Copyright (C) 2026 yap8c contributors. GPL-3.0-or-later.
// Times save states against an object-walking serialiser (Eris), and the Lua
// loop at a full virtual CPU budget. Self-contained, for running on handhelds.
#include "machine.h"
#include "lua.h"
#include "lauxlib.h"
#include "lstate.h"
#include "eris.h"
#include "api.h"
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <vector>
using namespace yap8c;

static int unused(lua_State *) { return 0; }
lua_CFunction __perm_strlib_gmatch_aux = unused, __perm_corolib_luaB_auxwrap = unused;

static double now()
{
    return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now().time_since_epoch()).count();
}
template<typename F> static double median(int n, F f)
{
    std::vector<double> t;
    for (int i = 0; i < n; ++i) { const double a = now(); f(); t.push_back(now() - a); }
    std::sort(t.begin(), t.end());
    return t[t.size() / 2];
}

// Maps API functions to names and back, the way an Eris-based core has to.
static int perms(lua_State *L, bool back)
{
    lua_newtable(L);
    lua_pushglobaltable(L);
    int n = 0;
    for (lua_pushnil(L); lua_next(L, -2); lua_pop(L, 1))
        if (lua_tocfunction(L, -1)) {
            if (back) { lua_pushfstring(L, "f%s", lua_tostring(L, -2)); lua_pushvalue(L, -2); }
            else { lua_pushvalue(L, -1); lua_pushfstring(L, "f%s", lua_tostring(L, -3)); }
            lua_rawset(L, -6);
            ++n;
        }
    lua_pop(L, 1);
    return n;
}

static void states(const char *name, const char *src, bool eris = true)
{
    Machine m;
    if (!m.load(src)) { std::printf("%s: %s\n", name, m.error.c_str()); return; }
    for (int i = 0; i < 30; ++i) m.tick();
    if (!m.error.empty()) { std::printf("%s: %s\n", name, m.error.c_str()); return; }
    std::vector<char> buf(Machine::state_size_max());
    size_t size = 0;
    const double s = median(41, [&] { size = m.save(buf.data(), buf.size()); });
    const double r = median(41, [&] { m.restore(buf.data(), size); });
    Machine other;
    const double mv = median(21, [&] { other.restore(buf.data(), size); });

    std::printf("%-8s block %5zu KB  save %7.3f  restore %7.3f  moved %7.3f", name, size >> 10, s, r, mv);
    if (!eris) { std::puts(""); return; }
    lua_State *L = m.core().L;
    Running scope(&m);
    size_t esize = 0;
    int bad = 0;
    const double es = median(11, [&] {
        lua_settop(L, 0);
        lua_pushcfunction(L, [](lua_State *L) {
            perms(L, false);
            lua_getglobal(L, "data");
            eris_persist(L, 1, 2);
            return 1;
        });
        if (lua_pcall(L, 0, 1, 0)) { ++bad; if (bad == 1) std::puts(lua_tostring(L, -1)); }
        else lua_tolstring(L, -1, &esize);
    });
    const double er = median(11, [&] {
        lua_pushcfunction(L, [](lua_State *L) {
            perms(L, true);
            lua_pushvalue(L, 1);
            eris_unpersist(L, 2, 3);
            return 1;
        });
        lua_pushvalue(L, 1);
        if (lua_pcall(L, 1, 1, 0)) { ++bad; std::puts(lua_tostring(L, -1)); }
        lua_settop(L, 1);
        lua_gc(L, LUA_GCCOLLECT, 0);
    });
    std::printf(" | eris %5zu KB  save %7.3f  restore+gc %7.3f ms%s\n", esize >> 10, es, er, bad ? "  (eris failed)" : "");
}

static void speed(const char *name, const char *src)
{
    Machine m;
    if (!m.load(src)) { std::printf("%s: %s\n", name, m.error.c_str()); return; }
    m.tick();
    std::vector<double> t;
    for (int i = 0; i < 240; ++i) { const double a = now(); m.tick(); t.push_back(now() - a); }
    if (m.core().dropped < 200) std::printf("(%s did not stay over budget) ", name);
    double sum = 0;
    for (double v : t) sum += v;
    std::sort(t.begin(), t.end());
    std::printf("%-8s mean %6.3f ms  worst %6.3f ms of the 16.667 ms available\n", name, sum / 240, t.back());
}

int main()
{
    std::puts("save states (ms, median)");
    states("small", "data={} for i=1,200 do add(data,{x=i,y=i*2,n=\"a\"..i}) end function _draw() end");
    states("medium", "data={} for i=1,4000 do add(data,{x=i,y=i*2,n=\"a\"..i}) end function _draw() end");
    states("large", "data={} for i=1,14000 do add(data,{x=i,y=i*2,z={i}}) end function _draw() end", false); // Eris runs out of room here
    std::puts("one 60 Hz host frame with the cart using 100% of its CPU");
    speed("maths", "a,b=1,2 while true do local x,y=3,4 for i=1,1000 do x=(x+y*i)&0x7f y=x-i end end");
    speed("tables", "t={} for i=1,200 do t[i]={x=i,y=0} end while true do for i=1,#t do local o=t[i] o.x+=1 o.y=o.x end end");
    speed("calls", "function f(a) return a+1 end while true do local s=0 for i=1,1000 do s=f(s) end end");
    speed("objects", "while true do local t={} for i=1,50 do add(t,{x=i}) end for o in all(t) do o.x=\"k\"..o.x end end");
    return 0;
}
