// yap8c - Copyright (C) 2026 yap8c contributors. GPL-3.0-or-later.
// print() and its control codes, as the PICO-8 manual describes them.
#include "draw.h"
#include "yap8c_memory.h"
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
struct Printer : TextState {
    Draw &d;
    const uint8_t *p, *end;
    Sound *sound;
    // print() can't be interrupted, and codes that repeat others can keep it busy for hours. After far more than a frame's
    // worth, the rest is left out. Counted in letters, about.
    static constexpr int ENOUGH = 4 << 20;
    int work = 0;

    Printer(const TextState &t, Draw &draw, const char *s, size_t n, Sound *out)
        : TextState(t), d(draw), p(reinterpret_cast<const uint8_t *>(s) + t.at), end(reinterpret_cast<const uint8_t *>(s) + n), sound(out) {}

    // Text ends with a zero, as in C. A code that takes that for its number goes past the end, and no new line follows.
    uint8_t next() { if (p < end) return *p++; ending = false; return 0; }
    int left() const { return int(end - p); }
    int hex(int n) { int v = 0; while (n--) v = v * 16 + value(next()); return v; }
    int paint(int c) const { return d.ram[0x5f00 + (c & 15)] & 15; }
    bool shown(int px, int py) const { return px >= d.x0 && px < d.x1 && py >= d.y0 && py < d.y1; }
    // Letters and their outlines take no notice of bitplanes. The background and the underline do.
    void plot(int px, int py, int c)
    {
        if (!shown(px, py)) return;
        uint8_t &b = d.screen[py * 64 + (px >> 1)];
        b = px & 1 ? uint8_t((b & 0x0f) | paint(c) << 4) : uint8_t((b & 0xf0) | paint(c));
    }

    int width(uint8_t c) const
    {
        const uint8_t *f = d.ram + 0x5600;
        int w = c < 128 ? cw ? cw & 255 : st.custom ? f[0] : 4 : cw2 ? cw2 : cw ? (cw & 255) + 4 : st.custom ? f[1] : 8;
        if (st.custom && f[5] & 1 && c >= 16) w += ((f[c / 2] >> (c & 1) * 4 & 7) ^ 4) - 4;
        return w;
    }
    // "\^p" is wide, tall and dotted, whatever "\^w" and "\^t" say.
    bool wide() const { return st.wide || st.dots; }
    bool tall() const { return st.tall || st.dots; }
    int height() const { return ch ? ch & 255 : st.custom ? d.ram[0x5602] : 6; }

    void scroll(int by)
    {
        if (by <= 0) return;
        y -= by;
        // Only the clip area scrolls. What comes in from below may be from outside it.
        for (int j = d.y0; j < d.y1; ++j) {
            uint8_t *to = d.screen + j * 64;
            const uint8_t *from = to + by * 64;
            const bool black = by > 127 - j;
            if (d.x0 == 0 && d.x1 == 128) { if (black) std::memset(to, 0, 64); else std::memcpy(to, from, 64); continue; }
            for (int i = d.x0; i < d.x1; ++i) {
                const uint8_t half = i & 1 ? 0xf0 : 0x0f;
                to[i >> 1] = uint8_t((to[i >> 1] & ~half) | (black ? 0 : from[i >> 1] & half));
            }
        }
        cost += 0x20000; // however far
        work += 0x20000 >> 8; // so that the cost stays below 1 << 31
    }

