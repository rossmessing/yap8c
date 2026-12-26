// yap8c - Copyright (C) 2026 yap8c contributors. GPL-3.0-or-later.
// print() and its control codes, as the PICO-8 manual describes them.
#include "draw.h"
#include "font.h"
#include "sound.h"
#include <algorithm>
#include <cstring>

namespace yap8c {

static int value(uint8_t c)
{
    return c >= '0' && c <= '9' ? c - '0' : c >= 'a' ? c - 'a' + 10 : 0;
}

namespace {
struct Style { bool pad = true, wide = false, tall = false, solid = false, invert = false, stripe = false, dots = false, under = false, custom = false; };
struct Printer {
    Draw &d;
    const uint8_t *p, *end;
    Style st;
    int cw = 0, ch = 0, cw2 = 0, tab = 0, ox = 0, oy = 0;
    int fg, bg = 0, x, y, far = 0, homex, homey, wrap = 0, tallest = 0, last = 0, cost = 76;
    int outline = 0, outline_fg = 0;
    bool hollow = false, placed, ending = true, begun = false;
    Sound *sound = nullptr;

    uint8_t next() { return p < end ? *p++ : uint8_t(0); }
    int hex(int n) { int v = 0; while (n--) v = v << 4 | (value(next()) & 15); return v; }
    int paint(int c) const { return d.ram[0x5f00 + (c & 15)] & 15; }
    void plot(int px, int py, int c) { if (px >= d.x0 && px < d.x1 && py >= d.y0 && py < d.y1) d.raw(px, py, c); }

    int width(uint8_t c) const
    {
        const uint8_t *f = d.ram + 0x5600;
        int w = c < 128 ? cw ? cw : st.custom ? f[0] : 4 : cw2 ? cw2 : cw ? cw + 4 : st.custom ? f[1] : 8;
        if (st.custom && f[5] & 1 && c >= 16) w += ((f[c / 2] >> (c & 1) * 4 & 7) ^ 4) - 4;
        return w;
    }
    int height() const { return ch ? ch : st.custom ? d.ram[0x5602] : 6; }

    void scroll(int by)
    {
        by = std::min(by, 128);
        if (by <= 0) return;
        std::memmove(d.screen, d.screen + by * 64, size_t(128 - by) * 64);
        std::memset(d.screen + (128 - by) * 64, 0, size_t(by) * 64);
        cost += 8572 * by;
        y -= by;
    }

    void glyph(const uint8_t *bits, int w, int h, int gw, int gh, bool pad, int dy)
    {
        const int sx = st.wide ? 2 : 1, sy = st.tall ? 2 : 1;
        if (!placed && !(d.ram[0x5f36] & 0x40)) scroll(y + h * sy - 128);
        // Unlike shapes, text whose position has wrapped round is not brought back by the camera.
        const int bx = x + int16_t(-d.camx) + ox, by = y + int16_t(-d.camy) + oy + dy;
        auto on = [&](int i, int j) { return i >= 0 && j >= 0 && i < gw && j < gh && bits[j] >> i & 1; };
        const int from = pad ? -1 : 0;
        if (outline)
            for (int j = 0; j < gh; ++j) for (int i = 0; i < gw; ++i) {
                if (!on(i, j)) continue;
                static const int8_t at[8][2] = {{-1, -1}, {0, -1}, {1, -1}, {-1, 0}, {1, 0}, {-1, 1}, {0, 1}, {1, 1}};
                for (int b = 0; b < 8; ++b) if (outline >> b & 1)
                    for (int v = 0; v < sy; ++v) for (int u = 0; u < sx; ++u)
                        plot(bx + i * sx + u + at[b][0], by + j * sy + v + at[b][1], outline_fg);
            }
        if (st.solid || st.invert || !hollow)
            for (int j = (st.solid || st.invert) ? from : 0; j < (st.invert ? std::min(h, 8) : h); ++j)
                for (int i = (st.solid || st.invert) ? from : 0; i < w; ++i) {
                    const bool ink = on(i, j) != st.invert;
                    if (!ink && !st.solid) continue;
                    if (ink && hollow) continue;
                    for (int v = 0; v < sy; ++v) for (int u = 0; u < sx; ++u) {
                        if (i < 0 && u + 1 < sx && !st.stripe && !st.dots) continue; // the border is one pixel thick, unless striped
                        if (j < 0 && v + 1 < sy && !st.stripe && !st.dots) continue;
                        const bool gap = st.dots ? u + 1 < sx || v : st.stripe && (st.tall ? v : u);
                        if (gap && !st.solid) continue;
                        plot(bx + i * sx + u, by + j * sy + v, ink && !gap ? fg : bg);
                    }
                }
        // One pixel thick at any size, so there are gaps under wide text, as in PICO-8.
        if (st.under) for (int i = 0; i <= w; ++i) plot(bx - sx + i, by + std::min(h, 8) * sy, fg);
        // Letters that only touch the clip area from outside cost as much as visible ones.
        const bool seen = bx < d.x1 + sx && bx + w * sx >= d.x0 && by < d.y1 + sy && by + h * sy >= d.y0;
        cost += seen ? (w <= 4 ? 36 : 8 + 7 * w) * sx * sy : 4;
        last = w * sx;
        x += last;
        tallest = std::max(tallest, h * sy);
    }

