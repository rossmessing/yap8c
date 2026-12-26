// yap8c - Copyright (C) 2026 yap8c contributors. GPL-3.0-or-later.
// coretime CORE CART REFRESHES [paced]: runs any libretro core with scripted buttons and shows how long each
// screen refresh takes and how many are late. "paced" waits for each refresh, as a player does, which lets
// the processor slow itself down in between. SPREAD=1 or 0 turns that option of yap8c on or off.
#include "../src/libretro/libretro.h"
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <dlfcn.h>
#include <fstream>
#include <iterator>
#include <string>
#include <thread>
#include <vector>
static int s_tick;
static bool env(unsigned cmd, void *data)
{
    if (cmd == RETRO_ENVIRONMENT_GET_SYSTEM_DIRECTORY || cmd == RETRO_ENVIRONMENT_GET_SAVE_DIRECTORY) { *static_cast<const char **>(data) = "/tmp"; return true; }
    if (cmd == RETRO_ENVIRONMENT_GET_SAVE_DIRECTORY) { *static_cast<const char **>(data) = "/dev/null"; return true; } // or saves land beside the cart
    if (cmd == RETRO_ENVIRONMENT_GET_VARIABLE && std::getenv("SPREAD")) {
        retro_variable *v = static_cast<retro_variable *>(data);
        if (std::string(v->key) == "yap8c_spread") { v->value = std::string(std::getenv("SPREAD")) == "0" ? "Off" : "On"; return true; }
    }
    return cmd == RETRO_ENVIRONMENT_SET_PIXEL_FORMAT;
}
static void video(const void *, unsigned, unsigned, size_t) {}
static void sample(int16_t, int16_t) {}
static size_t audio(const int16_t *, size_t n) { return n; }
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
    if (argc < 4) return 2;
    void *so = dlopen(argv[1], RTLD_NOW);
    if (!so) { std::fprintf(stderr, "%s\n", dlerror()); return 2; }
#define F(name) const auto name = reinterpret_cast<decltype(&::name)>(dlsym(so, #name)); if (!name) { std::fprintf(stderr, "no " #name "\n"); return 2; }
    F(retro_set_environment) F(retro_set_video_refresh) F(retro_set_audio_sample) F(retro_set_audio_sample_batch) F(retro_set_input_poll) F(retro_set_input_state)
    F(retro_init) F(retro_load_game) F(retro_run) F(retro_get_system_av_info)
    retro_set_environment(env); retro_set_video_refresh(video); retro_set_audio_sample(sample); retro_set_audio_sample_batch(audio); retro_set_input_poll(poll); retro_set_input_state(input);
    retro_init();
    std::ifstream f(argv[2], std::ios::binary);
    std::string data((std::istreambuf_iterator<char>(f)), {});
    retro_game_info game = {argv[2], data.data(), data.size(), nullptr};
    if (!retro_load_game(&game)) { std::puts("load failed"); return 1; }
    retro_system_av_info av = {};
    retro_get_system_av_info(&av);
    const double refresh = 1000 / (av.timing.fps > 1 ? av.timing.fps : 60);
    std::vector<double> ms;
    double behind = 0, most = 0, total = 0;
    int late = 0;
    const bool paced = argc > 4;
    auto next = std::chrono::steady_clock::now();
    for (; s_tick < std::atoi(argv[3]); ++s_tick) {
        const auto from = std::chrono::steady_clock::now();
        retro_run();
        const double t = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - from).count();
        ms.push_back(t);
        next += std::chrono::microseconds(int64_t(refresh * 1000));
        if (paced) { std::this_thread::sleep_until(next); next = std::max(next, std::chrono::steady_clock::now() - std::chrono::microseconds(int64_t(refresh * 1000))); }
        total += t;
        late += t > refresh;
        behind = std::max(0., behind + t - refresh); // how much sound must be in store to hide it
        most = std::max(most, behind);
    }
    std::sort(ms.begin(), ms.end());
    const size_t n = ms.size();
    std::printf("fps %.2f mean %.2f 99%% %.2f worst %.2f late %d of %zu, furthest behind %.1fms\n", av.timing.fps, total / double(n), ms[n * 99 / 100], ms[n - 1], late, n, most);
    std::fflush(stdout);
    std::_Exit(0);
}
