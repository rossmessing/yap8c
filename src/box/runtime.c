// yap8c - Copyright (C) 2026 yap8c contributors. GPL-3.0-or-later.
// What code from wasm2c needs around it, cut down to the one thing we have: a box of a fixed size in a fixed place.
#include "runtime.h"
#include "box_core.h"
#include <stdlib.h>
#include <string.h>

__attribute__((aligned(4096))) uint8_t box_memory[BOX_SIZE + BOX_STRIP]; // systems only give memory to the parts that are used
w2c_core box_core;
int32_t box_steps;
uint32_t box_depth;
static bool s_used;
wasm_rt_funcref_t box_table[BOX_TABLE];

void box_empty(void)
{
    static const uint8_t none[4096];
    if (s_used) // looking first, because writing would make the system give memory to all of it
        for (uint32_t i = 0; i < BOX_SIZE + BOX_STRIP; i += sizeof none)
            if (memcmp(box_memory + i, none, sizeof none)) memset(box_memory + i, 0, sizeof none);
    s_used = true;
    memset(box_table, 0, sizeof box_table);
}

bool wasm_rt_is_initialized(void) { return true; }

void wasm_rt_allocate_memory(wasm_rt_memory_t *m, uint64_t pages, uint64_t most, bool is64, uint32_t page_size)
{
    if (pages * page_size > BOX_SIZE || most * page_size != BOX_SIZE) abort();
    memset(m, 0, sizeof *m);
    m->data = box_memory;
    m->page_size = page_size;
    m->pages = pages;
    m->max_pages = most;
    m->size = pages * page_size;
    m->is64 = is64;
}
// Only counts: the memory was there all the time, which is why checks don't need to know how much is in use.
uint64_t wasm_rt_grow_memory(wasm_rt_memory_t *m, uint64_t more)
{
    const uint64_t was = m->pages;
    if (more > m->max_pages - was) return ~(uint64_t)0;
    m->pages += more;
    m->size = m->pages * m->page_size;
    return was;
}
void wasm_rt_free_memory(wasm_rt_memory_t *m) { (void)m; }

void wasm_rt_allocate_funcref_table(wasm_rt_funcref_table_t *t, uint32_t count, uint32_t most)
{
    if (count > BOX_TABLE) abort();
    t->data = box_table;
    t->size = count;
    t->max_size = most;
}
void wasm_rt_free_funcref_table(wasm_rt_funcref_table_t *t) { (void)t; }
