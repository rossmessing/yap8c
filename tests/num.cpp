// yap8c - Copyright (C) 2026 yap8c contributors. GPL-3.0-or-later.
#include "yap8c_num.h"
#include <cstdio>
#include <cstring>
#include <initializer_list>
int main()
{
    int bad = 0;
    for (int whole : {0, 1, 9, 10, 123, 9999, 32767, -1, -2, -10, -1000, -32768})
        for (int f = 0; f < 65536; ++f) {
            const int32_t bits = int32_t(uint32_t(whole) << 16 | uint32_t(f));
            char a[32], b[32];
            // PICO-8 leaves out a fraction below 0.0001.
            const int64_t size = bits < 0 ? -int64_t(bits) : bits;
            const double shown = (size & 0xffff) < 7 ? double(size >> 16) : (size & 0xffff) >= 65530 ? double((size >> 16) + 1) : size / 65536.0;
            int i = std::snprintf(a, sizeof(a), "%s%1.4f", bits < 0 ? "-" : "", shown);
            while (i > 0 && a[i - 1] == '0') a[--i] = 0;
            if (i > 0 && a[i - 1] == '.') a[--i] = 0;
            if (yap8c_num2str(b, bits) != i || std::strcmp(a, b)) { if (++bad < 5) std::printf("%08x %s %s\n", unsigned(bits), a, b); }
        }
    std::printf("%d differ\n", bad);
    return bad != 0;
}
