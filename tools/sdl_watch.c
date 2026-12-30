/* yap8c - Copyright (C) 2026 yap8c contributors. GPL-3.0-or-later.
** Stands in for a few SDL calls (LD_PRELOAD) to record what the user's own PICO-8 shows,
** without a screen or sound, and without waiting: SDL's clock is replaced by a counted one.
** It changes nothing in the program itself. Same output as watch.cpp.
** WATCH_OUT: file. WATCH_SOUND: file. WATCH_SECONDS: how long to play (20).
** WATCH_KEYS: keys to press, as START-END:KEY in seconds, such as "3-3.5:p,5-5.1:x". */
#define _GNU_SOURCE
#include <dlfcn.h>
#include <stdarg.h>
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
static Spec spec; static int paused = 1; static double due; static long played; /* samples written to WATCH_SOUND */
int SDL_OpenAudio(Spec *want, Spec *have) { spec = *want; spec.size = spec.samples * spec.channels * 2; spec.silence = 0; if (have) *have = spec; return 0; }
void SDL_PauseAudio(int on) { paused = on; }
void SDL_LockAudio(void) {}
void SDL_UnlockAudio(void) {}
void SDL_CloseAudio(void) { paused = 1; }
static void pass(double ms)
{
    static uint8_t buf[1 << 16];
    static double heard;
    int n;
    now_ms += ms;
    if (now_ms >= 1100 + 1000 * (getenv("WATCH_SECONDS") ? atof(getenv("WATCH_SECONDS")) : 20)) { /* no picture came to stop at */
        if (out) fclose(out);
        fprintf(stderr, "watch: done, %d updates\n", shown); fflush(NULL); _exit(0);
    }
    if (paused || !spec.callback) { heard = now_ms; return; }
    /* Also for the time that reading the clock took. A picture takes 16.79 ms on this clock and should get 1/60 s of sound. */
    due += spec.freq * (now_ms - heard) / 1000 * (1000 / 60. / 16.79);
    heard = now_ms;
    n = (int)due; if (getenv("WATCH_BLOCKS")) n -= n % spec.samples; /* in blocks, as a real sound card asks for it */
    due -= n; n *= spec.channels * 2;
    if (n > 0 && n <= (int)sizeof buf) {
        /* WATCH_SOUND: a file for all sound, from 1 s on this clock */
        static FILE *sound; static int asked;
        spec.callback(spec.userdata, buf, n);
        if (!asked++ && getenv("WATCH_SOUND")) {
            sound = fopen(getenv("WATCH_SOUND"), "wb");
            fprintf(stderr, "sound %d Hz, format %x, %d channels, blocks of %d, from %d\n", spec.freq, spec.format, spec.channels, spec.samples, (int)(now_ms - ms));
        }
        if (sound) { fwrite(buf, 1, n, sound); played += n / 2 / spec.channels; }
    }
}
uint32_t SDL_GetTicks(void) { now_ms += 0.0005; return (uint32_t)now_ms; }
uint64_t SDL_GetPerformanceCounter(void) { now_ms += 0.0005; return (uint64_t)(now_ms * 1e6); }
uint64_t SDL_GetPerformanceFrequency(void) { return 1000000000u; }
void SDL_Delay(uint32_t ms) { pass(ms ? ms : 0.1); }
static int playing, fresh, pressed; static unsigned up; static double up_since; /* new pictures, the one that is up, and since when */
static void *small; /* where the window is not much larger, the picture comes as it is */
void *SDL_CreateTexture(void *r, uint32_t format, int access, int w, int h)
{
    void *t = ((void *(*)(void *, uint32_t, int, int, int))dlsym(RTLD_NEXT, "SDL_CreateTexture"))(r, format, access, w, h);
    if (w == 128 && h == 128) small = t;
    return t;
}
int SDL_UpdateTexture(void *t, const void *q, const void *px, int pitch)
{
    static uint8_t last[128 * 128]; static int any;
    uint8_t pic[128 * 128];
    int x, y;
    const int by = pitch == 1536 ? 3 : 1;
    (void)q;
    if (by == 1 && (pitch != 512 || t != small)) return 0; /* not the picture */
    if (!out) out = fopen(getenv("WATCH_OUT") ? getenv("WATCH_OUT") : "watch.raw", "wb");
    for (y = 0; y < 128; ++y)
        for (x = 0; x < 128; ++x) {
            uint32_t v = *(const uint32_t *)((const uint8_t *)px + (y * by + by / 2) * pitch + (x * by + by / 2) * 4);
            pic[y * 128 + x] = nearest(v >> 16 & 255, v >> 8 & 255, v & 255);
        }
    if (getenv("WATCH_MASK")) for (x = 0; x < 256; ++x) pic[x / 16 * 128 + x % 16] = 0; /* the disc that turns while carts change */
    if (!any || memcmp(pic, last, sizeof pic)) { /* WATCH_HASH=1: a line "hash milliseconds" for each, and whole pictures only from WATCH_FROM for WATCH_COUNT */
        static int from = -1, count, hash; const int n = any++;
        memcpy(last, pic, sizeof pic);
        up = 2166136261u; for (x = 0; x < 16384; ++x) up = (up ^ pic[x]) * 16777619u;
        up_since = now_ms; if (playing) ++fresh;
        if (from < 0) { hash = getenv("WATCH_HASH") != 0; from = getenv("WATCH_FROM") ? atoi(getenv("WATCH_FROM")) : 0; count = getenv("WATCH_COUNT") ? atoi(getenv("WATCH_COUNT")) : hash ? 0 : 1 << 30; }
        if (hash) { uint32_t h = 2166136261u, d = h; for (x = 0; x < 16384; ++x) { h = (h ^ pic[x]) * 16777619u; if (x & 6 || x >> 7 & 3) d = (d ^ pic[x]) * 16777619u; } fprintf(stderr, "pic %08x %d %08x %ld\n", h, (int)now_ms, d, played); /* d is without the dots: see replay.py */ }
        if (n >= from && n - from < count) fwrite(pic, 1, sizeof pic, out);
    }
    ++shown;
    if (now_ms >= 1000 + 1000 * (getenv("WATCH_SECONDS") ? atof(getenv("WATCH_SECONDS")) : 20)) { fclose(out); fprintf(stderr, "watch: done, %d updates\n", shown); fflush(NULL); _exit(0); }
    return 0;
}
/* a cart that has nothing more to say can end the recording: extcmd("set_title","stop watching") */
/* once the cart printed "start playing", which costs it only two tokens */
static int updates; /* lines "u ...", which a cart prints at every update for WATCH_STEPS */
static void hear(const char *s) { if (s && strstr(s, "start playing")) playing = 1; if (s && s[0] == 'u' && s[1] == ' ') ++updates; }
int puts(const char *s) { hear(s); return fputs(s, stdout) < 0 || putchar('\n') < 0 ? -1 : 1; }
int printf(const char *f, ...) { va_list a; char b[4096]; va_start(a, f); vsnprintf(b, sizeof b, f, a); va_end(a); hear(b); return fputs(b, stdout) < 0 ? -1 : (int)strlen(b); }
void SDL_SetWindowTitle(void *w, const char *title) { (void)w; if (title && !strcmp(title, "stop watching")) { if (out) fclose(out); fprintf(stderr, "watch: stopped by the cart\n"); fflush(NULL); _exit(0); } }
void SDL_RenderPresent(void *r) { (void)r; }
void SDL_GL_SwapWindow(void *w) { (void)w; }

