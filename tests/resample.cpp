// yap8c - Copyright (C) 2026 yap8c contributors. GPL-3.0-or-later.
// Sends pure tones through the core's conversion, refresh by refresh, and measures what comes out that isn't the tone.
#include "../src/libretro/resample.h"
#include <cstdio>
#include <cstring>
#include <memory>
#include <vector>

int main()
{
    const auto r = std::make_unique<Resampler>();
    const double turn = 6.28318530717959;
    bool good = true;
    for (int rate : {44100, 48000})
        for (int first : {0, 1}) // which of the two lengths comes first
            for (double tone : {100., 1000., 4000., 8000., 9500.}) {
                int16_t in[Resampler::BEFORE + 368] = {}, out[Resampler::most(368) * 2];
                std::vector<double> y;
                size_t t = 0, count = 0;
                for (int frame = 0; frame < 60; ++frame) {
                    std::memmove(in, in + count, Resampler::BEFORE * sizeof *in);
                    count = 367 + ((frame + first) & 1);
                    for (size_t i = 0; i < count; ++i, ++t) in[Resampler::BEFORE + i] = int16_t(std::lround(16000 * std::sin(turn * tone * double(t) / 22050)));
                    const size_t n = r->run(in, count, rate, out);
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
                const bool ok = y.size() == size_t(56 * rate / 60) && std::fabs(loud / 16000 - 1) < 0.02 && noise < -60;
                std::printf("%s %d Hz, tone %4.0f Hz: level %.3f, the rest %.0f dB\n", ok ? "ok " : "BAD", rate, tone, loud / 16000, noise);
                good = good && ok;
            }
    return !good;
}