    void character(uint8_t c)
    {
        const uint8_t *f = d.ram + 0x5600;
        const int w = width(c), h = height();
        begun = true;
        if (wrap && x + w * (st.wide ? 2 : 1) > wrap) newline();
        if (st.custom) {
            const int up = f[5] & 1 && f[c / 2] >> (c & 1) * 4 & 8 ? -1 : 0;
            const int sx = ox, sy = oy;
            ox += f[3]; // never negative in PICO-8
            oy += f[4];
            glyph(f + c * 8, w, h, std::min(w, 8), std::min(h, 8), st.pad, up);
            ox = sx;
            oy = sy;
        }
        else glyph(FONT[c], w, h, std::min(w, c < 128 ? 4 : 8), std::min(h, 8), st.pad, 0);
    }

    void newline()
    {
        x = homex;
        y += tallest ? tallest : height() * (st.tall ? 2 : 1);
        tallest = 0;
    }

    void audio() // writes the notes that follow into a sound, and plays it
    {
        auto digit = [&] { return p < end && *p >= '0' && *p <= '9'; };
        int n = -1;
        if (digit()) { n = *p++ - '0'; if (digit()) n = n * 10 + *p++ - '0'; n &= 63; }
        const bool chosen = n >= 0;
        if (!chosen) {
            auto busy = [&](int k) { if (sound) for (const Sound::Channel &c : sound->channels) if (c.sfx.sfx == k || c.music.sfx == k) return true; return false; };
            for (n = 63; n > 60 && busy(n); --n) {}
        }
        uint8_t *s = d.ram + 0x3200 + n * 68;
        int filters = 0, speed = 4, from = 0, to = 0;
        for (;;) {
            if (p < end && *p == 's') { ++p; speed = value(next()); }
            else if (p < end && *p == 'l') { ++p; from = value(next()); to = value(next()); }
            else if (p < end && *p == 'z') { ++p; filters = value(next()) * 2; }
            else break;
        }
        if (p < end && *p > ' ') {
            std::memset(s, 0, 64);
            s[64] = uint8_t(filters); s[65] = uint8_t(speed); s[66] = uint8_t(from); s[67] = uint8_t(to);
            int wave = 5, loud = 5, effect = 0, octave = 3;
            for (int i = 0; p < end && *p > ' ';) {
                const uint8_t c = *p++;
                if (c == 'i') { wave = value(next()) & 7; continue; }
                if (c == 'v') { loud = value(next()) & 7; continue; }
                if (c == 'x') { effect = value(next()) & 7; continue; }
                if (c == '<') { loud = std::max(loud - 1, 0); continue; }
                if (c == '>') { loud = std::min(loud + 1, 7); continue; }
                if (i == 32) break;
                if (c == '.') { ++i; continue; }
                static const int8_t scale[7] = {9, 11, 0, 2, 4, 5, 7}; // from a. Anything else plays a c
                int key = c >= 'a' && c <= 'g' ? scale[c - 'a'] : 0;
                if (p < end && *p == '#') { ++p; ++key; }
                else if (p < end && *p == '-') { ++p; --key; }
                if (p < end && *p >= '0' && *p <= '5') octave = *p++ - '0';
                const int bits = std::clamp(key + octave * 12, 0, 63) | wave << 6 | loud << 9 | effect << 12;
                s[i * 2] = uint8_t(bits); s[i * 2 + 1] = uint8_t(bits >> 8);
                ++i;
            }
        }
        else if (!chosen) { // a beep
            std::memset(s, 0, 68);
            s[0] = 0x2e; s[1] = 0x0a; s[65] = 16;
        }
        if (p < end && *p == ' ') ++p;
        if (sound) sound->sfx(d.ram, n, -1, 0, 0);
    }

