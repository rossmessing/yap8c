// yap8c - Copyright (C) 2026 yap8c contributors. GPL-3.0-or-later.
// frames NAME BOOT REF OTHER [PICTURES]: how many of REF's pictures (from sdl_watch.c or watch.cpp)
// does OTHER show too, in the same order? BOOT holds start-up pictures to leave out.
// PICTURES gets REF's first missing picture and the closest one from OTHER.
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <set>
#include <string>
#include <vector>
typedef std::vector<std::string> Film;
static Film read(const char *p)
{
    std::ifstream f(p, std::ios::binary);
    Film out; std::string s(16384, 0);
    while (f.read(&s[0], 16384)) out.push_back(s);
    return out;
}
static int apart(const std::string &a, const std::string &b) { int n = 0; for (int i = 0; i < 16384; ++i) n += a[size_t(i)] != b[size_t(i)]; return n; }
// The first time a cart uses the extra 16 colours, PICO-8 0.2.7 shows a sparse grid of dots over a
// few pictures, all in even rows (text and shapes there are thinned too). They are not in the cart's
// screen memory, so a difference of only that kind is none.
static bool dots(const std::string &a, const std::string &b)
{
    int n = 0, m = 0;
    for (int i = 0; i < 16384; ++i) if (a[size_t(i)] != b[size_t(i)]) { if (i / 128 % 2) return false; ++n; m += i % 8 < 2; }
    return n > 600 && m * 10 > n * 6;
}
int main(int argc, char **argv)
{
    if (argc < 5) return 2;
    const Film boot = read(argv[2]), all = read(argv[3]), other = read(argv[4]);
    const std::set<std::string> skip(boot.begin(), boot.end());
    Film ref;
    bool started = false;
    for (const std::string &s : all) { if (!started && skip.count(s)) continue; started = true; ref.push_back(s); }
    size_t at = 0, found = 0; int first = -1;
    std::vector<int> miss;
    for (size_t i = 0; i < ref.size(); ++i) {
        size_t k = at;
        while (k < other.size() && other[k] != ref[i]) ++k;
        if (k < other.size()) { at = k + 1; ++found; continue; }
        k = at > 3 ? at - 3 : 0;
        while (k < other.size() && k < at + 60 && !dots(ref[i], other[k])) ++k;
        if (k < other.size() && k < at + 60) { ++found; continue; }
        if (first < 0) first = int(i);
        if (miss.size() >= 60) continue;
        int best = 16384; size_t which = 0;
        const size_t lo = i > 60 ? std::min(i - 60, other.size()) : 0, hi = std::min(other.size(), i + 60);
        for (size_t j = lo; j < hi; ++j) { const int d = apart(ref[i], other[j]); if (d < best) { best = d; which = j; } }
        miss.push_back(best);
        if (miss.size() == 1 && argc > 5 && !other.empty()) { std::ofstream f(argv[5], std::ios::binary); f << ref[i] << other[which]; }
    }
    std::sort(miss.begin(), miss.end());
    std::printf("%s ref %zu other %zu same %zu first %d typical %d most %d\n", argv[1], ref.size(), other.size(), found, first, miss.empty() ? 0 : miss[miss.size() / 2], miss.empty() ? 0 : miss.back());
}
