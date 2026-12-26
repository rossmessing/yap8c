// yap8c - Copyright (C) 2026 yap8c contributors. GPL-3.0-or-later.
#include "arena.h"
#include "luaconf.h"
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
    runs = 0;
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
    if (rounded <= limit - high) {
        char *p = base() + high;
        high += uint32_t(rounded);
        return p;
    }
    if (void *p = reuse(c, rounded)) return p;
    tidy();
    if (rounded <= limit - high) return alloc(n);
    return reuse(c, rounded); // when this fails too, Lua collects and tries again
}

struct Run { uint32_t next, size; };

// Cuts a piece from something larger.
void *Arena::reuse(int c, size_t size)
{
    auto keep = [&](uint32_t at, size_t left) { // 16 to 512 bytes
        std::memcpy(base() + at, &free[left / 16 - 1], sizeof(uint32_t));
        free[left / 16 - 1] = at;
    };
    uint32_t before = 0;
    for (uint32_t at = runs; at;) {
        Run r;
        std::memcpy(&r, base() + at, sizeof(r));
        if (r.size < size) { before = at; at = r.next; continue; }
        const uint32_t left = uint32_t(r.size - size), rest = uint32_t(at + size);
        uint32_t next = r.next;
        if (left > 512) {
            const Run cut = {r.next, left};
            std::memcpy(base() + rest, &cut, sizeof(cut));
            next = rest;
        }
        else if (left) keep(rest, left);
        std::memcpy(before ? base() + before : reinterpret_cast<char *>(&runs), &next, sizeof(next));
        return base() + at;
    }
    for (int k = c + 1; k < 32; ++k) {
        const uint32_t at = free[k];
        if (!at) continue;
        std::memcpy(&free[k], base() + at, sizeof(uint32_t));
        keep(uint32_t(at + size), size_t(k + 1) * 16 - size);
        return base() + at;
    }
    return nullptr;
}

void Arena::tidy()
{
    static thread_local uint8_t is_free[YAP8C_ARENA_SIZE / 16];
    std::memset(is_free, 0, sizeof(is_free));
    uint32_t next;
    for (int c = 0; c < int(CLASSES); ++c) {
        const size_t size = c < 32 ? size_t(c + 1) * 16 : size_t((c - 32) % 4 + 5) << ((c - 32) / 4 + 7);
        for (uint32_t at = free[c]; at; at = next) {
            std::memcpy(&next, base() + at, sizeof(next));
            std::memset(is_free + at / 16, 1, size / 16);
        }
        free[c] = 0;
    }
    for (uint32_t at = runs; at;) {
        Run r;
        std::memcpy(&r, base() + at, sizeof(r));
        std::memset(is_free + at / 16, 1, r.size / 16);
        at = r.next;
    }
    runs = 0;
    while (is_free[high / 16 - 1]) high -= 16; // nothing before the first piece is ever free
    uint32_t last = 0;
    for (uint32_t i = 0, end = high / 16; i < end;) {
        if (!is_free[i]) { ++i; continue; }
        const uint32_t from = i;
        while (i < end && is_free[i]) ++i;
        const uint32_t at = from * 16, size = (i - from) * 16;
        if (size <= 512) {
            std::memcpy(base() + at, &free[size / 16 - 1], sizeof(uint32_t));
            free[size / 16 - 1] = at;
            continue;
        }
        const Run r = {0, size};
        std::memcpy(base() + at, &r, sizeof(r));
        std::memcpy(last ? base() + last : reinterpret_cast<char *>(&runs), &at, sizeof(at));
        last = at;
    }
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
