// yap8c - Copyright (C) 2026 yap8c contributors. GPL-3.0-or-later.
// One aligned block that holds a whole machine: Lua heap, PICO-8 RAM, counters.
// All bookkeeping lives inside the block, so copying it copies everything.
#pragma once
#include <cstddef>
#include <cstdint>

namespace yap8c {

struct Arena {
    static constexpr size_t MIN = 16, CLASSES = 96;
    uint32_t high;            // bytes in use from the start of the block
    uint32_t limit;           // hard end
    uint32_t runs;            // free pieces of any size over 512, joined by tidy(), as offsets from the block
    uint32_t free[CLASSES];   // free lists, as offsets from the block

    void init(size_t header, size_t size);
    char *base() { return reinterpret_cast<char *>(this); }
    void *alloc(size_t n);
    void release(void *p, size_t n);
    void tidy();              // joins free neighbours
    // lua_Alloc
    static void *lua(void *ud, void *p, size_t osize, size_t nsize);

private:
    void *reuse(int c, size_t size);
};

} // namespace yap8c
