// yap8c - Copyright (C) 2026 yap8c contributors. GPL-3.0-or-later.
// Records what any RetroArch core draws: watch CORE CART TICKS OUT
// OUT gets every picture that differs from the one before, as 128x128 colour numbers (0-31).
// No buttons are pressed. Used to compare cores with each other and with PICO-8.
#include "../src/libretro/libretro.h"
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <dlfcn.h>
#include <fstream>
#include <iterator>
#include <string>
#include "palette32.h"
static int s_format = RETRO_PIXEL_FORMAT_0RGB1555;
static FILE *s_out;
static uint8_t s_last[128 * 128];
static bool s_any, s_told;
static void log_line(retro_log_level, const char *f, ...) { va_list a; va_start(a, f); std::vfprintf(stderr, f, a); va_end(a); }
static bool env(unsigned cmd, void *data)
{
    switch (cmd) {
    case RETRO_ENVIRONMENT_SET_PIXEL_FORMAT: s_format = *static_cast<int *>(data); return true;
    case RETRO_ENVIRONMENT_GET_LOG_INTERFACE: static_cast<retro_log_callback *>(data)->log = log_line; return true;
    case RETRO_ENVIRONMENT_GET_SYSTEM_DIRECTORY: case RETRO_ENVIRONMENT_GET_SAVE_DIRECTORY: *static_cast<const char **>(data) = std::getenv("WATCH_DIR") ? std::getenv("WATCH_DIR") : "."; return true;
    case RETRO_ENVIRONMENT_GET_VARIABLE_UPDATE: *static_cast<bool *>(data) = false; return true;
    case RETRO_ENVIRONMENT_SET_GEOMETRY: case RETRO_ENVIRONMENT_SET_SUPPORT_NO_GAME: case RETRO_ENVIRONMENT_SET_VARIABLES: return true;
    }
    return false;
}
static void video(const void *p, unsigned w, unsigned h, size_t pitch)
{
    if (!p) return;
    if (!s_told) { std::fprintf(stderr, "watch: %ux%u format %d\n", w, h, s_format); s_told = true; }
    uint8_t now[128 * 128];
    for (unsigned y = 0; y < 128; ++y)
        for (unsigned x = 0; x < 128; ++x) {
            const uint8_t *row = static_cast<const uint8_t *>(p) + (y * h / 128) * pitch;
            const unsigned at = x * w / 128;
            int r, g, b;
            if (s_format == RETRO_PIXEL_FORMAT_XRGB8888) { uint32_t v; std::memcpy(&v, row + at * 4, 4); r = v >> 16 & 255; g = v >> 8 & 255; b = v & 255; }
            else { uint16_t v; std::memcpy(&v, row + at * 2, 2);
                if (s_format == RETRO_PIXEL_FORMAT_RGB565) { r = v >> 11 << 3; g = (v >> 5 & 63) << 2; b = (v & 31) << 3; }
                else { r = (v >> 10 & 31) << 3; g = (v >> 5 & 31) << 3; b = (v & 31) << 3; } }
            now[y * 128 + x] = nearest(r, g, b);
        }
    if (s_any && !std::memcmp(now, s_last, sizeof now)) return;
    std::memcpy(s_last, now, sizeof now); s_any = true;
    std::fwrite(now, 1, sizeof now, s_out);
}
static void sample(int16_t, int16_t) {}
static size_t audio(const int16_t *, size_t n) { return n; }
static void poll() {}
static int16_t input(unsigned, unsigned, unsigned, unsigned) { return 0; }
int main(int argc, char **argv)
{
    if (argc < 5) return 2;
    void *so = dlopen(argv[1], RTLD_NOW);
    if (!so) { std::fprintf(stderr, "%s\n", dlerror()); return 2; }
#define F(name) const auto name = reinterpret_cast<decltype(&::name)>(dlsym(so, #name));
    F(retro_set_environment) F(retro_set_video_refresh) F(retro_set_audio_sample) F(retro_set_audio_sample_batch) F(retro_set_input_poll) F(retro_set_input_state)
    F(retro_init) F(retro_load_game) F(retro_run)
    s_out = std::fopen(argv[4], "wb");
    retro_set_environment(env); retro_set_video_refresh(video); if (retro_set_audio_sample) retro_set_audio_sample(sample);
    retro_set_audio_sample_batch(audio); retro_set_input_poll(poll); retro_set_input_state(input);
    retro_init();
    std::ifstream f(argv[2], std::ios::binary);
    std::string data((std::istreambuf_iterator<char>(f)), {});
    retro_game_info game = {argv[2], data.data(), data.size(), nullptr};
    if (!retro_load_game(&game)) { std::fprintf(stderr, "watch: load failed\n"); std::fclose(s_out); std::_Exit(1); }
    for (int i = 0, n = std::atoi(argv[3]); i < n; ++i) retro_run();
    std::fclose(s_out);
    std::fprintf(stderr, "watch: done\n");
    std::_Exit(0);
}
