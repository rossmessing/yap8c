// yap8c - Copyright (C) 2026 yap8c contributors. GPL-3.0-or-later.
// Drawing into PICO-8 RAM. Knows nothing about Lua. Each call returns the cycles
// PICO-8 0.2.7 charges for it on top of the function call, as measured.
#pragma once
#include <cstddef>
#include <cstdint>

namespace yap8c {

struct Sound;

// PICO-8 keeps the text cursor as whole numbers. The low bytes show at 0x5f24 (home), 0x5f26 and 0x5f27;
// the high bytes are here, behind the memory a cart can see, until something is written to the low ones.
constexpr size_t RAM_SIZE = 0x10010;
inline uint8_t &cursor_high(uint8_t *ram, int at) { return ram[0x10000 + (at & 3)]; }
inline int get_cursor(uint8_t *ram, int at) { return int16_t(cursor_high(ram, at) << 8 | ram[at]); }
inline void set_cursor(uint8_t *ram, int at, int v) { ram[at] = uint8_t(v); cursor_high(ram, at) = uint8_t(v >> 8); }
// Copies or fills memory that may be redirected; see yap8c_memory.h.
void copy_memory(uint8_t *ram, int to, int from, int n);
void copy_into(uint8_t *ram, int to, const uint8_t *from, int n);
void fill_memory(uint8_t *ram, int to, int v, int n);

inline void wrote(uint8_t *ram, int at, int n) // the cart wrote n bytes at `at`
{
    if (at < 0x5f28 && at + n > 0x5f24) for (int i = 0x5f24; i < 0x5f28; ++i) if (i >= at && i < at + n) cursor_high(ram, i) = 0;
}

struct TextStyle { bool pad = true, wide = false, tall = false, solid = false, invert = false, stripe = false, dots = false, under = false, custom = false; };
// Everything print() knows between two characters, so that it can pause.
struct TextState {
    TextStyle st;
    int cw = 0, ch = 0, cw2 = 0, tab = 0, ox = 0, oy = 0;
    int fg = 0, bg = 0, x = 0, y = 0, far = 0, homex = 0, homey = 0, wrap = -1, tallest = 0, last = 4, cost = 76;
    int letter_x = 0, letter_y = 0, home = 0; // where the last letter went; what to leave at 0x5f24
    int back_x = 0, back_y = 0, back_last = 0; // where to go after an accent
    int outline = 0, outline_fg = 0, top = 0;
    int slow = 0, wait = 0;    // frames after each letter, and frames to wait now
    uint32_t at = 0;           // how far it got
    bool hollow = false, placed = false, ending = true, waited = false, accent = false;
};

struct Ink { uint8_t on, off; uint16_t pattern; bool clear, invert; }; // off: colour of pattern bits that are 1

struct Draw {
    uint8_t *ram, *screen, *sheet;
    int camx, camy, x0, y0, x1, y1;    // clip, x1 and y1 exclusive
    // Where a position lands on the screen. Numbers wrap round at 32768, as in PICO-8.
    int across(int x) const { return int16_t(x - camx); }
    int down(int y) const { return int16_t(y - camy); }
    uint8_t write, read;               // bit plane masks
    bool masked, patterned;            // patterned: the fill pattern applies to sprites

    explicit Draw(uint8_t *ram);
    Ink ink() const;                   // from the current pen
    Ink ink(int32_t colour_bits);      // sets the pen too

    int dot(int x, int y, const Ink &k);
    int line(int ax, int ay, int bx, int by, const Ink &k);
    int rect(int ax, int ay, int bx, int by, const Ink &k);
    int rectfill(int ax, int ay, int bx, int by, const Ink &k);
    int rrect(int x, int y, int w, int h, int r, const Ink &k);
    int rrectfill(int x, int y, int w, int h, int r, const Ink &k);
    // more: 1 for a circle with one more row and column in the middle
    int circ(int x, int y, int r, int more, const Ink &k);
    int circfill(int x, int y, int r, int more, const Ink &k);
    int oval(int ax, int ay, int bx, int by, const Ink &k);
    int ovalfill(int ax, int ay, int bx, int by, const Ink &k);
    int sspr(int sx, int sy, int sw, int sh, int dx, int dy, int dw, int dh, bool fx, bool fy);
    int sspr_cost(int dx, int dy, int dw, int dh) const; // of all of that place on the screen, drawn on or not
    int map(int cx, int cy, int sx, int sy, int cw, int ch, int layers);
    int tline(int ax, int ay, int bx, int by, int32_t mx, int32_t my, int32_t mdx, int32_t mdy, int layers, int bits = 13);
    int cls(int colour);

    int map_width() const { return ram[0x5f57] ? ram[0x5f57] : 256; }
    int map_height() const;
    int map_get(int x, int y) const;
    int map_cell(int x, int y) const;
    int sheet_get(int x, int y) const { return (x | y) & ~127 ? 0 : sheet[y * 64 + x / 2] >> (x & 1) * 4 & 15; }

    // Text. Returns the cost; the cursor position after printing goes to endx, endy.
    int print(const char *s, size_t n, bool placed, int32_t x, int32_t y, int &endx, int &endy, Sound *sound = nullptr);
    // The same in parts: goes on until the end (true), or until t.wait frames should pass (false).
    void begin_text(TextState &t, bool placed, int32_t x, int32_t y);
    bool go_on(TextState &t, const char *s, size_t n, Sound *sound);
    int end_text(TextState &t, int &endx, int &endy); // the cost

    void raw(int x, int y, int c);     // clipped already
    void span(int ax, int bx, int y, const Ink &k);
private:
    void sprite_dot(int x, int y, int texel);
    void arcs(int l, int t, int r, int u, int a, int b, const Ink &k);
    int fill_arcs(int l, int t, int r, int u, int a, int b, const Ink &k);
};

void reset_draw_state(uint8_t *ram);   // 0x5f00..0x5f7f as a cart finds them, random numbers aside

} // namespace yap8c
