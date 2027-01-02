// yap8c - Copyright (C) 2026 yap8c contributors. GPL-3.0-or-later.
#include "machine.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <memory>
#include <sstream>
using namespace yap8c;
static int failures;
#define CHECK(x) do { if (!(x)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #x); ++failures; } } while (0)
static std::string slurp(const char *p) { std::ifstream f(p, std::ios::binary); std::stringstream s; s << f.rdbuf(); return s.str(); }
static std::string go(Machine &m, int n) { m.output.clear(); for (int i = 0; i < n; ++i) m.tick(); return m.output; }

static std::string save(const Machine &m, bool numbered = false)
{
    std::string s(m.state_size(), '\0');
    CHECK(m.save(&s[0], s.size(), numbered) == s.size());
    return s;
}

int main(int argc, char **argv)
{
    if (argc == 5 && !std::strcmp(argv[1], "resume")) { // resume state ticks source: from another process
        Machine same, m; // the first in a process gets the same address each time, the second another
        CHECK(m.load("x=1"));
        const std::string s = slurp(argv[2]);
        if (!m.restore(s.data(), s.size())) { std::puts("refused"); return 1; }
        std::fputs(go(m, std::atoi(argv[3])).c_str(), stdout);
        // Two players online: from the same state on, every byte stays the same.
        const std::string from = slurp((std::string(argv[2]) + ".online").c_str()), to = slurp((std::string(argv[2]) + ".later").c_str());
        CHECK(same.load("y=2"));
        go(same, 5);
        same.own_clock = false;
        if (!same.restore(from.data(), from.size())) { std::puts("refused"); return 1; }
        go(same, 200);
        const std::string got = save(same, true);
        // Only 64-bit builds make addresses the same everywhere. With 32 bits the block may still get the same one by chance, but not the rest.
        if (sizeof(void *) < 8 || got.compare(16, 8, to, 16, 8)) std::fputs("(other addresses: not compared)\n", stderr);
        else if (got != to) { std::puts("not the same bytes"); return 1; }
        CHECK(m.restore(from.data(), from.size())); // and this works anywhere
        CHECK(go(m, 200) == same.output);
        return failures;
    }
    const std::string src = slurp(argv[1]);
    const int total = 900;
    std::string whole;
    { Machine m; CHECK(m.load(src)); whole = go(m, total); CHECK(m.error.empty()); if (!m.error.empty()) std::puts(m.error.c_str()); }
    CHECK(whole.size() > 5000);
    { Machine m; CHECK(m.load(src)); CHECK(go(m, total) == whole); }

    Machine m; // before the other one, so that it gets the usual address
    auto other = std::make_unique<Machine>();
    CHECK(other->load("y={} for i=1,500 do y[i]={} end"));
    go(*other, 3);
    int points = 0;
    CHECK(m.load(src));
    std::string before;
    for (int at = 0; at < total - 60; at += 7) {
        const std::string s = save(m);
        const std::string rest = go(m, 60);
        CHECK(m.restore(s.data(), s.size()));                  // same block
        CHECK(go(m, 60) == rest);
        CHECK(other->restore(s.data(), s.size()));             // moved block
        CHECK(go(*other, 60) == rest);
        const std::string s2 = save(*other);                   // and back again
        const std::string rest2 = go(*other, 30);
        CHECK(m.restore(s2.data(), s2.size()));
        CHECK(go(m, 30) == rest2);
        CHECK(m.restore(s.data(), s.size()));
        before += go(m, 7);
        ++points;
    }
    CHECK(whole.compare(0, before.size(), before) == 0);

    std::string bad = save(m);
    bad[5] ^= 1;
    CHECK(!m.restore(bad.data(), bad.size()));
    CHECK(!m.restore(bad.data(), 10));

    Machine loop;                                              // must not hang
    CHECK(loop.load("while true do end"));
    for (int i = 0; i < 100; ++i) loop.tick();
    CHECK(loop.core().dropped > 90);
    CHECK(loop.load("c=cocreate(function() while true do end end) coresume(c)"));
    for (int i = 0; i < 100; ++i) loop.tick();
    CHECK(loop.core().dropped > 90);

    if (argc > 2) { // leave a state and its expected continuation for a second process
        Machine w; CHECK(w.load(src)); go(w, 333);
        const std::string s = save(w);
        std::ofstream(std::string(argv[2]) + ".state", std::ios::binary) << s;
        std::ofstream(std::string(argv[2]) + ".want", std::ios::binary) << go(w, 200);
    }
    if (argc > 2) {
        CHECK(m.load(src)); // the first Machine that is still there has the usual address
        m.own_clock = false;
        go(m, 333);
        std::ofstream(std::string(argv[2]) + ".state.online", std::ios::binary) << save(m, true);
        go(m, 200);
        std::ofstream(std::string(argv[2]) + ".state.later", std::ios::binary) << save(m, true);
    }
    std::printf("%d save points, %d failures\n", points, failures);
    return failures != 0;
}
