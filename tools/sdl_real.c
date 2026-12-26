/* yap8c - Copyright (C) 2026 yap8c contributors. GPL-3.0-or-later.
** LD_PRELOAD: writes down when the user's own PICO-8 hands over each picture, in real time, and presses
** scripted keys. No screen, and the sound is fetched on time but not played. It changes nothing in the program itself.
** REAL_SECONDS: how long after the first picture. Prints: T, time in ms, 1 if the picture
** changed; and A, how late the latest piece of sound was, in ms, against the length of one piece. */
#define _GNU_SOURCE
#include <dlfcn.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
static double t0;
static uint8_t keys[512];
static double now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1e3 + t.tv_nsec / 1e6; }
static struct { double t; int changed; } seen[200000];
static int count;
typedef void (*Callback)(void *, uint8_t *, int);
typedef struct { int freq; uint16_t format; uint8_t channels, silence; uint16_t samples, padding; uint32_t size; Callback callback; void *userdata; } Spec;
static Spec spec; static int paused = 1; static double latest_sound;
static pthread_mutex_t lock;
static void *player(void *u)
{
    static uint8_t buf[1 << 16];
    const double piece = spec.samples * 1e3 / spec.freq;
    double due = now();
    (void)u;
    for (;;) {
        double wait = due - now(), late;
        if (wait > 0) usleep((useconds_t)(wait * 1000));
        pthread_mutex_lock(&lock);
        if (!paused) spec.callback(spec.userdata, buf, (int)spec.size);
        pthread_mutex_unlock(&lock);
        late = now() - due;
        if (t0 && now() - t0 > 4000 && late > latest_sound) latest_sound = late;
        due += piece;
        if (late > 500) due = now();
    }
    return 0;
}
int SDL_OpenAudio(Spec *want, Spec *have)
{
    pthread_t t; pthread_mutexattr_t a;
    pthread_mutexattr_init(&a); pthread_mutexattr_settype(&a, PTHREAD_MUTEX_RECURSIVE); pthread_mutex_init(&lock, &a);
    spec = *want; spec.size = spec.samples * spec.channels * 2; spec.silence = 0; if (have) *have = spec;
    pthread_create(&t, 0, player, 0);
    return 0;
}
void SDL_PauseAudio(int on) { paused = on; }
void SDL_LockAudio(void) { pthread_mutex_lock(&lock); }
void SDL_UnlockAudio(void) { pthread_mutex_unlock(&lock); }
void SDL_CloseAudio(void) { paused = 1; }
int SDL_UpdateTexture(void *t, const void *q, const void *px, int pitch)
{
    static uint64_t last;
    uint64_t h = 1469598103934665603ull;
    int y, x;
    double at = now();
    (void)t; (void)q;
    if (pitch != 1536) return 0;
    if (!t0) t0 = at;
    for (y = 1; y < 384; y += 3) for (x = 1; x < 384; x += 3) h = (h ^ ((const uint32_t *)((const uint8_t *)px + y * pitch))[x]) * 1099511628211ull;
    if (count < 200000) { seen[count].t = at - t0; seen[count++].changed = h != last; }
    last = h;
    if (at - t0 > 1000 * atof(getenv("REAL_SECONDS") ? getenv("REAL_SECONDS") : "20")) {
        for (x = 0; x < count; ++x) printf("T %.2f %d\n", seen[x].t, seen[x].changed);
        printf("A %.2f of %.2f\n", latest_sound, spec.samples * 1e3 / spec.freq);
        fflush(NULL); _exit(0);
    }
    return 0;
}
void SDL_RenderPresent(void *r) { (void)r; }
void SDL_GL_SwapWindow(void *w) { (void)w; }
int SDL_PollEvent(void *e)
{
    /* the buttons of coretime.cpp: right left up down none, and z or x */
    static const int code[6] = {79, 80, 82, 81, 29, 27}, sym[6] = {79 | 1 << 30, 80 | 1 << 30, 82 | 1 << 30, 81 | 1 << 30, 'z', 'x'};
    static int (*real)(void *);
    typedef struct { uint32_t type, timestamp, window; uint8_t state, repeat, pad[2]; int32_t scancode, sym; uint16_t mod; uint32_t unused; } Key;
    const int t = t0 ? (int)((now() - t0 - 4000) * 60 / 1000) : -1; /* starts once the cart runs */
    int i;
    for (i = 0; e && t >= 0 && i < 6; ++i) {
        const int want = i < 4 ? t / 45 % 5 == i : t / 20 % 3 == 1 && t / 60 % 2 == i - 4;
        if (want != keys[code[i]]) {
            Key k; memset(&k, 0, sizeof k); memset(e, 0, 56);
            keys[code[i]] = (uint8_t)want;
            k.type = want ? 0x300 : 0x301; k.window = 1; k.state = (uint8_t)want; k.scancode = code[i]; k.sym = sym[i];
            memcpy(e, &k, sizeof k);
            return 1;
        }
    }
    if (!real) real = (int (*)(void *))dlsym(RTLD_NEXT, "SDL_PollEvent");
    return real ? real(e) : 0;
}
const uint8_t *SDL_GetKeyboardState(int *n) { if (n) *n = 512; return keys; }
