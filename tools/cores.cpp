// yap8c - Copyright (C) 2026 yap8c contributors. GPL-3.0-or-later.
// yap8c_cores CORE CART TICKS [PICTURE.ppm]: runs a cart in any PICO-8 core for RetroArch, for comparing them. Prints what the
// cart and the core print, and "pic HASH TICK HASH" for each new picture, as yap8c_replay does. MASH=1: presses buttons.
// PLAY=file: presses those of a recording (src/play.h), counting ticks.
// SAVES=folder: where the core may write. FRAMES=file: the picture after every tick, a byte for each dot.
#include "../src/libretro/libretro.h"
#include "palette32.h"
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <dlfcn.h>
#include <fstream>
#include <iterator>
#include <string>
#include <utility>
#include <vector>

static retro_pixel_format format = RETRO_PIXEL_FORMAT_0RGB1555;
static uint8_t last[128 * 128], now[128 * 128], rgb[128 * 128][3];
static int tick, shown;
static bool mash;
static std::vector<std::pair<int, int>> presses; // tick, buttons

static void log_line(retro_log_level, const char *f, ...) { va_list a; va_start(a, f); std::vprintf(f, a); va_end(a); }
static bool env(unsigned cmd, void *data)
{
    static const char *saves = std::getenv("SAVES") ? std::getenv("SAVES") : "/dev/null";
    switch (cmd) {
    case RETRO_ENVIRONMENT_SET_PIXEL_FORMAT: format = *static_cast<retro_pixel_format *>(data); return true;
    case RETRO_ENVIRONMENT_GET_LOG_INTERFACE: static_cast<retro_log_callback *>(data)->log = log_line; return true;
    case RETRO_ENVIRONMENT_GET_SAVE_DIRECTORY: case RETRO_ENVIRONMENT_GET_SYSTEM_DIRECTORY: *static_cast<const char **>(data) = saves; return true;
    case RETRO_ENVIRONMENT_SET_VARIABLES: case RETRO_ENVIRONMENT_SET_MESSAGE: return true;
    }
    return false;
}
static void video(const void *p, unsigned w, unsigned h, size_t pitch)
{
    if (!p) return;
    const unsigned by = w / 128 ? w / 128 : 1;
    if (w < 128 || h < 128) { std::printf("size %u %u\n", w, h); return; }
    for (unsigned y = 0; y < 128; ++y) for (unsigned x = 0; x < 128; ++x) {
        const uint8_t *row = static_cast<const uint8_t *>(p) + y * by * pitch;
        uint8_t *c = rgb[y * 128 + x];
        if (format == RETRO_PIXEL_FORMAT_XRGB8888) { uint32_t v; std::memcpy(&v, row + x * by * 4, 4); c[0] = uint8_t(v >> 16); c[1] = uint8_t(v >> 8); c[2] = uint8_t(v); }
        else { uint16_t v; std::memcpy(&v, row + x * by * 2, 2); c[0] = uint8_t(v >> 11 << 3); c[1] = uint8_t((v >> 5 & 63) << 2); c[2] = uint8_t((v & 31) << 3); }
        now[y * 128 + x] = nearest(c[0], c[1], c[2]);
    }
    if (shown && !std::memcmp(now, last, sizeof now)) return;
    std::memcpy(last, now, sizeof now);
    uint32_t a = 2166136261u, b = a;
    for (int i = 0; i < 128 * 128; ++i) { a = (a ^ now[i]) * 16777619u; if (i & 6 || i >> 7 & 3) b = (b ^ now[i]) * 16777619u; }
    std::printf("pic %08x %d %08x\n", a, tick, b);
    ++shown;
}
static void sample(int16_t, int16_t) {}
static size_t samples(const int16_t *, size_t n) { return n; }
static void poll() {}
static int16_t input(unsigned port, unsigned device, unsigned, unsigned id)
{
    if (!port && device == RETRO_DEVICE_JOYPAD && !presses.empty()) {
        static const unsigned order[6] = {RETRO_DEVICE_ID_JOYPAD_LEFT, RETRO_DEVICE_ID_JOYPAD_RIGHT, RETRO_DEVICE_ID_JOYPAD_UP, RETRO_DEVICE_ID_JOYPAD_DOWN, RETRO_DEVICE_ID_JOYPAD_B, RETRO_DEVICE_ID_JOYPAD_A};
        int down = 0;
        for (const auto &p : presses) if (p.first <= tick) down = p.second;
        for (int i = 0; i < 6; ++i) if (id == order[i]) return down >> i & 1;
        return 0;
    }
    if (!mash || port || device != RETRO_DEVICE_JOYPAD) return 0;
    if (id == RETRO_DEVICE_ID_JOYPAD_A || id == RETRO_DEVICE_ID_JOYPAD_B) return tick / 20 % 3 == 1 && (tick / 60 % 2 == 0) == (id == RETRO_DEVICE_ID_JOYPAD_A);
    static const unsigned way[5] = {RETRO_DEVICE_ID_JOYPAD_RIGHT, RETRO_DEVICE_ID_JOYPAD_LEFT, RETRO_DEVICE_ID_JOYPAD_UP, RETRO_DEVICE_ID_JOYPAD_DOWN, 99};
    return way[tick / 45 % 5] == id;
}

int main(int argc, char **argv)
{
    if (argc < 4) return 2;
    mash = std::getenv("MASH");
    std::FILE *frames = std::getenv("FRAMES") ? std::fopen(std::getenv("FRAMES"), "wb") : nullptr;
    if (const char *name = std::getenv("PLAY")) {
        std::ifstream play(name);
        for (std::string line; std::getline(play, line);) { int t, a; if (std::sscanf(line.c_str(), "press %d %d", &t, &a) == 2) presses.push_back({t, a}); }
    }
    void *so = dlopen(argv[1], RTLD_NOW);
    if (!so) { std::printf("%s\n", dlerror()); return 2; }
#define F(name) const auto name = reinterpret_cast<decltype(&::name)>(dlsym(so, #name)); if (!name) { std::puts("no " #name); return 2; }
    F(retro_set_environment) F(retro_set_video_refresh) F(retro_set_audio_sample) F(retro_set_audio_sample_batch) F(retro_set_input_poll)
    F(retro_set_input_state) F(retro_init) F(retro_load_game) F(retro_run) F(retro_get_system_av_info)
    std::ifstream f(argv[2], std::ios::binary);
    const std::string data{std::istreambuf_iterator<char>(f), {}};
    retro_set_environment(env); retro_set_video_refresh(video); retro_set_audio_sample(sample); retro_set_audio_sample_batch(samples);
    retro_set_input_poll(poll); retro_set_input_state(input);
    retro_init();
    const retro_game_info game = {argv[2], data.c_str(), data.size(), ""};
    if (data.empty() || !retro_load_game(&game)) { std::puts("LOADFAIL"); return 1; }
    retro_system_av_info info; retro_get_system_av_info(&info);
    for (const int ticks = std::atoi(argv[3]); tick < ticks; ++tick) { retro_run(); if (frames) std::fwrite(now, 1, sizeof now, frames); }
    if (frames) std::fclose(frames);
    std::printf("done %d pictures\n", shown);
    if (argc > 4) {
        std::ofstream o(argv[4], std::ios::binary);
        o << "P6 128 128 255\n";
        o.write(reinterpret_cast<const char *>(rgb), sizeof rgb);
    }
    std::fflush(stdout); std::_Exit(0); // some cores crash when they are put away
}
