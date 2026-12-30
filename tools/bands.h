// yap8c - Copyright (C) 2026 yap8c contributors. GPL-3.0-or-later.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <vector>
// Loudness in 24 bands as wide as the ear's, for every 46 ms.
using Bands = std::array<double, 24>;
constexpr int BAND_STEP = 1024;
template <class T> Bands bands_at(const std::vector<T> &v, size_t at)
{
    constexpr int N = 2 * BAND_STEP;
    static const int edge[25] = {20, 100, 200, 300, 400, 510, 630, 770, 920, 1080, 1270, 1480, 1720, 2000, 2320, 2700, 3150, 3700, 4400, 5300, 6400, 7700, 9000, 10000, 11025};
    static const auto turn = [] { std::vector<std::complex<double>> t(N / 2); for (int k = 0; k < N / 2; ++k) t[size_t(k)] = std::polar(1., -6.283185307 * k / N); return t; }();
    static const auto window = [] { std::vector<double> t(N); for (int i = 0; i < N; ++i) t[size_t(i)] = .5 - .5 * std::cos(6.283185307 * i / N); return t; }();
    std::vector<std::complex<double>> f(N);
    for (int i = 0, j = 0; i < N; ++i) {
        f[size_t(j)] = at + size_t(i) < v.size() ? v[at + size_t(i)] * window[size_t(i)] : 0;
        int bit = N / 2; while (j & bit) { j ^= bit; bit /= 2; } j |= bit;
    }
    for (int m = 2; m <= N; m *= 2) for (int k = 0; k < m / 2; ++k) {
        const auto w = turn[size_t(k * (N / m))];
        for (int i = k; i < N; i += m) { const auto a = f[size_t(i)], b = f[size_t(i + m / 2)] * w; f[size_t(i)] = a + b; f[size_t(i + m / 2)] = a - b; }
    }
    Bands e{};
    for (int k = 1, b = 0; k < N / 2; ++k) { while (b < 23 && k * 22050. / N >= edge[b + 1]) ++b; e[size_t(b)] += std::norm(f[size_t(k)]) / N; }
    return e;
}
inline std::vector<Bands> bands(const std::vector<int> &v, size_t from)
{
    std::vector<Bands> out;
    for (size_t at = from; at < v.size(); at += BAND_STEP) out.push_back(bands_at(v, at));
    return out;
}
// Bands much quieter than the loudest one, or than speech, count as silent.
inline double apart(const Bands &a, const Bands &b)
{
    double top = 3e5, sum = 0; int n = 0;
    for (int i = 0; i < 24; ++i) top = std::max({top, a[size_t(i)], b[size_t(i)]});
    for (int i = 0; i < 24; ++i) if (a[size_t(i)] > top / 3000 || b[size_t(i)] > top / 3000) { sum += std::abs(10 * std::log10((a[size_t(i)] + top / 3000) / (b[size_t(i)] + top / 3000))); ++n; }
    return n ? sum / n : 0;
}
