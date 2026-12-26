// yap8c - Copyright (C) 2026 yap8c contributors. GPL-3.0-or-later.
// Fills, frees and refills a block with pieces of changing sizes, and checks that none overlap
// and that freed memory can be used again for any other size.
#include "arena.h"
#include "luaconf.h"
#include "machine.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <vector>
using namespace yap8c;
struct Piece { char *p; size_t n; char mark; };
static uint32_t s_random = 1;
static uint32_t rnd(uint32_t n) { s_random = s_random * 1664525u + 1013904223u; return (s_random >> 8) % n; }
static void die(const char *why) { std::printf("arena: %s\n", why); std::exit(1); }
static void check(const Piece &x) { for (size_t i = 0; i < x.n; ++i) if (x.p[i] != x.mark) die("a piece was overwritten"); }

int main()
{
    void *block = nullptr;
    if (posix_memalign(&block, 4096, YAP8C_ARENA_SIZE)) return 1;
    Arena &a = *static_cast<Arena *>(block);
    a.init(sizeof(Arena), YAP8C_ARENA_SIZE);
    std::vector<Piece> all;
    size_t used = 0, least = ~size_t(0);
    // Each round prefers another size, as games do when they load a new level.
    for (int round = 0; round < 40; ++round) {
        const size_t about = size_t(16) << rnd(9);
        while (true) {
            const size_t n = rnd(20) ? about / 2 + rnd(uint32_t(about)) + 1 : rnd(100000) + 1;
            char *p = static_cast<char *>(Arena::lua(&a, nullptr, 0, n));
            if (!p) break;
            if (uintptr_t(p) % 16 || p < a.base() + sizeof(Arena) || p + n > a.base() + YAP8C_ARENA_SIZE) die("a piece outside the block");
            all.push_back({p, n, char(rnd(256))});
            std::memset(p, all.back().mark, n);
            used += n;
            if (!rnd(4)) { // resize one
                Piece &x = all[rnd(uint32_t(all.size()))];
                const size_t to = x.n / 2 + rnd(uint32_t(x.n)) + 1;
                char *q = static_cast<char *>(Arena::lua(&a, x.p, x.n, to));
                if (!q) break;
                x.p = q;
                const size_t kept = x.n < to ? x.n : to;
                for (size_t i = 0; i < kept; ++i) if (q[i] != x.mark) die("a resized piece lost its contents");
                std::memset(q, x.mark, to);
                used += to - x.n;
                x.n = to;
            }
        }
        if (used < least) least = used;
        for (const Piece &x : all) check(x);
        std::vector<Piece> kept;
        for (const Piece &x : all)
            if (rnd(3)) { Arena::lua(&a, x.p, x.n, 0); used -= x.n; }
            else kept.push_back(x);
        all.swap(kept);
    }
    for (const Piece &x : all) { check(x); Arena::lua(&a, x.p, x.n, 0); }
    a.tidy();
    if (a.high > sizeof(Arena) + 16 || a.runs) die("not everything came back");

    // Carts as full as PICO-8 allows, which keep replacing everything they hold with other things.
    const char *const kinds[] = {"{x=i,y=2,z=3,w=4}", "{i,2,3,4,5,6,7,8,9}", "function() return i end", "\"some text that is long \"..i", "cocreate(function() return i end)"};
    for (const char *kind : kinds) for (const char *other : kinds) {
        if (kind == other) continue;
        auto m = std::make_unique<Machine>();
        m->load(std::string("f=function(i) return ") + kind + " end g=function(i) return " + other + " end k={} n=0\n"
                "while stat(99)<1700 and n<30000 do for j=1,100 do n+=1 k[n]=f(n) end end\n"
                "for r=1,3 do for i=1,n do local v=f(i) v=g(i) if (i+r)%5==0 then k[i]=f(i) end end end poke(0x4300,99)");
        for (int i = 0; i < 3000 && !m->core().finished; ++i) m->tick();
        if (m->core().ram[0x4300] != 99) die(m->error.empty() ? "a full cart did not finish" : m->error.c_str());
    }
    std::printf("arena: ok, at least %zu%% full before running out\n", least * 100 / YAP8C_ARENA_SIZE);
}
