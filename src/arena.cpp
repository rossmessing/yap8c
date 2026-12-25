// yap8c - Copyright (C) 2026 yap8c contributors. GPL-3.0-or-later.
#include "arena.h"
#include <cstring>

namespace yap8c {

// 16-byte steps up to 512, then four sizes per power of two.
static int size_class(size_t n, size_t &rounded)
{
    if (n <= 512) {
        const int c = n ? int((n + 15) / 16) - 1 : 0;
        rounded = size_t(c + 1) * 16;
        return c;
    }
    int shift = 0;
    size_t v = n - 1;
    while (v >> shift >= 8) ++shift;       // leaves 4..7
    const size_t top = (v >> shift) + 1;   // 5..8
    rounded = top << shift;
    return 32 + (shift - 7) * 4 + int(top) - 5;
}

void Arena::init(size_t header, size_t size)
{
    high = uint32_t((header + 15) & ~size_t(15));
    limit = uint32_t(size);
    std::memset(free, 0, sizeof(free));
}

void *Arena::alloc(size_t n)
{
    size_t rounded;
    if (n > limit) return nullptr;
    const int c = size_class(n, rounded);
    if (free[c]) {
        char *p = base() + free[c];
        std::memcpy(&free[c], p, sizeof(uint32_t));
        return p;
    }
    if (rounded > limit - high) return nullptr; // Lua then collects and retries
    char *p = base() + high;
    high += uint32_t(rounded);
    return p;
}

void Arena::release(void *p, size_t n)
{
    size_t rounded;
    const int c = size_class(n, rounded);
    std::memcpy(p, &free[c], sizeof(uint32_t));
    free[c] = uint32_t(static_cast<char *>(p) - base());
}

void *Arena::lua(void *ud, void *p, size_t osize, size_t nsize)
{
    Arena *a = static_cast<Arena *>(ud);
    if (!nsize) {
        if (p) a->release(p, osize);
        return nullptr;
    }
    if (!p) return a->alloc(nsize);
    size_t from, to;
    if (size_class(osize, from) == size_class(nsize, to)) return p;
    void *q = a->alloc(nsize);
    if (!q) return nsize < osize ? p : nullptr;
    std::memcpy(q, p, osize < nsize ? osize : nsize);
    a->release(p, osize);
    return q;
}

} // namespace yap8c
