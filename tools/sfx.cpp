// yap8c - Copyright (C) 2026 yap8c contributors. GPL-3.0-or-later.
// yap8c_sfx CART.p8 REF_PREFIX [-v N] : plays each sound of a cart and compares it with the
// recordings REF_PREFIX_0.wav ... that PICO-8 exported. PICO-8 starts a sound wherever the
// last one left the wave, so that place is looked for first. OURS=prefix: writes our samples. HEARD=1: also how different they sound, in decibels: the
// mean difference of 24 bands of pitch, moment by moment while there is sound ("now") and over the whole sound ("overall"), and in brackets
// the most between runs of ours that only differ in their random numbers.
#include "cart.h"
#include "sound.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <memory>
#include <sstream>
#include <vector>
using namespace yap8c;

static std::string slurp(const std::string &p) { std::ifstream f(p, std::ios::binary); std::stringstream s; s << f.rdbuf(); return s.str(); }
static int LEAD = 30; // silence before an exported sound: 30 samples on a handheld and 2 in the Linux machine, where all else is the same
static std::vector<uint8_t> ram(0x10000);

static auto s = std::make_unique<Sound>(), was = std::make_unique<Sound>(); // was: when the last sound had ended

static void render(int n, uint32_t at, uint32_t at2, int ticks, std::vector<int> &out)
{
    *s = *was;
    Sound::Channel &c = s->channels[0];
    c.voices[0].wave.at = at; c.voices[0].wave.at2 = at2;
    s->sfx(ram.data(), n, 0, 0, 0);
    out.resize(size_t(ticks) * 183);
    int32_t b[183];
    for (int t = 0; t < ticks; ++t) { s->tick(ram.data(), b, false); std::copy(b, b + 183, out.begin() + t * 183); }
}

// Loudness in 24 bands as wide as the ear's, for every 46 ms.
using Bands = std::array<double, 24>;
static std::vector<Bands> bands(const std::vector<int> &v, size_t from)
{
    constexpr int N = 2048;
    static const int edge[25] = {20, 100, 200, 300, 400, 510, 630, 770, 920, 1080, 1270, 1480, 1720, 2000, 2320, 2700, 3150, 3700, 4400, 5300, 6400, 7700, 9000, 10000, 11025};
    std::vector<Bands> out;
    for (size_t at = from; at < v.size(); at += N / 2) {
        std::vector<std::complex<double>> f(N);
        for (int i = 0, j = 0; i < N; ++i) {
            f[size_t(j)] = at + size_t(i) < v.size() ? v[at + size_t(i)] * (.5 - .5 * std::cos(6.283185307 * i / N)) : 0;
            int bit = N / 2; while (j & bit) { j ^= bit; bit /= 2; } j |= bit;
        }
        for (int m = 2; m <= N; m *= 2) for (int k = 0; k < m / 2; ++k) {
            const auto w = std::polar(1., -6.283185307 * k / m);
            for (int i = k; i < N; i += m) { const auto a = f[size_t(i)], b = f[size_t(i + m / 2)] * w; f[size_t(i)] = a + b; f[size_t(i + m / 2)] = a - b; }
        }
        Bands e{};
        for (int k = 1, b = 0; k < N / 2; ++k) { while (b < 23 && k * 22050. / N >= edge[b + 1]) ++b; e[size_t(b)] += std::norm(f[size_t(k)]) / N; }
        out.push_back(e);
    }
    return out;
}
// Bands much quieter than the loudest one, or than speech, count as silent.
static double apart(const Bands &a, const Bands &b)
{
    double top = 3e5, sum = 0; int n = 0;
    for (int i = 0; i < 24; ++i) top = std::max({top, a[size_t(i)], b[size_t(i)]});
    for (int i = 0; i < 24; ++i) if (a[size_t(i)] > top / 3000 || b[size_t(i)] > top / 3000) { sum += std::abs(10 * std::log10((a[size_t(i)] + top / 3000) / (b[size_t(i)] + top / 3000))); ++n; }
    return n ? sum / n : 0;
}
static std::pair<double, double> heard(const std::vector<Bands> &a, const std::vector<Bands> &b)
{
    double now = 0; Bands x{}, y{}; int loud = 0;
    const size_t n = std::min(a.size(), b.size());
    for (size_t t = 0; t < n; ++t) { now += apart(a[t], b[t]); loud += *std::max_element(a[t].begin(), a[t].end()) > 100 || *std::max_element(b[t].begin(), b[t].end()) > 100; for (size_t i = 0; i < 24; ++i) { x[i] += a[t][i] / double(n); y[i] += b[t][i] / double(n); } }
    return {now / std::max(loud, 1), apart(x, y)}; // silence says nothing
}

