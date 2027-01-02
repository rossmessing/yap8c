// yap8c - Copyright (C) 2026 yap8c contributors. GPL-3.0-or-later.
// PICO-8 makes 22050 samples a second, and devices want 44100 or 48000. Left to the player it can come out harsh: RetroArch on
// muOS and MinUI just repeat samples. So the points between are worked out here, and the player has nothing left to do.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>

struct Resampler {
    static constexpr int TAPS = 32, BEFORE = 32; // samples that count for each point, and samples of the past that takes
    static constexpr int STEPS = 320;            // 22050 / 48000 is 147 / 320, so points lie at 320 places between two samples
    static constexpr size_t most(size_t count) { return count * 2 + 96; } // points that come out, each for left and right
    float part[STEPS][TAPS]; // a sinc under a Kaiser window
    Resampler()
    {
        auto bessel = [](double v) { double sum = 1, t = 1; for (int k = 1; k < 30; ++k) { t *= v * v / (4. * k * k); sum += t; } return sum; };
        for (int s = 0; s < STEPS; ++s) {
            double sum = 0, d[TAPS];
            for (int i = 0; i < TAPS; ++i) {
                const double x = i - (TAPS / 2 - 1) - double(s) / STEPS, r = x / (TAPS / 2 + .5), angle = 3.14159265358979 * x;
                sum += d[i] = (std::fabs(x) < 1e-9 ? 1 : std::sin(angle) / angle) * bessel(7 * std::sqrt(1 - r * r));
            }
            for (int i = 0; i < TAPS; ++i) part[s][i] = float(d[i] / sum);
        }
    }
    // in: BEFORE old samples and then the new ones of one refresh, 367 and 368 in turns. They become rate / 60 points, where rate
    // may be a little off to keep up with the screen. left: how far the first point lies into the refresh, kept from one to the next.
    size_t run(const int16_t *in, size_t count, double rate, double &left, int16_t *out) const
    {
        if (!count) return 0;
        const double start = count & 1 ? 0 : .5, step = 22050 / rate; // two refreshes are 735 samples, and the second starts half a sample late
        size_t points = 0;
        for (; points < most(count); ++points) {
            const double along = left + double(points) * step;
            if (along > 367.5 - 1e-6) break;
            const double at = (start + along) * STEPS + 1e-6;
            const size_t place = size_t(at);
            const float between = float(at - double(place));
            float v = sum(in, place);
            if (between > 1e-3f) v += (sum(in, place + 1) - v) * between; // never for 44100 and 48000 themselves
            const int16_t point = int16_t(std::clamp(std::lround(v), -32768l, 32767l));
            *out++ = point; *out++ = point;
        }
        left += double(points) * step - 367.5;
        if (std::fabs(left) < 1e-5) left = 0;
        return points;
    }
private:
    float sum(const int16_t *in, size_t place) const
    {
        const int16_t *from = in + place / STEPS;
        const float *p = part[place % STEPS];
        float v[4] = {}; // four at a time, which most processors can do at once
        for (int i = 0; i < TAPS; i += 4) for (int k = 0; k < 4; ++k) v[k] += p[i + k] * float(from[i + k]);
        return v[0] + v[1] + v[2] + v[3];
    }
};
