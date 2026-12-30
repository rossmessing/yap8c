// yap8c - Copyright (C) 2026 yap8c contributors. GPL-3.0-or-later.
// yap8c_heard A B PLACES [still]: how different two recordings of a game sound (16 bits, 22050 Hz). PLACES has lines "SAMPLE_A SAMPLE_B", moments
// that belong together, in order. For every 46 ms it prints "AT DIFFERENCE LOUD_A LOUD_B LAG": sample in A, decibels (bands.h; 0 if the samples are the same) at the lag that
// fits best, loudness of both, and that lag. "still": try no other lags. Used by replay_sound.py.
#include "bands.h"
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <string>
static constexpr long GRID = 128; // places in B are multiples of this, so that they serve several times
static std::vector<int16_t> load(const char *path)
{
    std::ifstream f(path, std::ios::binary);
    std::string s(std::istreambuf_iterator<char>(f), {});
    std::vector<int16_t> v(s.size() / 2);
    for (size_t i = 0; i < v.size(); ++i) v[i] = int16_t(uint8_t(s[i * 2]) | uint8_t(s[i * 2 + 1]) << 8);
    return v;
}
static double loud(const std::vector<int16_t> &v, long at)
{
    double e = 0;
    for (long i = at; i < at + 2 * BAND_STEP; ++i) if (i >= 0 && i < long(v.size())) e += double(v[size_t(i)]) * v[size_t(i)];
    return std::sqrt(e / (2 * BAND_STEP));
}
// Whether the samples agree, but for rounding.
static bool same(const std::vector<int16_t> &a, const std::vector<int16_t> &b, long at, long there)
{
    if (there < 0 || there + 2 * BAND_STEP > long(b.size())) return false;
    double e = 0, p = 0;
    for (long i = 0; i < 2 * BAND_STEP; ++i) {
        const double x = a[size_t(at + i)], d = x - b[size_t(there + i)];
        e += d * d; p += x * x;
        if (i == 63 && e > 64 * 400 + p * .05) return false;
    }
    return e <= 2 * BAND_STEP * 16 + p * .0004;
}
int main(int argc, char **argv)
{
    if (argc < 4) return 2;
    const auto a = load(argv[1]), b = load(argv[2]);
    std::vector<std::pair<long, long>> place;
    std::ifstream f(argv[3]);
    for (long x, y; f >> x >> y;) place.push_back({x, y});
    if (place.empty()) return 1;
    size_t p = 0;
    long exact = argc > 4 ? 0 : 96208; // where a sound was the same, it often is again. This is how long sdl_watch.c takes to a cart's start
    Bands none; none.fill(-1);
    std::vector<Bands> known(b.size() / GRID + 1, none);
    for (long at = 0; at + 2 * BAND_STEP < long(a.size()); at += BAND_STEP) {
        while (p + 1 < place.size() && place[p + 1].first <= at) ++p;
        const long there = (at + place[p].second - place[p].first) / GRID * GRID;
        if (exact && same(a, b, at, at + exact)) { std::printf("%ld 0 %.0f %.0f %ld\n", at, loud(a, at), loud(b, at + exact), at + exact - there); continue; }
        const Bands x = bands_at(a, size_t(at));
        double best = 1e9; long lag = 0;
        std::vector<long> lags;
        if (argc > 4) lags.push_back(0); else
        for (long d = -896; d <= 1152; d += GRID) lags.push_back(d); // sounds start up to a frame or two sooner or later
        if (argc > 4) {}
        else if (p + 1 < place.size() || at < place[0].first) { // far from any picture, time may have run as it does at the next one
            const auto &next = place[at < place[0].first ? 0 : p + 1];
            const long other = next.second - next.first - (place[p].second - place[p].first);
            if (std::abs(other) > 300) for (long d = -896; d <= 1152; d += GRID) lags.push_back(other / GRID * GRID + d);
        }
        for (long d : lags) {
            if (there + d < 0 || there + d + 2 * BAND_STEP > long(b.size())) continue;
            Bands &y = known[size_t((there + d) / GRID)];
            if (y[0] < 0) y = bands_at(b, size_t(there + d));
            const double e = apart(x, y);
            if (e < best) { best = e; lag = d; }
        }
        for (long d = lag - GRID; argc < 5 && best < 3 && d <= lag + GRID; ++d) if (loud(a, at) > 20 && same(a, b, at, there + d)) { exact = there + d - at; best = 0; lag = d; break; }
        if (best < 1e9) std::printf("%ld %.2f %.0f %.0f %ld\n", at, best, loud(a, at), loud(b, there + lag), lag);
    }
}
