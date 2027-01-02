// yap8c - Copyright (C) 2026 yap8c contributors. GPL-3.0-or-later.
// Settings for the code that wasm2c made, which includes this first. See tools/make_box.py.
#pragma once
#define WASM_RT_USE_MMAP 0
#define WASM_RT_MEMCHECK_BOUNDS_CHECK 1
#define WASM_RT_NONCONFORMING_UNCHECKED_STACK_EXHAUSTION 1 // box_depth does this
#define WASM_RT_ALLOW_SEGUE 0
#include "../../third_party/wabt/wasm-rt.h"

#ifdef __cplusplus
extern "C" {
#endif
// Some handhelds have 100 MB in all and refuse a program that asks for most of that, even if it never uses it.
#define BOX_SIZE 0x2000000u // 32 MB, a power of two for BOX_AT. tools/make_box.py says the same to the linker. Games use up to 12
#define BOX_STRIP 0x1000000u // 16 MB behind it that fixed parts of addresses can reach
#define BOX_STEPS 50000000 // times that loops go around in one call. Games stay under a million, the worst test cart under three
#define BOX_DEPTH 2000      // functions in functions, for those that can go in circles. Games stay under 100. Each takes some of the real stack
#define BOX_TABLE 4096      // functions that can be called by number
#ifdef _WIN32
#define BOX_OURS extern
#else
#define BOX_OURS extern __attribute__((visibility("hidden"))) // so that they are reached without a detour
#endif
BOX_OURS uint8_t box_memory[BOX_SIZE + BOX_STRIP];
typedef char box_size_is_a_power_of_two[BOX_SIZE & (BOX_SIZE - 1) ? -1 : 1];
BOX_OURS wasm_rt_funcref_t box_table[BOX_TABLE];
BOX_OURS int32_t box_steps; // left before a call counts as endless
BOX_OURS uint32_t box_depth;
BOX_OURS const uint32_t box_build; // in box_core.c: tells states of different builds apart
void box_empty(void);
#ifdef __cplusplus
}
#endif

#ifdef BOX_FAST // see "The box" in docs/development.md
#define BOX_CALLS box_fast
// A wrong address isn't noticed here, but it can't leave the box either: it comes out somewhere else inside.
#define BOX_AT(at, more) ((uint64_t)((at) & (BOX_SIZE - 1)) + (more))
#define BOX_DEEPER (void)0
#define BOX_BACK (void)0
#define BOX_COUNT (void)0
#define BOX_LOOP(label) goto label
#define BOX_COUNTED (void)0
#define BOX_MANY(bytes) (void)0
#else
#define BOX_CALLS box_checked
// The limits, which the code checks by itself. tools/make_box.py puts these in.
#define BOX_TRAP(why) wasm_rt_trap(WASM_RT_TRAP_##why)
// The place of an access, from a number that can be anything and a fixed part that is never more than BOX_STRIP
#define BOX_AT(at, more) ((__builtin_expect((at) >= BOX_SIZE, 0) ? BOX_TRAP(OOB) : (void)0), (uint64_t)(at) + (more))
#define BOX_DEEPER if (__builtin_expect(++box_depth > BOX_DEPTH, 0)) BOX_TRAP(EXHAUSTION)
#define BOX_BACK --box_depth
#define BOX_COUNT int32_t box_loops = 0
#define BOX_LOOP(label) do { if (__builtin_expect(++box_loops >= BOX_STEPS, 0)) BOX_TRAP(UNREACHABLE); goto label; } while (0)
#define BOX_COUNTED if (__builtin_expect((box_steps -= box_loops) < 0, 0)) BOX_TRAP(UNREACHABLE)
#define BOX_MANY(bytes) (void)((box_steps -= (int32_t)((bytes) >> 6 & 0xffffff)) < 0 && (BOX_TRAP(UNREACHABLE), 0))
#endif
