/* yap8c - Copyright (C) 2026 yap8c contributors. GPL-3.0-or-later.
** The number (0-31) of the PICO-8 colour closest to r, g, b. 16-31 are the extra colours. */
#include <stdint.h>
static uint8_t nearest(int r, int g, int b)
{
    static const uint32_t c[32] = {
        0x000000, 0x1d2b53, 0x7e2553, 0x008751, 0xab5236, 0x5f574f, 0xc2c3c7, 0xfff1e8, 0xff004d, 0xffa300, 0xffec27, 0x00e436, 0x29adff, 0x83769c, 0xff77a8, 0xffccaa,
        0x291814, 0x111d35, 0x422136, 0x125359, 0x742f29, 0x49333b, 0xa28879, 0xf3ef7d, 0xbe1250, 0xff6c24, 0xa8e72e, 0x00b543, 0x065ab5, 0x754665, 0xff6e59, 0xff9d81};
    static int last_key = -1; static uint8_t last;
    int i, best = 1 << 30, key = r << 16 | g << 8 | b;
    if (key == last_key) return last;
    for (i = 0; i < 32; ++i) {
        int x = (int)(c[i] >> 16) - r, y = (int)(c[i] >> 8 & 255) - g, z = (int)(c[i] & 255) - b, d = x * x + y * y + z * z;
        if (d < best) { best = d; last = (uint8_t)i; }
    }
    last_key = key;
    return last;
}
