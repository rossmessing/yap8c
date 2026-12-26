/* yap8c - Copyright (C) 2026 yap8c contributors. GPL-3.0-or-later.
** Stands in for a few SDL calls (LD_PRELOAD) to record what the user's own PICO-8 shows,
** without a screen or sound, and without waiting: SDL's clock is replaced by a counted one.
** It changes nothing in the program itself. Same output as watch.cpp.
** WATCH_OUT: file. WATCH_SECONDS: how long to play (20). */
#define _GNU_SOURCE
#include <dlfcn.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "palette32.h"
static double now_ms = 1000;
static FILE *out;
static int shown;
typedef void (*Callback)(void *, uint8_t *, int);
typedef struct { int freq; uint16_t format; uint8_t channels, silence; uint16_t samples, padding; uint32_t size; Callback callback; void *userdata; } Spec;
static Spec spec; static int paused = 1; static double due;
int SDL_OpenAudio(Spec *want, Spec *have) { spec = *want; spec.size = spec.samples * spec.channels * 2; spec.silence = 0; if (have) *have = spec; return 0; }
void SDL_PauseAudio(int on) { paused = on; }
void SDL_LockAudio(void) {}
void SDL_UnlockAudio(void) {}
void SDL_CloseAudio(void) { paused = 1; }
static void pass(double ms)
{
    static uint8_t buf[1 << 16];
    int n;
    now_ms += ms;
    if (paused || !spec.callback) return;
    due += spec.freq * ms / 1000;
    n = (int)due; due -= n; n *= spec.channels * 2;
    if (n > 0 && n <= (int)sizeof buf) spec.callback(spec.userdata, buf, n);
}
uint32_t SDL_GetTicks(void) { now_ms += 0.0005; return (uint32_t)now_ms; }
uint64_t SDL_GetPerformanceCounter(void) { now_ms += 0.0005; return (uint64_t)(now_ms * 1e6); }
uint64_t SDL_GetPerformanceFrequency(void) { return 1000000000u; }
void SDL_Delay(uint32_t ms) { pass(ms ? ms : 0.1); }
int SDL_UpdateTexture(void *t, const void *q, const void *px, int pitch)
{
    static uint8_t last[128 * 128]; static int any;
    uint8_t pic[128 * 128];
    int x, y;
    (void)t; (void)q;
    if (pitch != 1536) return 0; /* not the 384x384 picture */
    if (!out) out = fopen(getenv("WATCH_OUT") ? getenv("WATCH_OUT") : "watch.raw", "wb");
    for (y = 0; y < 128; ++y)
        for (x = 0; x < 128; ++x) {
            uint32_t v = *(const uint32_t *)((const uint8_t *)px + (y * 3 + 1) * pitch + (x * 3 + 1) * 4);
            pic[y * 128 + x] = nearest(v >> 16 & 255, v >> 8 & 255, v & 255);
        }
    if (!any || memcmp(pic, last, sizeof pic)) { memcpy(last, pic, sizeof pic); any = 1; fwrite(pic, 1, sizeof pic, out); }
    ++shown;
    if (now_ms >= 1000 + 1000 * (getenv("WATCH_SECONDS") ? atof(getenv("WATCH_SECONDS")) : 20)) { fclose(out); fprintf(stderr, "watch: done, %d updates\n", shown); _exit(0); }
    return 0;
}
void SDL_RenderPresent(void *r) { (void)r; }
void SDL_GL_SwapWindow(void *w) { (void)w; }
