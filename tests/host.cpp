// yap8c - Copyright (C) 2026 yap8c contributors. GPL-3.0-or-later.
// A tiny RetroArch: yap8c_host core cart [ticks] [picture.ppm]
// Plays the cart with buttons mashed. From time to time it saves, plays on, loads, and
// checks that the second run looks exactly like the first.
#include "../src/libretro/libretro.h"
#include <chrono>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <dlfcn.h>
#include <fstream>
#include <vector>

static uint16_t s_px[128 * 128];
static int s_tick, s_frames;
static size_t s_sound;
static uint32_t s_heard; // sums up the sound of a frame

static void log_line(retro_log_level, const char *f, ...) { va_list a; va_start(a, f); std::vfprintf(stderr, f, a); va_end(a); }
static bool env(unsigned cmd, void *data)
{
    if (cmd == RETRO_ENVIRONMENT_SET_PIXEL_FORMAT) return *static_cast<retro_pixel_format *>(data) == RETRO_PIXEL_FORMAT_RGB565;
    if (cmd == RETRO_ENVIRONMENT_GET_LOG_INTERFACE) { static_cast<retro_log_callback *>(data)->log = log_line; return true; }
    if (cmd == RETRO_ENVIRONMENT_GET_SAVE_DIRECTORY) { *static_cast<const char **>(data) = std::getenv("SAVES") ? std::getenv("SAVES") : "/dev/null"; return true; } // or saves land beside the cart
    if (cmd == RETRO_ENVIRONMENT_GET_VARIABLE && std::getenv("SPREAD")) {
        retro_variable *v = static_cast<retro_variable *>(data);
        if (!std::strcmp(v->key, "yap8c_spread")) { v->value = std::strcmp(std::getenv("SPREAD"), "0") ? "On" : "Off"; return true; }
    }
    return cmd == RETRO_ENVIRONMENT_SET_MESSAGE || cmd == RETRO_ENVIRONMENT_SET_VARIABLES;
}
static void video(const void *p, unsigned w, unsigned h, size_t pitch)
{
    if (w != 128 || h != 128 || pitch != 256) std::abort();
    std::memcpy(s_px, p, sizeof s_px);
    ++s_frames;
}
static int s_loudest;
static size_t audio(const int16_t *p, size_t n)
{
    s_sound += n;
    static std::FILE *to = std::getenv("SOUND") ? std::fopen(std::getenv("SOUND"), "wb") : nullptr; // 16 bits, 44100 Hz, left and right
    if (to) std::fwrite(p, 4, n, to);
    s_heard = 2166136261u;
    for (size_t i = 0; i < n * 2; ++i) { s_heard = (s_heard ^ uint16_t(p[i])) * 16777619u; if (std::abs(int(p[i])) > s_loudest) s_loudest = std::abs(int(p[i])); }
    return n;
}
static void poll() {}
static int16_t input(unsigned port, unsigned device, unsigned, unsigned id)
{
    if (port || device != RETRO_DEVICE_JOYPAD) return 0;
    const int t = s_tick;
    if (id == RETRO_DEVICE_ID_JOYPAD_A || id == RETRO_DEVICE_ID_JOYPAD_B) return t / 20 % 3 == 1 && (t / 60 % 2 == 0) == (id == RETRO_DEVICE_ID_JOYPAD_A);
    static const unsigned way[5] = {RETRO_DEVICE_ID_JOYPAD_RIGHT, RETRO_DEVICE_ID_JOYPAD_LEFT, RETRO_DEVICE_ID_JOYPAD_UP, RETRO_DEVICE_ID_JOYPAD_DOWN, 99};
    return way[t / 45 % 5] == id;
}

int main(int argc, char **argv)
{
    if (argc < 3) return 2;
    void *so = dlopen(argv[1], RTLD_NOW);
    if (!so) { std::fprintf(stderr, "%s\n", dlerror()); return 2; }
#define F(name) const auto name = reinterpret_cast<decltype(&::name)>(dlsym(so, #name)); if (!name) { std::fprintf(stderr, "no " #name "\n"); return 2; }
    F(retro_set_environment) F(retro_set_video_refresh) F(retro_set_audio_sample_batch) F(retro_set_input_poll) F(retro_set_input_state)
    F(retro_init) F(retro_load_game) F(retro_run) F(retro_serialize_size) F(retro_serialize) F(retro_unserialize) F(retro_unload_game) F(retro_deinit)
    F(retro_reset)
    retro_set_environment(env); retro_set_video_refresh(video); retro_set_audio_sample_batch(audio); retro_set_input_poll(poll); retro_set_input_state(input);
    retro_init();
    retro_game_info game = {argv[2], nullptr, 0, nullptr};
    if (!retro_load_game(&game)) { std::printf("LOADFAIL %s\n", argv[2]); return 1; }
    const int ticks = argc > 3 ? std::atoi(argv[3]) : 1200;
    double worst = 0, total = 0;
    size_t biggest = 0;
    int bad = 0, checks = 0;
    auto run = [&] { retro_run(); ++s_tick; };
    while (s_tick < ticks) {
        const auto t0 = std::chrono::steady_clock::now();
        run();
        const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
        total += ms;
        if (ms > worst) worst = ms;
        if (s_tick % 97 == 0) {
            std::vector<char> state(retro_serialize_size());
            if (state.size() > biggest) biggest = state.size();
            if (!retro_serialize(state.data(), state.size())) { std::puts("SAVEFAIL"); return 1; }
            const int at = s_tick;
            std::vector<uint16_t> seen;
            std::vector<uint32_t> heard;
            for (int i = 0; i < 40; ++i) { run(); seen.insert(seen.end(), s_px, s_px + 128 * 128); heard.push_back(s_heard); }
            if (!retro_unserialize(state.data(), state.size())) { std::puts("LOADSTATEFAIL"); return 1; }
            s_tick = at;
            ++checks;
            for (int i = 0; i < 40; ++i) { run(); if (heard[size_t(i)] != s_heard || std::memcmp(&seen[size_t(i) * 128 * 128], s_px, sizeof s_px)) { ++bad; break; } }
        }
    }
    if (argc > 4) {
        std::ofstream f(argv[4], std::ios::binary);
        f << "P6 128 128 255\n";
        for (uint16_t p : s_px) { const char c[3] = {char(p >> 11 << 3), char((p >> 5 & 63) << 2), char((p & 31) << 3)}; f.write(c, 3); }
    }
    retro_unload_game();
    retro_deinit();
    dlclose(so); // leftovers of the core must not crash the exit
    std::printf("%s states %d of %d, size %.1fMB, mean %.2fms worst %.2fms loudest %d\n", bad ? "STATEDIFF" : "ok", checks - bad, checks, biggest / 1048576., total / ticks, worst, s_loudest);
    return bad ? 1 : 0;
}