    void glyph(const uint8_t *bits, int w, int h, int gw, int gh, bool pad, int dy)
    {
        const int sx = wide() ? 2 : 1, sy = tall() ? 2 : 1;
        if (!placed && !(d.ram[0x5f36] & 0x40)) scroll(y - d.camy + oy + h * sy - 128);
        // Unlike shapes, text whose position has wrapped round is not brought back by the camera.
        const int bx = x + int16_t(-d.camx) + ox, by = y + int16_t(-d.camy) + oy + dy;
        auto on = [&](int i, int j) { return i >= 0 && j >= 0 && i < gw && j < gh && bits[j] >> i & 1; };
        // Dots and stripes thin out the letter first. Outlines and inverting then go by what is left.
        auto gap = [&](int u, int v) { return st.dots ? u + 1 < sx || v : st.stripe && (st.tall ? v : u + 1 < sx); };
        // fillp() shows in the background and the underline. Its gaps are colour 0, or clear.
        auto patterned = [&](int px, int py, int c) {
            const int bit = 15 - (px & 3) - 4 * (py & 3);
            const bool gap = (d.ram[0x5f31] | d.ram[0x5f32] << 8) >> bit & 1;
            if (shown(px, py) && !(gap && d.ram[0x5f33] & 1)) d.raw(px, py, paint(gap ? 0 : c));
        };
        // The background goes first, then the outline, then the letter, or all around it when inverted.
        const bool box = st.solid || st.invert;
        const int from = box && pad ? -1 : 0, high = st.invert ? std::min(h, 8) : h;
        auto ink = [&](int px, int py) {
            if (px < from * sx || py < from * sy || px >= w * sx || py >= high * sy) return false;
            const int i = (px + sx) / sx - 1, j = (py + sy) / sy - 1;
            if (st.invert && i >= 8) return false;
            return (on(i, j) && !gap(px - i * sx, py - j * sy)) != st.invert;
        };
        auto each = [&](auto &&f) {
            work += w * sx * high * sy / 64;
            for (int py = from * sy; py < high * sy; ++py) for (int px = from * sx; px < w * sx; ++px) f(px, py, ink(px, py));
        };
        if (st.solid) each([&](int px, int py, bool letter) { if (!letter || hollow) patterned(bx + px, by + py, bg); });
        if (outline) each([&](int px, int py, bool letter) {
            static const int8_t at[8][2] = {{-1, -1}, {0, -1}, {1, -1}, {-1, 0}, {1, 0}, {-1, 1}, {0, 1}, {1, 1}};
            if (letter) for (int b = 0; b < 8; ++b)
                if (outline >> b & 1 && !(hollow && ink(px + at[b][0], py + at[b][1])))
                    plot(bx + px + at[b][0], by + py + at[b][1], outline_fg);
        });
        if (!hollow) each([&](int px, int py, bool letter) { if (letter) plot(bx + px, by + py, fg); });
        // One pixel thick at any size, so there are gaps under wide text, as in PICO-8.
        if (st.under) for (int i = 0; i <= w; ++i) patterned(bx - (pad ? sx : 0) + i, by + std::min(h, 8) * sy, fg);
        // PICO-8 charges for the area that it might draw, also if that only touches the clip area from outside.
        auto area = [&](int more) {
            const int l = bx - pad * sx - more, t = by - pad * sy - more, r = bx + w * sx + more, b = by + h * sy + more;
            if (l >= d.x1 || r < d.x0 || t >= d.y1 || b < d.y0) return 0;
            return ((std::min(w, 8) + pad) * sx + 2 * more) * ((std::min(h, 8) + pad) * sy + 2 * more);
        };
        cost += std::max(((hollow ? 0 : area(0)) + (outline ? area(1) : 0)) & ~1, 2);
        last = w * sx;
        x += last;
        tallest = std::max(tallest, h * sy);
        if (accent) { accent = false; x = letter_x = back_x; y = letter_y = back_y; last = back_last; }
    }

    void wrapped(int w) // before each letter. An accent goes by where the letter would have been without a new line or scrolling
    {
        letter_x = x; letter_y = y;
        if (wrap >= 0 && !accent && x + w * (wide() ? 2 : 1) > wrap) newline();
    }