int main(int argc, char **argv)
{
    if (argc < 3) return 2;
    const int only = argc > 4 ? std::atoi(argv[4]) : -1;
    Cart cart; std::string error;
    if (!parse_cart(slurp(argv[1]), argv[1], [](const std::string &, std::string &) { return false; }, cart, error)) return 1;
    std::memcpy(ram.data(), cart.rom, sizeof cart.rom);
    int good = 0, all = 0;
    was->reset();
    for (int n = 0; n < 64; ++n) { // the first one that isn't silent tells. Later ones may begin with the end of the one before.
        const std::string w = slurp(std::string(argv[2]) + "_" + std::to_string(n) + ".wav");
        size_t i = 44;
        while (i < w.size() && !w[i]) ++i;
        if (i < w.size()) { if (i < 44 + 2 * 30) LEAD = 2; break; }
    }
    for (int n = 0; n < 64; ++n) {
        if (only >= 0 && n > only) break;
        const std::string w = slurp(std::string(argv[2]) + "_" + std::to_string(n) + ".wav");
        if (w.size() < 46) continue;
        std::vector<int> ref((w.size() - 44) / 2);
        for (size_t i = 0; i < ref.size(); ++i) ref[i] = int16_t(uint8_t(w[44 + i * 2]) | uint8_t(w[45 + i * 2]) << 8);
        size_t from = 0;
        while (from < ref.size() && !ref[from]) ++from;
        if (from == ref.size()) { std::vector<int> none; render(n, was->channels[0].voices[0].wave.at, was->channels[0].voices[0].wave.at2, int(ref.size() / 183), none); *was = *s; continue; }
        const int ticks = int(ref.size() / 183), first = int(from / 183) + 1;
        int look = std::min(ticks, first + 1);
        std::vector<int> v;
        auto far = [&](uint32_t a, uint32_t b, int t) {
            render(n, a, b, t, v);
            double e = 0;
            for (int i = 0; i + LEAD < int(ref.size()) && i < int(v.size()); ++i) e += std::abs(v[i] - ref[i + LEAD]);
            return e;
        };
        uint32_t a = was->channels[0].voices[0].wave.at & 65535, b = was->channels[0].voices[0].wave.at2 & 131071;
        const uint32_t a0 = a, b0 = b;
        const double plain = far(a, b, ticks);
        double best = far(a, b, look);
        const bool two = far(0, 0, look) != far(0, 23456, look);
        for (uint32_t x = 0; x < 65536; x += 1024) for (uint32_t y = 0; y < 65536; y += two ? 1024 : 65536) { const double e = far(x, y, look); if (e < best) best = e, a = x, b = y; }
        const int longer = std::min(ticks, first + 12);
        for (int pass = 0; pass < 2; ++pass, look = longer, best = far(a, b, look)) for (int step = pass ? 64 : 1024; step; step /= 2) for (int more = 1; more;) {
            more = 0;
            for (int d : {-step, step}) {
                double e = far(a + d & 65535, b, look); if (e < best) best = e, a = a + d & 65535, more = 1;
                e = far(a, b + d & 65535, look); if (e < best) best = e, b = b + d & 65535, more = 1;
            }
        }
        { // the second wave counts to 131072, and may only show half of that at first
            double low = 1e18; uint32_t pick = b;
            for (uint32_t k = 0; k < 4; ++k) { const double e = far(a, b + k * 32768 & 131071, ticks); if (e < low) low = e, pick = b + k * 32768 & 131071; }
            b = pick;
        }
        const bool ran_on = far(a, b, ticks) >= plain;
        if (ran_on) far(a0, b0, ticks);
        const Sound before = *was;
        *was = *s; was->channels[0].sfx.sfx = -1;
        int worst = 0, off = 0, count = 0, begin = -1; double sum = 0, power = 0, ours = 0;
        for (size_t i = 0; i + LEAD < ref.size(); ++i) {
            const int d = std::abs(v[i] - ref[i + LEAD]);
            worst = std::max(worst, d); if (d > 160) { ++off; if (begin < 0) begin = int(i); }
            ++count; sum += double(d) * d; power += double(ref[i + LEAD]) * ref[i + LEAD]; ours += double(v[i]) * v[i];
        }
        ++all; const bool ok = off * 200 <= count; good += ok;
        if (only >= 0 ? n == only : !ok) std::printf("%2d%s: %.1f%% of samples differ, from tick %d, sample %d; error %.4f, loudness %.3f\n", n, ran_on ? "" : "*", off * 100. / count, begin / 183, begin, std::sqrt(sum / power), std::sqrt(ours / power));
        if (const char *d = std::getenv("OURS")) { std::ofstream o(d + std::to_string(n)); for (int x : v) o << x << "\n"; }
        if (std::getenv("HEARD") && (only >= 0 ? n == only : !ok)) {
            const auto theirs = bands(ref, LEAD), ours_ = bands(v, 0);
            std::vector<int> v2;
            const Sound end = *s;
            const uint32_t k = a, k2 = b;
            const Sound keep = *was;
            const auto [now, all_] = heard(theirs, ours_);
            double now2 = 0, all2 = 0;
            for (uint32_t other : {0x55aa1234u, 1u, 0x7fffffffu, 0x0f0f1111u}) { // some come out one of two ways
                *was = before;
                for (auto &c : was->channels[0].voices) c.wave.random ^= other;
                render(n, ran_on ? a0 : k, ran_on ? b0 : k2, ticks, v2);
                const auto [x, y] = heard(bands(v2, 0), ours_);
                now2 = std::max(now2, x); all2 = std::max(all2, y);
            }
            *was = keep; *s = end;
            std::printf("   %2d heard: now %.1f (%.1f), overall %.1f (%.1f)\n", n, now, now2, all_, all2);
        }
        if (n == only) for (int t = 0; t < ticks; ++t) { // error and loudness of each bad tick
            double e = 0, r = 0, m = 0;
            for (int i = t * 183; i < t * 183 + 183 && i + LEAD < int(ref.size()); ++i) { const double q = ref[i + LEAD], d = v[i] - q; e += d * d; r += q * q; m += double(v[i]) * v[i]; }
            if (e > (r + 1e6) * .0025) std::printf("[tick %d note %d+%d: error %.2f, ours %.0f, theirs %.0f] ", t, t / ram[0x3200 + n * 68 + 65], t % ram[0x3200 + n * 68 + 65], std::sqrt(e / (r + 1)), std::sqrt(m / 183), std::sqrt(r / 183));
        }
        if (n == only) std::puts("");
        std::fflush(stdout);
    }
    std::printf("%s: %d of %d sounds match\n", argv[1], good, all);
}