/* ---- pressed keys ---- */
typedef struct { uint32_t type, timestamp, window; uint8_t state, repeat, pad[2]; int32_t scancode, sym; uint16_t mod; uint32_t unused; } Key;
static uint8_t keys[512];
static struct { double from, to; int code, sym, down; } plan[64];
static int plans = -1;
static void read_plan(void)
{
    const char *s = getenv("WATCH_KEYS");
    plans = 0;
    while (s && *s && plans < 64) {
        double a, b; char k; int n = 0;
        if (sscanf(s, "%lf-%lf:%c%n", &a, &b, &k, &n) != 3) break;
        plan[plans].from = a; plan[plans].to = b;
        /* < > ^ V are the arrow keys, R return, B backspace, T tab, S shift, E escape, D delete; the rest type themselves */
        plan[plans].code = k == '>' ? 79 : k == '<' ? 80 : k == 'V' ? 81 : k == '^' ? 82 : k == 'R' ? 40 : k == 'E' ? 41 : k == 'B' ? 42 : k == 'T' ? 43 : k == ' ' ? 44 : k == 'D' ? 76 : k == 'S' ? 225 : k == '0' ? 39 : k >= '1' && k <= '9' ? k - '1' + 30 : k - 'a' + 4;
        plan[plans].sym = k == '>' || k == '<' || k == 'V' || k == '^' ? plan[plans].code | 1 << 30 : k == 'R' ? 13 : k == 'E' ? 27 : k == 'B' ? 8 : k == 'T' ? 9 : k == 'D' ? 127 : k == 'S' ? 225 | 1 << 30 : k;
        ++plans; s += n; if (*s == ',') ++s;
    }
}
/* WATCH_PLAY: a file of lines "NEW HASH SINCE BUTTONS" from yap8c_replay: that many new pictures after the line before,
** with that one up for so many milliseconds, those buttons are down, in PICO-8's order. NEW is about right, or with a
** minus exactly right. */
static int play_key(void *e)
{
    static const int code[6] = {80, 79, 82, 81, 29, 27}, sym[6] = {80 | 1 << 30, 79 | 1 << 30, 82 | 1 << 30, 81 | 1 << 30, 'z', 'x'};
    static struct { int fresh; unsigned hash; int since, down; } *step; static int steps = -1, next, want, have;
    static double late; /* WATCH_LATE: milliseconds to add */
    int b;
    if (steps < 0) {
        late = getenv("WATCH_LATE") ? atof(getenv("WATCH_LATE")) : 0;
        FILE *f = getenv("WATCH_PLAY") ? fopen(getenv("WATCH_PLAY"), "r") : 0;
        steps = 0;
        if (f) { step = malloc(sizeof *step * 200000); while (steps < 200000 && fscanf(f, "%d %x %d %d", &step[steps].fresh, &step[steps].hash, &step[steps].since, &step[steps].down) == 4) ++steps; fclose(f); }
    }
    if (!playing) return 0;
    if (getenv("WATCH_STEPS")) { /* a file with the buttons for each update, for carts that print a line at every one */
        static int *all, count = -1;
        if (count < 0) {
            FILE *f = fopen(getenv("WATCH_STEPS"), "r"); count = 0;
            if (f) { all = malloc(sizeof *all * 200000); while (count < 200000 && fscanf(f, "%d", &all[count]) == 1) ++count; fclose(f); }
        }
        if (updates < count) want = all[updates];
    } else
    /* a picture that never comes must not stop it all */
    if (next < steps && fresh + 2 * (step[next].fresh > 0) >= abs(step[next].fresh) && (up == step[next].hash || fresh > abs(step[next].fresh) + 20) && now_ms - up_since > step[next].since + late) {
        want = step[next++].down; fresh = 0; ++pressed;
        if (getenv("WATCH_PRESSES")) fprintf(stderr, "press %d at %d: %d\n", pressed, (int)now_ms, want);
    }
    for (b = 0; b < 6; ++b)
        if ((want ^ have) >> b & 1) {
            const int down = want >> b & 1;
            Key k; memset(&k, 0, sizeof k);
            have ^= 1 << b; keys[code[b]] = (uint8_t)down;
            k.type = down ? 0x300 : 0x301; k.timestamp = (uint32_t)now_ms; k.window = 1; k.state = (uint8_t)down; k.scancode = code[b]; k.sym = sym[b];
            memset(e, 0, 56); memcpy(e, &k, sizeof k);
            return 1;
        }
    return 0;
}
int SDL_PollEvent(void *e)
{
    static int (*real)(void *);
    int i;
    const double at = (now_ms - 1000) / 1000;
    static char typed;
    if (plans < 0) read_plan();
    if (e && typed) { /* text comes after the key, as from SDL */
        const uint32_t text[3] = {0x303, (uint32_t)now_ms, 1};
        memset(e, 0, 56); memcpy(e, text, sizeof text); ((char *)e)[12] = typed; typed = 0;
        return 1;
    }
    if (e && play_key(e)) return 1;
    for (i = 0; e && i < plans; ++i) {
        const int want = at >= plan[i].from && at < plan[i].to;
        if (want != plan[i].down) {
            Key k; memset(&k, 0, sizeof k);
            plan[i].down = want; keys[plan[i].code] = (uint8_t)want;
            k.type = want ? 0x300 : 0x301; k.timestamp = (uint32_t)now_ms; k.window = 1; k.state = (uint8_t)want; k.scancode = plan[i].code; k.sym = plan[i].sym;
            fprintf(stderr, "watch: %.3f key %d %s\n", at, k.scancode, want ? "down" : "up");
            memset(e, 0, 56); memcpy(e, &k, sizeof k);
            if (want && plan[i].sym >= 32 && plan[i].sym < 127) typed = (char)(keys[225] && plan[i].sym >= 'a' ? plan[i].sym - 32 : plan[i].sym);
            return 1;
        }
    }
    if (getenv("WATCH_REPEAT")) for (i = 0; e && i < plans; ++i) { /* as a held key does: after half a second, 30 times a second */
        static double last[64];
        if (plan[i].down && at - plan[i].from > 0.5 && at - last[i] > 0.033) {
            Key k; memset(&k, 0, sizeof k); last[i] = at;
            k.type = 0x300; k.timestamp = (uint32_t)now_ms; k.window = 1; k.state = 1; k.repeat = 1; k.scancode = plan[i].code; k.sym = plan[i].sym;
            memset(e, 0, 56); memcpy(e, &k, sizeof k);
            return 1;
        }
    }
    if (!real) real = (int (*)(void *))dlsym(RTLD_NEXT, "SDL_PollEvent");
    return real ? real(e) : 0;
}
const uint8_t *SDL_GetKeyboardState(int *n) { if (n) *n = 512; return keys; }
