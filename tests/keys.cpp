// yap8c - Copyright (C) 2026 yap8c contributors. GPL-3.0-or-later.
// keys CORE: plays the part of RetroArch. Presses keys and checks what the cart sees, then restarts
// and reopens the game, and moves a state across.
#include "../src/libretro/libretro.h"
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <dlfcn.h>
#include <string>
#include <vector>
static std::string said;
static retro_keyboard_callback keys;
static void RETRO_CALLCONV note(retro_log_level, const char *f, ...) { char b[4096]; va_list a; va_start(a, f); std::vsnprintf(b, sizeof b, f, a); va_end(a); said += b; }
static const char *layout;         // the button option, or none
static bool changed;
static std::string names;          // what A and B are called
static unsigned pressed = 99;
static unsigned wanted;            // the sound rate the player asks for, 0: it doesn't say
static unsigned options_version;   // 0: as RetroArch before 2019
static std::string options;        // the options in the older way of writing them
static bool env(unsigned cmd, void *data)
{
    if (cmd == RETRO_ENVIRONMENT_GET_CORE_OPTIONS_VERSION) { *static_cast<unsigned *>(data) = options_version; return options_version > 0; }
    if (cmd == RETRO_ENVIRONMENT_SET_VARIABLES) {
        options.clear();
        for (auto *v = static_cast<const retro_variable *>(data); v->key; ++v) options += std::string(v->key) + "=" + v->value + "\n";
        return true;
    }
    if (cmd == RETRO_ENVIRONMENT_SET_CORE_OPTIONS) { // written as the older way would have it, if everything is there
        options.clear();
        for (auto *o = static_cast<const retro_core_option_definition *>(data); o->key; ++o) {
            bool found = false;
            options += std::string(o->key) + "=" + o->desc + "; " + o->default_value;
            for (auto *v = o->values; v->value; ++v)
                if (std::strcmp(v->value, o->default_value)) options += std::string("|") + v->value; else found = true;
            options += found && o->info && *o->info ? "\n" : " INCOMPLETE\n";
        }
        return true;
    }
    if (cmd == RETRO_ENVIRONMENT_GET_VARIABLE) {
        auto *v = static_cast<retro_variable *>(data);
        if (std::strcmp(v->key, "yap8c_buttons") || !layout) return false;
        v->value = layout;
        return true;
    }
    if (cmd == RETRO_ENVIRONMENT_GET_SAVE_DIRECTORY) { *static_cast<const char **>(data) = "/dev/null"; return true; } // or saves land beside the cart
    if (cmd == RETRO_ENVIRONMENT_GET_VARIABLE_UPDATE) { *static_cast<bool *>(data) = changed; changed = false; return true; }
    if (cmd == RETRO_ENVIRONMENT_SET_INPUT_DESCRIPTORS) {
        names.clear();
        for (auto *d = static_cast<const retro_input_descriptor *>(data); d->description; ++d)
            if (!d->port && (d->id == RETRO_DEVICE_ID_JOYPAD_A || d->id == RETRO_DEVICE_ID_JOYPAD_B)) names += d->description;
        return true;
    }
    if (cmd == RETRO_ENVIRONMENT_SET_KEYBOARD_CALLBACK) { keys = *static_cast<retro_keyboard_callback *>(data); return true; }
    if (cmd == 62) return true; // this player watches over its sound reserve, so the core needn't
    if (cmd == (81 | RETRO_ENVIRONMENT_EXPERIMENTAL)) { *static_cast<unsigned *>(data) = wanted; return wanted > 0; } // the sound rate
    if (cmd == RETRO_ENVIRONMENT_GET_LOG_INTERFACE) { static_cast<retro_log_callback *>(data)->log = note; return true; }
    return cmd == RETRO_ENVIRONMENT_SET_PIXEL_FORMAT;
}
int main(int argc, char **argv)
{
    void *so = argc > 1 ? dlopen(argv[1], RTLD_NOW) : nullptr;
    if (!so) return 2;
#define F(name) const auto name = reinterpret_cast<decltype(&::name)>(dlsym(so, #name))
    F(retro_set_environment); F(retro_set_video_refresh); F(retro_set_input_poll); F(retro_set_input_state);
    F(retro_set_audio_sample_batch); F(retro_init); F(retro_load_game); F(retro_run); F(retro_unload_game); F(retro_deinit);
    F(retro_get_system_av_info); F(retro_reset); F(retro_serialize_size); F(retro_serialize); F(retro_unserialize); F(retro_get_memory_data); F(retro_get_memory_size);
    retro_set_environment(env);
    const std::string plain = options;
    options_version = 2;
    retro_set_environment(env);
    bool fine_options = options == plain && plain.find("yap8c_cpu=CPU speed; Accurate|2x (less slowdown)|4x (almost no slowdown)\n") != std::string::npos;
    retro_set_video_refresh([](const void *, unsigned, unsigned, size_t) {});
    retro_set_input_poll([] {});
    retro_set_input_state([](unsigned port, unsigned device, unsigned, unsigned id) -> int16_t { return !port && device == RETRO_DEVICE_JOYPAD && id == pressed; });
    retro_set_audio_sample_batch([](const int16_t *, size_t n) { return n; });
    const std::string cart = "pico-8 cartridge // http://www.pico-8.com\nversion 42\n__lua__\npoke(0x5f2d,1)\n"
        "function _update60() local s=\"\" while stat(30) do s..=ord(stat(31))..\",\" end\n"
        "for i=0,255 do if stat(28,i) then s..=\"k\"..i..\",\" end end if s!=\"\" then printh(\"<\"..s..\">\") end end\n";
    const std::string path = std::string(argv[1]) + ".keys.p8";
    std::FILE *f = std::fopen(path.c_str(), "wb");
    if (!f) return 2;
    std::fwrite(cart.data(), 1, cart.size(), f); std::fclose(f);
    const retro_game_info game = {path.c_str(), cart.data(), cart.size(), nullptr};
    retro_init();
    const bool ok = retro_load_game(&game);
    if (!ok || !keys.callback) { std::puts("no game or no keyboard"); return 1; }
    for (int i = 0; i < 5; ++i) retro_run();
    keys.callback(true, RETROK_a, 'a', 0); retro_run(); keys.callback(false, RETROK_a, 0, 0); retro_run();
    keys.callback(true, RETROK_e, 'E', RETROKMOD_SHIFT); keys.callback(false, RETROK_e, 0, 0); // quicker than a frame
    keys.callback(true, RETROK_RETURN, 0, 0); retro_run(); keys.callback(false, RETROK_RETURN, 0, 0);
    keys.callback(true, RETROK_UNKNOWN, 0x20ac, 0); keys.callback(true, 100000, 0, 0); // not on PICO-8's keyboard
    for (int i = 0; i < 100; ++i) keys.callback(true, RETROK_1, '1', 0); // more than there is room for
    keys.callback(false, RETROK_1, 0, 0);
    for (int i = 0; i < 5; ++i) retro_run();
    const std::string typed = said;
    retro_reset();
    for (int i = 0; i < 5; ++i) retro_run();
    std::string state(retro_serialize_size(), 0);
    bool fine = retro_serialize(&state[0], state.size()) && retro_get_memory_data(RETRO_MEMORY_SYSTEM_RAM) && !retro_get_memory_size(RETRO_MEMORY_SAVE_RAM);
    retro_unload_game();
    fine &= !retro_get_memory_data(RETRO_MEMORY_SYSTEM_RAM) && !retro_unserialize(state.data(), state.size()) && !retro_serialize_size();
    retro_run(); retro_reset(); // with no game: nothing to do, nothing to crash
    fine &= retro_load_game(&game) && retro_unserialize(state.data(), state.size());
    for (int i = 0; i < 5; ++i) retro_run();
    fine &= said == typed; // no keys are stuck

    // Buttons, with the option as it starts, swapped while playing, and back. O is bit 4 and X is bit 5.
    const auto *ram = static_cast<const unsigned char *>(retro_get_memory_data(RETRO_MEMORY_SYSTEM_RAM));
    auto press = [&](unsigned id) { pressed = id; retro_run(); retro_run(); const int got = ram[0x5f4c]; pressed = 99; retro_run(); retro_run(); return got; };
    for (const char *way : {static_cast<const char *>(nullptr), "O on B, X on A", "O on A, X on B"}) {
        const bool swapped = way && way[5] == 'B';
        layout = way; changed = true; retro_run();
        fine &= names == (swapped ? "XO" : "OX");
        fine &= press(RETRO_DEVICE_ID_JOYPAD_A) == (swapped ? 32 : 16) && press(RETRO_DEVICE_ID_JOYPAD_B) == (swapped ? 16 : 32);
        fine &= press(RETRO_DEVICE_ID_JOYPAD_LEFT) == 1;
    }
    // Sound: a second of a high note has as many samples as promised, and those in between lie on the curve, also from frame to frame
    const std::string tune = "pico-8 cartridge // http://www.pico-8.com\nversion 42\n__lua__\nsfx(0)\nfunction _update60() end\n__sfx__\n00100000"
        + [] { std::string n; for (int i = 0; i < 32; ++i) n += "39070"; return n; }() + "\n";
    f = std::fopen(path.c_str(), "wb");
    if (!f) return 2;
    std::fwrite(tune.data(), 1, tune.size(), f); std::fclose(f);
    const retro_game_info note = {path.c_str(), tune.data(), tune.size(), nullptr};
    static std::vector<int16_t> sound;
    retro_set_audio_sample_batch([](const int16_t *p, size_t n) { sound.insert(sound.end(), p, p + n * 2); return n; });
    for (unsigned rate : {44100u, 48000u, 0u}) { // those that don't say get 48000
    wanted = rate; sound.clear();
    retro_unload_game();
    fine &= retro_load_game(&note);
    retro_system_av_info av = {}; retro_get_system_av_info(&av); // players ask once, after loading
    for (int i = 0; i < 60; ++i) retro_run();
    const unsigned due = rate ? rate : 48000;
    bool smooth = av.timing.sample_rate == due && sound.size() == 2 * due;
    double off = 0, all = 0; // squares
    for (size_t i = 6; i + 7 < sound.size(); i += 4) { // i: one in between, left
        const double curve = (9. * (sound[i - 2] + sound[i + 2]) - sound[i - 6] - sound[i + 6]) / 16;
        off += (sound[i] - curve) * (sound[i] - curve); all += curve * curve;
        smooth &= sound[i] == sound[i + 1];
    }
    if (!smooth || all < 1e9 || off > all * .0012) { std::printf("sound: %g Hz, %zu samples, %g off of %g\n", av.timing.sample_rate, sound.size() / 2, off, all); return 1; }
    }
    const retro_game_info none = {"/no/such/cart.p8", nullptr, 0, nullptr};
    retro_unload_game();
    fine &= !retro_load_game(&none) && !retro_load_game(nullptr);
    retro_deinit();
    std::remove(path.c_str());
    if (!fine_options) { std::printf("options differ:\n%s\n%s\n", plain.c_str(), options.c_str()); return 1; }
    if (!fine) { std::puts("restarting, reopening or states went wrong"); return 1; }
    std::string want = "<97,k4,><132,13,k40,><", got;
    for (int i = 0; i < 32; ++i) want += "49,";
    want += ">";
    for (size_t a = 0; (a = said.find('<', a)) != std::string::npos; ) { const size_t b = said.find('>', a); if (b == std::string::npos) break; got += said.substr(a, b - a + 1); a = b; }
    if (got != want) { std::printf("got  %s\nwant %s\n%s\n", got.c_str(), want.c_str(), said.c_str()); return 1; }
    std::puts("ok");
}