    void character(uint8_t c)
    {
        const uint8_t *f = d.ram + 0x5600;
        const int w = width(c), h = height();
        wrapped(w);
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
        y += tallest ? tallest : height(); // an empty line isn't tall
        tallest = 0;
        if (!placed && !(d.ram[0x5f36] & 0x40) && y - d.camy > 122) scroll(6);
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
        case 0: ending = false; p = end; break;
        case 'w': st.wide = on; break;
        case 't': st.tall = on; break;
        case '=': st.stripe = on; break;
        case 'p': st.dots = on; break;
        case 'i': st.invert = on; break;
        case 'b': st.pad = on; break;
        case '#': st.solid = on; break;
        case 'u': st.under = on; break;
        case 'c': { // clears what clip() allows, and leaves that alone
            const int v = value(next());
            for (int j = d.y0; j < d.y1; ++j) for (int i = d.x0; i < d.x1; ++i) d.raw(i, j, v & 15);
            cost += 2048; // as cls()
            work += 256;
            x = y = 0;
            break;
        }
        case 'd': slow = value(next()); break;
        case '1': case '2': case '3': case '4': case '5': case '6': case '7': case '8': case '9': wait += 1 << (c - '1'); break;
        case 'g': x = homex; y = homey; break;
        case 'h': homex = x; homey = y; break;
        case 'j': x = value(next()) * 4; y = value(next()) * 4; break;
        case 'r': wrap = value(next()) * 4; break; // 0 starts a line for every letter
        case 's': tab = value(next()) * 4; break;
        case 'x': cw = value(next()) | 256; break; // so that 0 is a width too
        case 'y': ch = value(next()) | 256; break;
        case 'o': {
            if (!on) { outline = 0; hollow = false; break; }
            if (left() < 2) break;
            const uint8_t k = next();
            hollow = k == '!';
            outline_fg = k == '!' || k == '$' ? fg : value(k);
            outline = hex(2);
            break;
        }
        case '.': case ':': case ',': case ';': {
            uint8_t bits[8];
            const bool text = c == ':' || c == ';';
            if (left() < (text ? 16 : 8)) break; // too short: what is there is printed
            for (uint8_t &b : bits) b = text ? uint8_t(hex(2)) : next();
            wrapped(8);
            glyph(bits, 8, 8, 8, 8, (c == ',' || c == ';') && st.pad, 0);
            break;
        }
        case '@': case '!': {
            const bool was = ending;
            int to = hex(4), n = c == '@' ? hex(4) : left();
            const int start = to;
            cost += 2 * std::clamp(n, 0, left()) - (c == '!' ? 4 : 0);
            auto wrote_to = [&](int a) { return a >= start && a < to; };
            for (; n > 0 && p < end; --n, ++to) { d.ram[yap8c_where(d.ram, unsigned(to))] = *p++; wrote(d.ram, to & 0xffff, 1); }
            ending = was && c == '@';
            if (wrote_to(0x5f24)) home = get_cursor(d.ram, 0x5f24);
            if (wrote_to(0x5f26)) x = get_cursor(d.ram, 0x5f26);
            if (wrote_to(0x5f27)) y = get_cursor(d.ram, 0x5f27);
            d = Draw(d.ram);
            break;
        }
        default: break;
        }
    }

    // Runs the next code again and again. A second repeat replaces the first.
    void repeat()
    {
        int n = value(next());
        cost += 4;
        const uint8_t *from = p;
        if (p < end && *p == 1) return;
        if (!n) { next(); cost += 2; return; }
        if (p == end) { while (--n && ending) newline(); return; }
        if (*from < 16) cost -= 2 * (n - 1); // a repeated code is read once
        while (n-- && work < ENOUGH) { p = from; step(); }
    }

    void step()
    {
        const uint8_t *const start = p;
        const uint8_t c = *p++;
        ++work;
        switch (c) {
        case 0: ending = false; p = end; cost -= 2; return;
        case 1: repeat(); return; // counts its own bytes
        case 2: st.solid = true; bg = value(next()); break;
        case 3: x += value(next()) - 16; break;
        case 4: y += value(next()) - 16; break;
        case 5: if (p == end) { character(c); break; } x += value(next()) - 16; y += value(next()) - 16; break;
        case 6: special(); break;
        case 7: audio(); break;
        case 8: x -= last; break;
        case 9: {
            const int t = tab ? tab : st.custom && d.ram[0x5606] ? d.ram[0x5606] : 16;
            const int origin = st.custom && d.ram[0x5605] & 2 ? homex : 0;
            x = origin + (x - origin + t) / t * t;
            break;
        }
        case 10: newline(); break;
        case 11: {
            // The next letter goes over the last one, whatever codes come between, and then it's back to here.
            // Right after another accent code, "the last one" and "here" are where that code was and led to.
            const int v = value(next());
            back_x = x; back_y = y; back_last = last;
            x = letter_x + v % 4 - 2;
            y = letter_y + v / 4 - 8;
            letter_x = back_x; letter_y = back_y;
            accent = true;
            break;
        }
        case 12: { const int v = value(next()); fg = v; d.ram[0x5f25] = uint8_t(v); break; }
        case 13: x = homex; break;
        case 14: st.custom = true; cw = ch = ox = oy = 0; break;
        case 15: st.custom = false; cw = ch = 0; break;
        default: character(c); wait += slow;
        }
        cost += 2 * int(p - start);
    }

    void run()
    {
        while (p < end && !wait) {
            step();
            far = std::max(far, x); top = std::max(top, y);
            if (work >= ENOUGH) p = end;
        }
    }
};
} // namespace

