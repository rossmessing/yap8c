/* yap8c - Copyright (C) 2026 yap8c contributors. GPL-3.0-or-later.
** Stands in for SDL's sound output and screen updates, to hear what a program would
** play without a sound device, in step with its frames and without drawing anything. Used with LD_PRELOAD to compare yap8c with
** the user's own PICO-8. It changes nothing in the program itself.
** TAP_OUT: file for the raw samples. TAP_RATE: updates per second to assume (60). */
#define _GNU_SOURCE
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef void (*Callback)(void *, uint8_t *, int);
typedef struct { int freq; uint16_t format; uint8_t channels, silence; uint16_t samples, padding; uint32_t size; Callback callback; void *userdata; } Spec;
static Spec spec;
static int paused = 1, opened;
static FILE *out;
static double due;
static pthread_mutex_t lock;
static void init(void)
{
    pthread_mutexattr_t a;
    if (opened) return;
    pthread_mutexattr_init(&a);
    pthread_mutexattr_settype(&a, PTHREAD_MUTEX_RECURSIVE);
    pthread_mutex_init(&lock, &a);
    opened = 1;
}
int SDL_OpenAudio(Spec *want, Spec *have)
{
    init();
    spec = *want;
    spec.size = spec.samples * spec.channels * 2;
    spec.silence = 0;
    if (have) *have = spec;
    out = fopen(getenv("TAP_OUT") ? getenv("TAP_OUT") : "tap.raw", "wb");
    fprintf(stderr, "tap: %d Hz, %d channels, %d samples, format %x\n", spec.freq, spec.channels, spec.samples, spec.format);
    return 0;
}
void SDL_PauseAudio(int on) { paused = on; }
void SDL_LockAudio(void) { init(); pthread_mutex_lock(&lock); }
void SDL_UnlockAudio(void) { pthread_mutex_unlock(&lock); }
void SDL_CloseAudio(void) { if (out) fclose(out); out = 0; }
static void step(void)
{
    static uint8_t buf[1 << 16];
    int n;
    if (!out || paused) return;
    due += (double)spec.freq / (getenv("TAP_RATE") ? atof(getenv("TAP_RATE")) : 60);
    n = (int)due;
    due -= n;
    n *= spec.channels * 2;
    memset(buf, 0, n);
    pthread_mutex_lock(&lock);
    spec.callback(spec.userdata, buf, n);
    pthread_mutex_unlock(&lock);
    fwrite(buf, 1, n, out);
    fflush(out);
}
/* Nothing reaches the screen, which belongs to whatever the handheld is showing. */
void SDL_RenderPresent(void *r) { (void)r; step(); }
void SDL_GL_SwapWindow(void *w) { (void)w; step(); }
