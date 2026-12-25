// yap8c - Copyright (C) 2026 yap8c contributors. GPL-3.0-or-later.
// Drawing into PICO-8 RAM. Knows nothing about Lua. Each call returns the cycles
// PICO-8 0.2.7 charges for it on top of the function call, as measured.
#pragma once
#include <cstddef>
#include <cstdint>

namespace yap8c {

struct Sound;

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
    int circ(int x, int y, int r, const Ink &k);
    int circfill(int x, int y, int r, const Ink &k);
    int oval(int ax, int ay, int bx, int by, const Ink &k);
    int ovalfill(int ax, int ay, int bx, int by, const Ink &k);
    int sspr(int sx, int sy, int sw, int sh, int dx, int dy, int dw, int dh, bool fx, bool fy);
    int map(int cx, int cy, int sx, int sy, int cw, int ch, int layers);
    int tline(int ax, int ay, int bx, int by, int32_t mx, int32_t my, int32_t mdx, int32_t mdy, int layers);
    int cls(int colour);

    int map_width() const { return ram[0x5f57] ? ram[0x5f57] : 256; }
    int map_height() const;
    uint8_t &map_cell(int x, int y) const;
    int sheet_get(int x, int y) const { return (x | y) & ~127 ? 0 : sheet[y * 64 + x / 2] >> (x & 1) * 4 & 15; }

    // Text. Returns the cost; the cursor position after printing goes to endx, endy.
    int print(const char *s, size_t n, bool placed, int32_t x, int32_t y, int &endx, int &endy, Sound *sound = nullptr);

    void raw(int x, int y, int c);     // clipped already
    void span(int ax, int bx, int y, const Ink &k);
private:
    void sprite_dot(int x, int y, int texel);
    void arcs(int l, int t, int r, int u, int a, int b, const Ink &k);
    int fill_arcs(int l, int t, int r, int u, int a, int b, const Ink &k);
};

void reset_draw_state(uint8_t *ram);   // 0x5f00..0x5f7f as a cart finds them, random numbers aside

} // namespace yap8c