    void special()
    {
        uint8_t c = next();
        const bool on = c != '-';
        if (!on) c = next();
        switch (c) {
        case 'w': st.wide = on; break;
        case 't': st.tall = on; break;
        case '=': st.stripe = on; break;
        case 'p': st.wide = st.tall = st.dots = on; break;
        case 'i': st.invert = on; break;
        case 'b': st.pad = on; break;
        case '#': st.solid = on; break;
        case 'u': st.under = on; break;
        case 'c': d.cls(value(next())); d = Draw(d.ram); x = y = homex = homey = 0; break;
        case 'd': next(); break;
        case 'g': x = homex; y = homey; break;
        case 'h': homex = x; homey = y; break;
        case 'j': x = value(next()) * 4; y = value(next()) * 4; break;
        case 'r': wrap = value(next()) * 4; break;
        case 's': tab = value(next()) * 4; break;
        case 'x': cw = value(next()); break;
        case 'y': ch = value(next()); break;
        case 'o': {
            if (!on) { outline = 0; hollow = false; break; }
            const uint8_t k = next();
            hollow = k == '!';
            outline_fg = k == '!' || k == '$' ? fg : paint(value(k));
            outline = hex(2);
            break;
        }
        case '.': case ':': case ',': case ';': {
            uint8_t bits[8];
            const bool text = c == ':' || c == ';';
            for (uint8_t &b : bits) b = text ? uint8_t(hex(2)) : next();
            glyph(bits, 8, 8, 8, 8, (c == ',' || c == ';') && st.pad, 0);
            break;
        }
        case '@': case '!': {
            int at = hex(4), n = c == '@' ? hex(4) : int(end - p);
            while (n-- > 0 && p < end) d.ram[at++ & 0xffff] = *p++;
            d = Draw(d.ram);
            break;
        }
        default: break; // 1 to 9 wait for some frames
        }
    }

    // Runs the next code again and again. A second repeat replaces the first.
    void repeat()
    {
        int n = value(next());
        const uint8_t *from = p;
        if (p < end && *p == 1) return;
        if (!n) { next(); return; }
        while (n--) { p = from; step(); }
    }

    void step()
    {
        const uint8_t c = *p++;
        if (c < 16) cost += 2;
        switch (c) {
        case 0: ending = false; p = end; break;
        case 1: repeat(); break;
        case 2: st.solid = true; bg = paint(value(next())); break;
        case 3: x += value(next()) - 16; break;
        case 4: y += value(next()) - 16; break;
        case 5: x += value(next()) - 16; y += value(next()) - 16; break;
        case 6: special(); break;
        case 7: audio(); break;
        case 8: x -= last; break;
        case 9: {
            const int t = tab ? tab : st.custom && d.ram[0x5606] ? d.ram[0x5606] : 16;
            const int origin = st.custom && d.ram[0x5605] & 2 ? homex : 0;
            x = origin + ((x - origin) / t + 1) * t;
            break;
        }
        case 10: newline(); break;
        case 11: {
            const int v = value(next()), wasx = x, wasy = y, was_last = last;
            x += v % 4 - 2 - last;
            y += v / 4 - 8;
            const uint8_t mark = next();
            if (begun) character(mark); // the first has nothing to decorate
            begun = true;
            x = wasx; y = wasy; last = was_last;
            break;
        }
        case 12: { const int v = value(next()); fg = paint(v); d.ram[0x5f25] = uint8_t(v); break; }
        case 13: x = homex; break;
        case 14: st.custom = true; break;
        case 15: st.custom = false; break;
        default: character(c);
        }
    }

    void run() { while (p < end) { step(); far = std::max(far, x); } }
};
} // namespace

int Draw::print(const char *s, size_t n, bool placed, int32_t px, int32_t py, int &endx, int &endy, Sound *sound)
{
    Printer t{*this, reinterpret_cast<const uint8_t *>(s), reinterpret_cast<const uint8_t *>(s) + n};
    t.placed = placed;
    t.sound = sound;
    t.fg = t.paint(ram[0x5f25]);
    t.bg = t.paint(0);
    t.x = placed ? px : ram[0x5f26];
    t.y = placed ? py : ram[0x5f27];
    t.homex = placed ? px : ram[0x5f24];
    t.homey = t.y;
    const uint8_t *a = ram + 0x5f58;
    if (a[0] & 1) {
        t.st.pad = a[0] & 2;
        t.st.wide = a[0] & 4;
        t.st.tall = a[0] & 8;
        t.st.solid = a[0] & 16;
        t.st.invert = a[0] & 32;
        t.st.dots = a[0] & 64;
        t.st.custom = a[0] & 128;
        t.cw = a[1] & 15;
        t.ch = a[1] >> 4;
        t.cw2 = a[2] & 15;
        t.tab = a[2] >> 4 ? (a[2] >> 4) * 4 : 0;
        t.ox = a[3] & 15;
        t.oy = a[3] >> 4;
    }
    if (ram[0x5f36] & 0x80) t.wrap = 128;
    const int top = t.y;
    t.far = t.x;
    t.run();
    endx = t.far; // the furthest it got
    endy = std::max(top, t.y + (!t.ending ? 0 : t.tallest ? t.tallest : t.height()));
    if (t.ending && !(ram[0x5f36] & 4)) {
        t.newline();
        if (!placed && !(ram[0x5f36] & 0x40) && t.y > 122) t.scroll(6);
        t.x = t.homex;
    }
    ram[0x5f24] = uint8_t(t.homex);
    ram[0x5f26] = uint8_t(t.x);
    ram[0x5f27] = uint8_t(t.y);
    return t.cost;
}

} // namespace yap8c
