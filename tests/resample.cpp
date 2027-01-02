// yap8c - Copyright (C) 2026 yap8c contributors. GPL-3.0-or-later.
// Sends pure tones through the core's conversion, refresh by refresh, and measures what comes out that isn't the tone.
#include "../src/libretro/pace.h"
#include "../src/libretro/resample.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <vector>

int main()
{
    const auto r = std::make_unique<Resampler>();
    const double turn = 6.28318530717959;
    bool good = true;
    for (int rate : {44100, 48000, 48272, 47700}) // the last two for screens that are a little slow or fast
        for (int first : {0, 1}) // which of the two lengths comes first
            for (double tone : {100., 1000., 4000., 8000., 9500.}) {
                int16_t in[Resampler::BEFORE + 368] = {}, out[Resampler::most(368) * 2];
                std::vector<double> y;
                size_t t = 0, count = 0;
                double phase = 0;
                for (int frame = 0; frame < 60; ++frame) {
                    std::memmove(in, in + count, Resampler::BEFORE * sizeof *in);
                    count = 367 + ((frame + first) & 1);
                    for (size_t i = 0; i < count; ++i, ++t) in[Resampler::BEFORE + i] = int16_t(std::lround(16000 * std::sin(turn * tone * double(t) / 22050)));
                    const size_t n = r->run(in, count, rate, phase, out);
                    for (size_t i = 0; i < n; ++i) { if (out[i * 2] != out[i * 2 + 1]) good = false; if (frame >= 4) y.push_back(out[i * 2]); }
                }
                // the tone in it, as the best fit of a sine and a cosine, and the rest
                double ss = 0, cc = 0, sc = 0, ys = 0, yc = 0, left = 0;
                for (size_t i = 0; i < y.size(); ++i) {
                    const double w = turn * tone * double(i) / rate, sine = std::sin(w), cosine = std::cos(w);
                    ss += sine * sine; cc += cosine * cosine; sc += sine * cosine; ys += y[i] * sine; yc += y[i] * cosine;
                }
                const double det = ss * cc - sc * sc, a = (ys * cc - yc * sc) / det, b = (yc * ss - ys * sc) / det;
                for (size_t i = 0; i < y.size(); ++i) { const double w = turn * tone * double(i) / rate, d = y[i] - a * std::sin(w) - b * std::cos(w); left += d * d; }
                const double loud = std::hypot(a, b), noise = 10 * std::log10(left / double(y.size()) / (loud * loud / 2));
                const bool ok = std::abs(int(y.size()) - 56 * rate / 60) <= (rate % 100 || rate == 47700) && std::fabs(loud / 16000 - 1) < 0.02 && noise < -60;
                std::printf("%s %d Hz, tone %4.0f Hz: level %.3f, the rest %.0f dB\n", ok ? "ok " : "BAD", rate, tone, loud / 16000, noise);
                good = good && ok;
            }
    // A player like MinUI: room for 5 refreshes, waits when that is full, and takes 512 points at a time, whether they are there or not
    for (double hz : {59.4, 59.663, 60., 60.1, 60.5}) {
        Pace pace;
        double now = 0, left = 0, taken = 0;
        int have = 0, dry = 0, waits = 0, least = 9999;
        const int room = 4000;
        unsigned chance = 1;
        auto play = [&](double to, bool count) { for (; taken + 512 / 48. <= to; taken += 512 / 48.) { if (have < 512) { dry += count; have = 0; } else have -= 512; if (count) least = std::min(least, have); } };
        for (int frame = 0; frame < 60 * 600; ++frame) {
            chance = chance * 1103515245 + 12345;
            now = frame * 1000 / hz + 1 + (chance >> 16) % 200 / 100.; // starts jitter by 2 ms
            const bool count = frame > 120;
            play(now, count);
            pace.begin(now);
            auto send = [&](int n) {
                const double from = now;
                while (have + n > room) { now += 1; play(now, count); }
                have += n;
                return now - from;
            };
            if (pace.fill) for (int i = 0; i < Pace::QUIET; ++i) send(800);
            const double step = 1 / pace.stretch();
            int n = 0;
            for (; left < 800 - 1e-6; left += step) ++n;
            left -= 800;
            const double took = send(n);
            pace.sent(took);
            waits += took > 1.5 && count;
        }
        const bool ok = !dry && waits < 40;
        std::printf("%s screen %.3f Hz, 10 minutes: %d times dry, %d waits, least in reserve %.0f ms, stretch %.4f\n", ok ? "ok " : "BAD", hz, dry, waits, least / 48., pace.stretch());
        good = good && ok;
    }
    return !good;
}