void Draw::begin_text(TextState &t, bool placed, int32_t px, int32_t py)
{
    t = TextState();
    t.placed = placed;
    t.fg = ram[0x5f25];
    t.bg = ram[0x5f25] >> 4;
    t.x = placed ? int16_t(px) : get_cursor(ram, 0x5f26);
    t.y = placed ? int16_t(py) : get_cursor(ram, 0x5f27);
    t.homex = placed ? int16_t(px) : get_cursor(ram, 0x5f24);
    t.homey = t.y;
    t.home = t.homex;
    const uint8_t *a = ram + 0x5f58;
    if (a[0] & 1) {
        t.st.pad = a[0] & 2;
        t.st.wide = a[0] & 4;
        t.st.tall = a[0] & 8;
        t.st.solid = a[0] & 16;
        t.st.invert = a[0] & 32;
        t.st.stripe = a[0] & 64;
        t.st.custom = a[0] & 128;
    }
    t.cw = a[1] & 15; // these count whatever the lowest bit above says
    t.ch = a[1] >> 4;
    t.cw2 = a[2] & 15;
    t.tab = a[2] >> 4 ? ((a[2] >> 4) + 1) * 4 : 0;
    t.ox = a[3] & 15;
    t.oy = a[3] >> 4;
    if (ram[0x5f36] & 0x80) t.wrap = 128;
    t.top = t.y;
    t.far = t.x;
}

bool Draw::go_on(TextState &t, const char *s, size_t n, Sound *sound)
{
    Printer q{t, *this, s, n, sound};
    q.run();
    q.at = uint32_t(q.p - reinterpret_cast<const uint8_t *>(s));
    t = q;
    return !t.wait;
}

int Draw::end_text(TextState &t, int &endx, int &endy)
{
    Printer q{t, *this, "", 0, nullptr};
    endx = q.far; // the furthest it got
    if (q.ending && !(ram[0x5f36] & 4)) q.newline();
    endx = std::max(endx, q.x);
    endy = std::max(q.top, q.y);
    set_cursor(ram, 0x5f24, q.home);
    set_cursor(ram, 0x5f26, q.x);
    set_cursor(ram, 0x5f27, q.y);
    return q.cost;
}

int Draw::print(const char *s, size_t n, bool placed, int32_t px, int32_t py, int &endx, int &endy, Sound *sound)
{
    TextState t;
    begin_text(t, placed, px, py);
    while (!go_on(t, s, n, sound)) t.wait = 0;
    return end_text(t, endx, endy);
}

} // namespace yap8c
