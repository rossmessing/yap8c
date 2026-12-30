// yap8c - Copyright (C) 2026 yap8c contributors. GPL-3.0-or-later.
// Circles follow zepto8 by Sam Hocevar (WTFPL). Everything is checked against PICO-8 0.2.7's output.
#include "draw.h"
#include "yap8c_memory.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>

namespace yap8c {

void copy_into(uint8_t *ram, int to, const uint8_t *from, int n)
{
    for (int i = 0; i < n; ++i) ram[yap8c_where(ram, unsigned(to + i))] = from[i];
}

void copy_memory(uint8_t *ram, int to, int from, int n)
{
    if (ram[0x5f54] == 0 && ram[0x5f55] == 0x60) { std::memmove(ram + to, ram + from, size_t(n)); return; }
    // Backwards when the end of what is copied would be written over first
    if (to > from) for (int i = n; i--;) ram[yap8c_where(ram, unsigned(to + i))] = ram[yap8c_where(ram, unsigned(from + i))];
    else for (int i = 0; i < n; ++i) ram[yap8c_where(ram, unsigned(to + i))] = ram[yap8c_where(ram, unsigned(from + i))];
}

void fill_memory(uint8_t *ram, int to, int v, int n)
{
    for (; n > 0 && to <= 0x5f55; ++to, --n) ram[yap8c_where(ram, unsigned(to))] = uint8_t(v); // may change the pages
    if (n <= 0) return;
    if (ram[0x5f55] == 0x60) std::memset(ram + to, v, size_t(n));
    else for (int i = 0; i < n; ++i) ram[yap8c_where(ram, unsigned(to + i))] = uint8_t(v);
}

static int even(int n) { return n < 2 ? 2 : n & ~1; }

void reset_draw_state(uint8_t *ram)
{
    static const uint8_t second[16] = {0x00, 0x01, 0x12, 0x13, 0x24, 0x15, 0xd6, 0x67, 0x48, 0x49, 0x9a, 0x3b, 0xdc, 0x5d, 0x8e, 0xef};
    uint8_t rng[8];
    std::memcpy(rng, ram + 0x5f44, 8);
    std::memset(ram + 0x5f00, 0, 0x80);
    wrote(ram, 0x5f00, 0x80);
    std::memcpy(ram + 0x5f44, rng, 8);
    for (int i = 0; i < 16; ++i) ram[0x5f00 + i] = ram[0x5f10 + i] = uint8_t(i);
    ram[0x5f00] = 0x10;
    ram[0x5f22] = ram[0x5f23] = 128;
    ram[0x5f25] = 6;
    ram[0x5f55] = 0x60;
    ram[0x5f56] = 0x20;
    ram[0x5f57] = 0x80;
    ram[0x5f5e] = 0xff;
    std::memcpy(ram + 0x5f60, second, 16);
}

Draw::Draw(uint8_t *r) : ram(r)
{
    // Only whole 8 KB pages that hold pixels can be drawn to or from.
    screen = ram + yap8c_page(ram[0x5f55], 0x60);
    sheet = ram + yap8c_page(ram[0x5f54], 0);
    camx = int16_t(ram[0x5f28] | ram[0x5f29] << 8);
    camy = int16_t(ram[0x5f2a] | ram[0x5f2b] << 8);
    x0 = std::min<int>(ram[0x5f20], 128);
    y0 = std::min<int>(ram[0x5f21], 128);
    x1 = std::min<int>(ram[0x5f22], 128);
    y1 = std::min<int>(ram[0x5f23], 128);
    write = ram[0x5f5e] & 15;
    read = ram[0x5f5e] >> 4;
    masked = ram[0x5f5e] != 0xff && ram[0x5f5e];
    patterned = ram[0x5f33] & 2;
}

Ink Draw::ink() const
{
    const uint8_t pen = ram[0x5f25];
    Ink k;
    k.on = ram[0x5f00 + (pen & 15)] & 15;
    k.off = ram[0x5f00 + (pen >> 4)] & 15;
    k.pattern = uint16_t(ram[0x5f31] | ram[0x5f32] << 8);
    k.clear = ram[0x5f33] & 1;
    k.invert = false;
    if (ram[0x5f33] & 4) {
        const uint8_t both = ram[0x5f60 + k.on];
        k.on = both & 15;
        k.off = both >> 4;
    }
    return k;
}

Ink Draw::ink(int32_t c)
{
    ram[0x5f25] = uint8_t(c >> 16);
    if (c & 0x10000000 && ram[0x5f34] & 1) {
        ram[0x5f31] = uint8_t(c);
        ram[0x5f32] = uint8_t(c >> 8);
        ram[0x5f33] = uint8_t(c >> 24 & 7);
        patterned = ram[0x5f33] & 2;
    }
    Ink k = ink();
    k.invert = (c & 0x18000000) == 0x18000000 && ram[0x5f34] & 2;
    return k;
}

void Draw::raw(int x, int y, int c)
{
    uint8_t &b = screen[y * 64 + (x >> 1)];
    if (masked) {
        const int old = b >> (x & 1) * 4 & 15;
        c = (old & ~write) | (c & write & read);
    }
    b = x & 1 ? uint8_t((b & 0x0f) | c << 4) : uint8_t((b & 0xf0) | c);
}

static inline bool holed(uint16_t pattern, int x, int y) { return pattern >> (15 - (x & 3) - 4 * (y & 3)) & 1; }

int Draw::dot(int x, int y, const Ink &k)
{
    if (x < x0 || x >= x1 || y < y0 || y >= y1) return 0;
    if (k.pattern && holed(k.pattern, x, y)) { if (!k.clear) raw(x, y, k.off); }
    else raw(x, y, k.on);
    return 0;
}

void Draw::span(int ax, int bx, int y, const Ink &k)
{
    if (y < y0 || y >= y1) return;
    if (ax > bx) std::swap(ax, bx);
    ax = std::max(ax, x0);
    bx = std::min(bx, x1 - 1);
    if (ax > bx) return;
    if (k.pattern || masked) { for (; ax <= bx; ++ax) dot(ax, y, k); return; }
    if (ax & 1) raw(ax++, y, k.on);
    if (!(bx & 1) && bx >= ax) raw(bx--, y, k.on);
    if (bx > ax) std::memset(screen + y * 64 + ax / 2, k.on * 0x11, size_t(bx - ax + 1) / 2);
}

int Draw::cls(int c)
{
    std::memset(screen, (c & 15) * 0x11, 0x2000);
    ram[0x5f20] = ram[0x5f21] = 0;
    for (int at : {0x5f24, 0x5f26, 0x5f27}) set_cursor(ram, at, 0);
    ram[0x5f22] = ram[0x5f23] = 128;
    return 2048;
}

// PICO-8 steps lines in 16.16 fixed point from their top end, with the slope rounded towards zero,
// even when that end is far outside the screen.
struct Slope
{
    int64_t top, start, slope;
    Slope(int from, int to, int64_t base, int64_t rise, bool flat)
    {
        if (flat ? rise < 0 : from > to) { std::swap(from, to); base += rise; rise = -rise; }
        const int64_t run = std::abs(int64_t(to) - from);
        top = from;
        start = base * 65536 + 0x8000;
        slope = run ? rise * 65536 / run : 0;
    }
    int64_t at(int a) const { return start + slope * std::abs(a - top); }
    int operator()(int a) const { return int(at(a) >> 16); }
};

int Draw::line(int ax, int ay, int bx, int by, const Ink &k)
{
    const bool flat = std::abs(bx - ax) >= std::abs(by - ay);
    const int step = flat ? (ax <= bx ? 1 : -1) : (ay <= by ? 1 : -1);
    const int from = flat ? ax : ay, to = flat ? bx : by;
    const int lo = flat ? x0 : y0, hi = (flat ? x1 : y1) - 1;
    const int64_t rise = flat ? by - ay : bx - ax, base = flat ? ay : ax;
    const Slope b_at(from, to, base, rise, flat);
    int first = std::min(std::max(from, lo), hi), last = std::min(std::max(to, lo), hi);
    if ((ax < x0 && bx < x0) || (ay < y0 && by < y0) || (ax >= x1 && bx >= x1) || (ay >= y1 && by >= y1) || lo > hi) return 2;
    const int64_t edge = int64_t(flat ? y0 : x0) * 65536;
    int n = 0;
    for (int a = first; ; a += step) {
        const int b = b_at(a);
        // A point exactly on the first edge of the clip area counts as outside.
        if (b_at.at(a) != edge) { if (flat) dot(a, b, k); else dot(b, a, k); }
        n += flat ? b >= y0 && b < y1 : b >= x0 && b < x1;
        if (a == last) break;
    }
    return rise ? n ? even(n) : 0 : even(n / 8);
}

int Draw::rect(int ax, int ay, int bx, int by, const Ink &k)
{
    if (ax > bx) std::swap(ax, bx);
    if (ay > by) std::swap(ay, by);
    span(ax, bx, ay, k);
    if (by != ay) span(ax, bx, by, k);
    int n = 0;
    const int w = std::max(0, std::min(bx, x1 - 1) - std::max(ax, x0) + 1), h = std::max(0, std::min(by, y1 - 1) - std::max(ay, y0) + 1);
    if (ay >= y0 && ay < y1) n += w;
    if (by >= y0 && by < y1) n += w;
    for (int y = std::max(ay + 1, y0); y < std::min(by, y1); ++y) { dot(ax, y, k); if (bx != ax) dot(bx, y, k); }
    if (ax >= x0 && ax < x1) n += h;
    if (bx >= x0 && bx < x1) n += h;
    return even((n - 1) / 8);
}

int Draw::rectfill(int ax, int ay, int bx, int by, const Ink &k)
{
    if (ax > bx) std::swap(ax, bx);
    if (ay > by) std::swap(ay, by);
    if (k.invert) {
        for (int y = y0; y < y1; ++y) {
            if (y < ay || y > by) { span(x0, x1 - 1, y, k); continue; }
            if (ax > x0) span(x0, ax - 1, y, k);
            if (bx < x1 - 1) span(bx + 1, x1 - 1, y, k);
        }
        const int w = std::min(bx, x1 - 1) - std::max(ax, x0) + 1, h = std::min(by, y1 - 1) - std::max(ay, y0) + 1;
        return even(((x1 - x0) * (y1 - y0) - std::max(w, 0) * std::max(h, 0)) / 8);
    }
    const int w = std::min(bx, x1 - 1) - std::max(ax, x0) + 1;
    ay = std::max(ay, y0);
    by = std::min(by, y1 - 1);
    for (int y = ay; y <= by; ++y) span(ax, bx, y, k);
    return w > 0 && by >= ay ? even(w * (by - ay + 1) / 8) : 0;
}

// Half-widths of a circle of radius r, by distance from its middle row. Returns the time it takes.
static int circle_rows(int r, int *half)
{
    int steps = 0;
    for (int dx = r, dy = 0, err = 0; dx >= dy; ) {
        steps += dx > dy ? 2 : 1;
        if (dy <= 260) half[dy] = std::max(half[dy], dx);
        if (dx <= 260) half[dx] = std::max(half[dx], dy);
        ++dy;
        if (err < r - 1) err += 1 + 2 * dy;
        else { --dx; err += 1 + 2 * (dy - dx); }
    }
    return steps;
}

// Is all that can be seen inside the square inside this circle?
static bool surrounds(const Draw &d, int x, int y, int r)
{
    return std::max({x - d.x0, d.x1 - 1 - x, y - d.y0, d.y1 - 1 - y}) * 181 <= r * 128;
}

int Draw::circ(int x, int y, int r, int more, const Ink &k)
{
    const int u = x + more, v = y + more; // the centre of the right and of the lower half
    if (r < 0 || u + r < x0 || x - r >= x1 || v + r < y0 || y - r >= y1 || surrounds(*this, x, y, r)) return 2;
    int cost = 0, last = 0;
    for (int dx = r, dy = 0, err = 0; dx >= dy; ) {
        cost += 10;
        if (dx - dy < 2) last = dx - dy;
        dot(u + dx, v + dy, k); dot(x - dx, v + dy, k); dot(u + dx, y - dy, k); dot(x - dx, y - dy, k);
        dot(u + dy, v + dx, k); dot(x - dy, v + dx, k); dot(u + dy, y - dx, k); dot(x - dy, y - dx, k);
        ++dy;
        if (err < r - 1) err += 1 + 2 * dy;
        else { --dx; err += 1 + 2 * (dy - dx); }
    }
    return even(cost - (last ? 4 : 10) + 4 * more);
}

int Draw::circfill(int x, int y, int r, int more, const Ink &k)
{
    const int u = x + more, v = y + more;
    if (k.invert) {
        int half[261], left = 0; // pixels
        std::fill(half, half + 261, -1);
        const int steps = r > 0 ? circle_rows(r, half) : r ? 0 : (half[0] = 0);
        const bool seen = r >= 0 && u + r >= x0 && x - r < x1 && v + r >= y0 && y - r < y1 && !surrounds(*this, x, y, r);
        for (int py = y0; py < y1; ++py) {
            const int from = std::abs(py - (py > y ? v : y)), h = from <= 260 ? half[from] : -1;
            if (h < 0) { span(x0, x1 - 1, py, k); left += x1 - x0; continue; }
            left += x1 - x0 - std::max(0, std::min(u + h, x1 - 1) - std::max(x - h, x0) + 1);
            if (x - h > x0) span(x0, x - h - 1, py, k);
            if (u + h < x1 - 1) span(u + h + 1, x1 - 1, py, k);
        }
        return even(left / 8 + (seen ? steps : 0));
    }
    if (r < 0 || u + r < x0 || x - r >= x1 || v + r < y0 || y - r >= y1) return 2;
    int pixels = 0, steps = 0;
    auto row = [&](int py, int h) {
        const int w = std::min(u + h, x1 - 1) - std::max(x - h, x0) + 1;
        if (py < y0 || py >= y1 || w <= 0) return;
        span(x - h, u + h, py, k);
        pixels += w;
    };
    for (int dx = r, dy = 0, err = 0; dx >= dy; ) {
        steps += dx > dy ? 2 : 1;
        row(v + dy, dx);
        if (dy || more) row(y - dy, dx);
        const int was = dx, at = dy;
        ++dy;
        if (err < r - 1) err += 1 + 2 * dy;
        else { --dx; err += 1 + 2 * (dy - dx); }
        if (dx != was && was != at) { row(v + was, at); row(y - was, at); } // widest at this height
    }
    return even(pixels / 8 + (surrounds(*this, x, y, r) ? 0 : steps)); // or as cls()
}

// Ovals and rounded corners are quarter ellipses around whole pixels: radii a and b
// count the pixels beyond the centre one. The curve is rounded both row by row and
// column by column, and PICO-8 keeps the pixels of both.
static int curve(int y, int a, int b)
{
    return b ? int(a * std::sqrt(1 - double(y) * y / (double(b) * b)) + .5) : a;
}

static int reach(int y, int a, int b) // farthest filled pixel in row y
{
    if (y <= 0 || !b) return a;
    const double t = (y - .5) / b;
    return std::max(curve(y, a, b), int(a * std::sqrt(1 - t * t)));
}

// Centres: (l, t) for the top left quarter, (r, u) for the bottom right one.
void Draw::arcs(int l, int t, int r, int u, int a, int b, const Ink &k)
{
    auto rows = [&](int y, int c, int sign) {
        for (int j = 0; j <= b; ++j) {
            const int py = c + j * sign;
            if (sign < 0 ? py < y0 : py >= y1) break;
            if (py < y0 || py >= y1) { if (sign < 0) j = std::max(j, c - y1); else j = std::max(j, y0 - c - 1); continue; }
            const int x = curve(j, a, b);
            dot(l - x, py, k);
            dot(r + x, py, k);
        }
        (void)y;
    };
    auto columns = [&](int c, int sign) {
        for (int i = 0; i <= a; ++i) {
            const int px = c + i * sign;
            if (sign < 0 ? px < x0 : px >= x1) break;
            if (px < x0 || px >= x1) { if (sign < 0) i = std::max(i, c - x1); else i = std::max(i, x0 - c - 1); continue; }
            const int y = curve(i, b, a);
            dot(px, t - y, k);
            dot(px, u + y, k);
        }
    };
    rows(0, t, -1);
    rows(0, u, 1);
    columns(l, -1);
    columns(r, 1);
}

int Draw::fill_arcs(int l, int t, int r, int u, int a, int b, const Ink &k)
{
    int area = 0;
    for (int y = y0; y < y1; ++y) {
        const int j = std::max(std::max(t - y, y - u), 0);
        if (j > b) { if (k.invert) span(x0, x1 - 1, y, k); continue; }
        const int x = reach(j, a, b), from = l - x, to = r + x;
        if (k.invert) {
            if (from > x0) span(x0, from - 1, y, k);
            if (to < x1 - 1) span(to + 1, x1 - 1, y, k);
        }
        else span(from, to, y, k);
        area += std::max(0, std::min(to, x1 - 1) - std::max(from, x0) + 1);
    }
    return area;
}

static bool order(int &ax, int &ay, int &bx, int &by)
{
    if (ax > bx) std::swap(ax, bx);
    if (ay > by) std::swap(ay, by);
    return true;
}

int Draw::oval(int ax, int ay, int bx, int by, const Ink &k)
{
    order(ax, ay, bx, by);
    if (bx < x0 || ax >= x1 || by < y0 || ay >= y1) return 2;
    const int a = (bx - ax) / 2, b = (by - ay) / 2;
    arcs(ax + a, ay + b, bx - a, by - b, a, b, k);
    return even(int(5 * std::hypot(float(bx - ax + 1) / 2, float(by - ay + 1) / 2)));
}

int Draw::ovalfill(int ax, int ay, int bx, int by, const Ink &k)
{
    order(ax, ay, bx, by);
    if (!k.invert && (bx < x0 || ax >= x1 || by < y0 || ay >= y1)) return 2;
    const int a = (bx - ax) / 2, b = (by - ay) / 2;
    const int area = fill_arcs(ax + a, ay + b, bx - a, by - b, a, b, k);
    const bool seen = bx >= x0 && ax < x1 && by >= y0 && ay < y1 && area < (x1 - x0) * (y1 - y0);
    if (k.invert) return even(int(((x1 - x0) * (y1 - y0) - area) / 8 + (seen ? .53f * std::hypot(float(bx - ax + 1), float(by - ay + 1)) : 0)));
    return even(int(area / 8 + .53f * std::hypot(float(bx - ax + 1), float(by - ay + 1))));
}

int Draw::rrect(int x, int y, int w, int h, int r, const Ink &k)
{
    if (w <= 0 || h <= 0) return 2;
    r = std::min(r, (std::min(w, h) - 2) / 2);
    if (r <= 0) return rect(x, y, x + w - 1, y + h - 1, k);
    const int a = r + 1, l = x + a, t = y + a, rr = x + w - 1 - a, u = y + h - 1 - a;
    arcs(l, t, rr, u, a, a, k);
    if (rr > l) { span(l, rr, y, k); span(l, rr, y + h - 1, k); }
    for (int py = std::max(t, y0); py <= std::min(u, y1 - 1); ++py) { dot(x, py, k); dot(x + w - 1, py, k); }
    return even((w + h) * 2 / 8 + r * 5);
}

int Draw::rrectfill(int x, int y, int w, int h, int r, const Ink &k)
{
    if (w <= 0 || h <= 0) return 2;
    r = std::min(r, (std::min(w, h) - 2) / 2);
    if (r <= 0) return rectfill(x, y, x + w - 1, y + h - 1, k);
    const int a = r + 1;
    const int area = fill_arcs(x + a, y + a, x + w - 1 - a, y + h - 1 - a, a, a, k);
    return even((k.invert ? (x1 - x0) * (y1 - y0) - area : area) / 8 + r);
}

inline void Draw::sprite_dot(int x, int y, int texel)
{
    const uint8_t p = ram[0x5f00 + texel];
    if (p & 0xf0) return;
    if (!patterned) { raw(x, y, p); return; }
    const uint8_t both = ram[0x5f60 + p];
    if (!holed(uint16_t(ram[0x5f31] | ram[0x5f32] << 8), x, y)) raw(x, y, both & 15);
    else if (!(ram[0x5f33] & 1)) raw(x, y, both >> 4);
}

int Draw::sspr_cost(int dx, int dy, int dw, int dh) const
{
    const int ax = std::max(dx, x0), bx = std::min(dx + dw, x1), ay = std::max(dy, y0), by = std::min(dy + dh, y1);
    return ax >= bx || ay >= by ? 2 : (bx - ax) * (by - ay) * 2;
}

int Draw::sspr(int sx, int sy, int sw, int sh, int dx, int dy, int dw, int dh, bool fx, bool fy)
{
    if (dw < 0) { dw = -dw; dx -= dw; fx = !fx; }
    if (dh < 0) { dh = -dh; dy -= dh; fy = !fy; }
    const int ax = std::max(dx, x0), bx = std::min(dx + dw, x1), ay = std::max(dy, y0), by = std::min(dy + dh, y1);
    if (ax >= bx || ay >= by || !sw || !sh || sw > 128 || sh > 128) return 2;
    // Each pixel shows the source under its centre, in 16.16 steps.
    const int64_t ux = (int64_t(sw) << 16) / dw, uy = (int64_t(sh) << 16) / dh;
    // Only the part on the sheet is drawn, and flips stay within that part.
    const int l = std::max(sx, 0), r = std::min(sx + sw, 128), t = std::max(sy, 0), u = std::min(sy + sh, 128);
    int column[128];
    for (int x = ax; x < bx; ++x) {
        const int i = sx + int((ux * (x - dx) + ux / 2) >> 16);
        column[x] = i < l || i >= r ? -1 : fx ? l + r - 1 - i : i;
    }
    for (int y = ay; y < by; ++y) {
        const int j = sy + int((uy * (y - dy) + uy / 2) >> 16);
        if (j < t || j >= u) continue;
        const uint8_t *row = sheet + (fy ? t + u - 1 - j : j) * 64;
        for (int x = ax; x < bx; ++x) {
            const int tx = column[x];
            if (tx >= 0) sprite_dot(x, y, row[tx >> 1] >> (tx & 1) * 4 & 15);
        }
    }
    return (bx - ax) * (by - ay) * 2;
}

int Draw::map_height() const
{
    const int at = ram[0x5f56];
    return (at >= 0x80 ? (0x100 - at) << 8 : 0x2000) / map_width();
}

// Where a cell is, or -1. Maps that start at 0x2000 go on at 0x1000, the lower half of the sprite sheet. Ones that start
// there end with it, also when 0x5f54 points the sprites elsewhere. (In PICO-8, peek() can't see what mset() writes to those; here it can.)
int Draw::map_cell(int x, int y) const
{
    int page = ram[0x5f56], at = y * map_width() + x;
    if (page >= 0x80) return page * 256 + at;
    if (page < 0x10 || page >= 0x40) page = 0x20;
    if (page >= 0x30) page -= 0x20;
    const int end = page < 0x20 ? 0x2000 : 0x4000;
    at += page * 256;
    if (at >= end) return -1;
    return at >= 0x3000 ? at - 0x2000 : at;
}

int Draw::map_get(int x, int y) const
{
    const int at = map_cell(x, y);
    return at < 0 ? 0 : ram[at];
}

int Draw::map(int cx, int cy, int sx, int sy, int cw, int ch, int layers)
{
    const int mw = map_width(), mh = map_height();
    const bool zero = ram[0x5f36] & 8;
    const int outside = ram[0x5f36] & 0x10 ? ram[0x5f5a] : 0; // cells beyond the map
    int cost = 0;
    // First and last cells that touch the clip rectangle
    const int i0 = std::max(0, (x0 - sx) >> 3), i1 = std::min(cw, (x1 - 1 - sx + 8) >> 3);
    const int j0 = std::max(0, (y0 - sy) >> 3), j1 = std::min(ch, (y1 - 1 - sy + 8) >> 3);
    for (int j = j0; j < j1; ++j)
        for (int i = i0; i < i1; ++i) {
            const int mx = cx + i, my = cy + j;
            const int n = mx >= 0 && my >= 0 && mx < mw && my < mh ? map_get(mx, my) : outside;
            if ((!n && !zero) || (layers && !(ram[0x3000 + n] & layers))) continue;
            const int dx = sx + i * 8, dy = sy + j * 8;
            const int ax = std::max(dx, x0), bx = std::min(dx + 8, x1), ay = std::max(dy, y0), by = std::min(dy + 8, y1);
            if (ax >= bx || ay >= by) continue;
            for (int y = ay; y < by; ++y) {
                const uint8_t *row = sheet + ((n >> 4) * 8 + y - dy) * 64 + (n & 15) * 4;
                for (int x = ax; x < bx; ++x) sprite_dot(x, y, row[(x - dx) >> 1] >> ((x - dx) & 1) * 4 & 15);
            }
            cost += (bx - ax) * (by - ay) * 2;
        }
    return std::max(cost, 2);
}

int Draw::tline(int ax, int ay, int bx, int by, int32_t mx, int32_t my, int32_t mdx, int32_t mdy, int layers, int bits)
{
    const bool flat = std::abs(bx - ax) >= std::abs(by - ay);
    const int step = flat ? (ax <= bx ? 1 : -1) : (ay <= by ? 1 : -1);
    const int from = flat ? ax : ay, to = flat ? bx : by, lo = flat ? x0 : y0, hi = (flat ? x1 : y1) - 1;
    const int64_t rise = flat ? by - ay : bx - ax, base = flat ? ay : ax;
    const Slope b_at(from, to, base, rise, flat);
    if (lo > hi || (from < lo && to < lo) || (from > hi && to > hi)) return 2;
    const int first = std::min(std::max(from, lo), hi), last = std::min(std::max(to, lo), hi);
    const int mw = map_width(), mh = map_height();
    const bool zero = ram[0x5f36] & 8;
    const int outside = ram[0x5f36] & 0x10 ? ram[0x5f5a] : 0; // cells beyond the map
    // A mask, so sizes other than powers of two skip cells
    const int loopx = (ram[0x5f38] ? ram[0x5f38] : 256) - 1, loopy = (ram[0x5f39] ? ram[0x5f39] : 256) - 1, cell = (bits + 3) & 31;
    uint32_t u = uint32_t(mx) + uint32_t(mdx) * uint32_t(std::abs(first - from));
    uint32_t v = uint32_t(my) + uint32_t(mdy) * uint32_t(std::abs(first - from));
    const int64_t edge = int64_t(flat ? y0 : x0) * 65536;
    int n = 0;
    for (int a = first; ; a += step, u += uint32_t(mdx), v += uint32_t(mdy)) {
        const int b = b_at(a);
        const int x = flat ? a : b, y = flat ? b : a;
        if (x >= x0 && x < x1 && y >= y0 && y < y1 && b_at.at(a) != edge) { // as in line
            ++n;
            const int cx = (int32_t(u) >> cell & loopx) + ram[0x5f3a], cy = (int32_t(v) >> cell & loopy) + ram[0x5f3b];
            const int s = cx < mw && cy < mh ? map_get(cx, cy) : outside;
            if ((s || zero) && (!layers || ram[0x3000 + s] & layers))
                sprite_dot(x, y, sheet_get((s & 15) * 8 + int(u >> bits & 7), (s >> 4) * 8 + int(v >> bits & 7)));
        }
        if (a == last) break;
    }
    return std::max(2, n * 4);
}

} // namespace yap8c
