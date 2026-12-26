// yap8c - Copyright (C) 2026 yap8c contributors. GPL-3.0-or-later.
// The RetroArch (libretro) side of yap8c.
#include "libretro.h"
#include "machine.h"
#include <algorithm>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <fstream>
#include <iterator>
#include <memory>
#include <sys/stat.h>
#ifdef _WIN32
#include <direct.h>
#endif
#ifndef RETRO_ENVIRONMENT_GET_NETPLAY_CLIENT_INDEX // newer than our libretro.h
#define RETRO_ENVIRONMENT_GET_NETPLAY_CLIENT_INDEX (82 | RETRO_ENVIRONMENT_EXPERIMENTAL)
#endif
using namespace yap8c;

static retro_environment_t s_env;
static retro_video_refresh_t s_video;
static retro_audio_sample_batch_t s_audio;
static retro_input_poll_t s_poll;
static retro_input_state_t s_input;
static retro_log_printf_t s_log;
static std::unique_ptr<Machine> s_machine;
static std::unique_ptr<Cart> s_cart;
static uint16_t s_screen[128 * 128];
static uint32_t s_boost = 1;
static bool s_spread;
#ifdef YAP8C_SPREAD_ON // builds for slow handhelds start with it on
#define SPREAD_CHOICES "On|Off"
static const bool s_spread_default = true;
#else
#define SPREAD_CHOICES "Off|On"
static const bool s_spread_default = false;
#endif
static bool s_masks;
static size_t s_state_size;

static void say(retro_log_level level, const char *text)
{
    if (s_log) s_log(level, "[yap8c] %s\n", text);
}

static void show(const std::string &text)
{
    say(RETRO_LOG_ERROR, text.c_str());
    retro_message m = {text.c_str(), 300};
    s_env(RETRO_ENVIRONMENT_SET_MESSAGE, &m);
}

// ---- saves: a file for each cartdata() name, as in PICO-8, so that one game can read another's ----

static std::string s_saves;  // the folder, with a slash
static bool s_complained;

static std::string save_path(const std::string &name) { return s_saves + name + ".p8d.txt"; }

static void make_folder(const std::string &path)
{
#ifdef _WIN32
    _mkdir(path.c_str());
#else
    mkdir(path.c_str(), 0777);
#endif
}

// 64 numbers of eight hex digits, eight on a line.
static bool find_saved(const std::string &name, uint8_t *bytes)
{
    std::FILE *f = std::fopen(save_path(name).c_str(), "rb");
    if (!f) return false;
    for (size_t i = 0; i < Machine::SAVED; i += 4) {
        unsigned v;
        if (std::fscanf(f, "%8x", &v) != 1) break;
        for (int b = 0; b < 4; ++b) bytes[i + b] = uint8_t(v >> 8 * b);
    }
    std::fclose(f);
    return true;
}

// Written beside the old file first, so that a flat battery can't leave half a file.
static bool keep_saved(const std::string &name, const uint8_t *bytes)
{
    unsigned player = 0;
    if (s_env(RETRO_ENVIRONMENT_GET_NETPLAY_CLIENT_INDEX, &player) && player) return true; // the host's saves, not ours
    std::string text;
    for (size_t i = 0; i < Machine::SAVED; i += 4) {
        char hex[12];
        std::snprintf(hex, sizeof hex, "%02x%02x%02x%02x%s", bytes[i + 3], bytes[i + 2], bytes[i + 1], bytes[i], i % 32 == 28 ? "\n" : "");
        text += hex;
    }
    make_folder(s_saves.substr(0, s_saves.size() - 1));
    const std::string path = save_path(name), part = path + ".part";
    bool ok = false;
    if (std::FILE *f = std::fopen(part.c_str(), "wb")) {
        ok = std::fwrite(text.data(), 1, text.size(), f) == text.size();
        ok &= !std::fclose(f);
#ifdef _WIN32
        if (ok) std::remove(path.c_str()); // or rename() fails
#endif
        ok = ok && !std::rename(part.c_str(), path.c_str());
        if (!ok) std::remove(part.c_str());
    }
    if (!ok && !s_complained) { s_complained = true; show("Can't write saves to " + s_saves); }
    return ok;
}

// Early versions kept saves in RetroArch's .srm file: four times a number made from the name, and the
// bytes. They are read when a name has no file yet, and left alone.
static bool find_old_saved(const std::string &name, const std::string &srm, uint8_t *bytes)
{
    uint32_t id = 2166136261u;
    for (char c : name) id = (id ^ uint8_t(c)) * 16777619u;
    uint8_t all[4][4 + Machine::SAVED];
    std::FILE *f = std::fopen(srm.c_str(), "rb");
    if (!f) return false;
    const bool whole = std::fread(all, 1, sizeof all, f) == sizeof all && std::fgetc(f) == EOF;
    std::fclose(f);
    for (int i = 0; whole && i < 4; ++i) {
        uint32_t is;
        std::memcpy(&is, all[i], 4);
        if (is == id) { std::memcpy(bytes, all[i] + 4, Machine::SAVED); return true; }
    }
    return false;
}

static void set_up_saves(const std::string &folder, const std::string &file)
{
    const char *given = nullptr;
    std::string base = s_env(RETRO_ENVIRONMENT_GET_SAVE_DIRECTORY, &given) && given && *given ? given : folder.empty() ? "." : folder;
    while (base.size() > 1 && (base.back() == '/' || base.back() == '\\')) base.pop_back();
    const size_t slash = base.find_last_of("/\\");
    // RetroArch can already have sorted saves into a folder for each core.
    const bool ours = base.substr(slash == std::string::npos ? 0 : slash + 1) == "yap8c";
    s_saves = base + (ours ? "/" : "/yap8c/");
    s_complained = false;
    const std::string srm = base + "/" + file.substr(0, file.find_last_of('.')) + ".srm";
    s_machine->find_saved = [srm](const std::string &name, uint8_t *bytes) {
        if (find_saved(name, bytes)) return true;
        if (!find_old_saved(name, srm, bytes)) return false;
        keep_saved(name, bytes);
        return true;
    };
    s_machine->keep_saved = keep_saved;
}

static bool s_swap; // O on RetroPad B and X on A

// The names RetroArch shows for the buttons.
static void name_buttons()
{
#define B(id, name) {0, RETRO_DEVICE_JOYPAD, 0, RETRO_DEVICE_ID_JOYPAD_##id, name}
    static retro_input_descriptor pads[8 * 7 + 1];
    const retro_input_descriptor pad[7] = {B(LEFT, "Left"), B(RIGHT, "Right"), B(UP, "Up"), B(DOWN, "Down"), B(A, s_swap ? "X" : "O"), B(B, s_swap ? "O" : "X"), B(START, "Pause menu")};
#undef B
    for (unsigned n = 0; n < 8 * 7; ++n) { pads[n] = pad[n % 7]; pads[n].port = n / 7; }
    s_env(RETRO_ENVIRONMENT_SET_INPUT_DESCRIPTORS, pads);
}

static void read_options()
{
    retro_variable v = {"yap8c_cpu", nullptr};
    s_boost = 1;
    if (s_env(RETRO_ENVIRONMENT_GET_VARIABLE, &v) && v.value) {
        if (!std::strncmp(v.value, "2x", 2)) s_boost = 2;
        else if (!std::strncmp(v.value, "4x", 2)) s_boost = 4;
    }
    v = {"yap8c_spread", nullptr};
    s_spread = s_env(RETRO_ENVIRONMENT_GET_VARIABLE, &v) && v.value ? !std::strcmp(v.value, "On") : s_spread_default;
    v = {"yap8c_buttons", nullptr};
    s_swap = s_env(RETRO_ENVIRONMENT_GET_VARIABLE, &v) && v.value && !std::strncmp(v.value, "O on B", 6);
    name_buttons();
    if (s_machine) { s_machine->set_boost(s_boost); s_machine->set_spread(s_spread); }
}

extern "C" {

// ---- keyboard ----
// Events arrive between frames, so they wait here for the next one.
static uint8_t s_keys[32];
static char s_typed[32];
static size_t s_typed_count;

// PICO-8 numbers keys as SDL does, by their place on the keyboard.
static int scan_code(unsigned k)
{
    if (k >= RETROK_a && k <= RETROK_z) return int(k - RETROK_a) + 4;
    if (k >= RETROK_1 && k <= RETROK_9) return int(k - RETROK_1) + 30;
    if (k >= RETROK_F1 && k <= RETROK_F12) return int(k - RETROK_F1) + 58;
    if (k >= RETROK_KP1 && k <= RETROK_KP9) return int(k - RETROK_KP1) + 89;
    static const uint16_t other[][2] = {{RETROK_0, 39}, {RETROK_RETURN, 40}, {RETROK_ESCAPE, 41}, {RETROK_BACKSPACE, 42}, {RETROK_TAB, 43},
        {RETROK_SPACE, 44}, {RETROK_MINUS, 45}, {RETROK_EQUALS, 46}, {RETROK_LEFTBRACKET, 47}, {RETROK_RIGHTBRACKET, 48},
        {RETROK_BACKSLASH, 49}, {RETROK_SEMICOLON, 51}, {RETROK_QUOTE, 52}, {RETROK_BACKQUOTE, 53}, {RETROK_COMMA, 54},
        {RETROK_PERIOD, 55}, {RETROK_SLASH, 56}, {RETROK_CAPSLOCK, 57}, {RETROK_INSERT, 73}, {RETROK_HOME, 74}, {RETROK_PAGEUP, 75},
        {RETROK_DELETE, 76}, {RETROK_END, 77}, {RETROK_PAGEDOWN, 78}, {RETROK_RIGHT, 79}, {RETROK_LEFT, 80}, {RETROK_DOWN, 81},
        {RETROK_UP, 82}, {RETROK_KP_DIVIDE, 84}, {RETROK_KP_MULTIPLY, 85}, {RETROK_KP_MINUS, 86}, {RETROK_KP_PLUS, 87},
        {RETROK_KP_ENTER, 88}, {RETROK_KP0, 98}, {RETROK_KP_PERIOD, 99}, {RETROK_LCTRL, 224}, {RETROK_LSHIFT, 225},
        {RETROK_LALT, 226}, {RETROK_LSUPER, 227}, {RETROK_RCTRL, 228}, {RETROK_RSHIFT, 229}, {RETROK_RALT, 230}, {RETROK_RSUPER, 231}};
    for (auto &o : other) if (o[0] == k) return o[1];
    return -1;
}

static void RETRO_CALLCONV keyboard(bool down, unsigned key, uint32_t character, uint16_t)
{
    const int code = scan_code(key);
    if (code >= 0) s_keys[code >> 3] = uint8_t(down ? s_keys[code >> 3] | 1 << (code & 7) : s_keys[code >> 3] & ~(1 << (code & 7)));
    if (!down) return;
    // Frontends disagree about characters for these keys, so the key itself decides.
    if (key == RETROK_RETURN || key == RETROK_KP_ENTER) character = 13;
    else if (key == RETROK_BACKSPACE) character = 8;
    else if (key == RETROK_TAB) character = 9;
    else if (character < 32 || character > 126) return;
    if (s_typed_count < sizeof s_typed) s_typed[s_typed_count++] = char(character);
}

void retro_set_environment(retro_environment_t env)
{
    s_env = env;
    static const retro_variable options[] = {
        {"yap8c_buttons", "O and X buttons; O on A, X on B|O on B, X on A"},
        {"yap8c_cpu", "CPU speed; Accurate|2x (less slowdown)|4x (no slowdown)"},
        {"yap8c_spread", "Spread out heavy frames (for slow devices); " SPREAD_CHOICES},
        {nullptr, nullptr},
    };
    env(RETRO_ENVIRONMENT_SET_VARIABLES, const_cast<retro_variable *>(options));
}

void retro_set_video_refresh(retro_video_refresh_t f) { s_video = f; }
void retro_set_audio_sample(retro_audio_sample_t) {}
void retro_set_audio_sample_batch(retro_audio_sample_batch_t f) { s_audio = f; }
void retro_set_input_poll(retro_input_poll_t f) { s_poll = f; }
void retro_set_input_state(retro_input_state_t f) { s_input = f; }
void retro_set_controller_port_device(unsigned, unsigned) {}
unsigned retro_api_version() { return RETRO_API_VERSION; }
unsigned retro_get_region() { return RETRO_REGION_NTSC; }
void retro_cheat_reset() {}
void retro_cheat_set(unsigned, bool, const char *) {}
bool retro_load_game_special(unsigned, const retro_game_info *, size_t) { return false; }

void retro_init()
{
    retro_log_callback log;
    s_log = s_env(RETRO_ENVIRONMENT_GET_LOG_INTERFACE, &log) ? log.log : nullptr;
    s_masks = s_env(RETRO_ENVIRONMENT_GET_INPUT_BITMASKS, nullptr);
}

void retro_deinit()
{
    if (s_machine) s_machine->store_now();
    s_machine.reset();
    s_cart.reset();
}

void retro_get_system_info(retro_system_info *i)
{
    std::memset(i, 0, sizeof *i);
    i->library_name = "yap8c";
    i->library_version = "0.1";
    i->valid_extensions = "p8|png";
    i->need_fullpath = true; // multi-cart games read the files beside them
}

void retro_get_system_av_info(retro_system_av_info *i)
{
    std::memset(i, 0, sizeof *i);
    i->geometry.base_width = i->geometry.max_width = 128;
    i->geometry.base_height = i->geometry.max_height = 128;
    i->geometry.aspect_ratio = 1;
    i->timing.fps = 60;
    i->timing.sample_rate = Sound::RATE;
}

bool retro_load_game(const retro_game_info *game)
{
    if (!game || !game->path) return false;
    retro_pixel_format format = RETRO_PIXEL_FORMAT_RGB565;
    if (!s_env(RETRO_ENVIRONMENT_SET_PIXEL_FORMAT, &format)) return false;

    retro_keyboard_callback keys = {keyboard};
    s_env(RETRO_ENVIRONMENT_SET_KEYBOARD_CALLBACK, &keys);
    std::memset(s_keys, 0, sizeof s_keys);
    s_typed_count = 0;
    uint64_t quirks = RETRO_SERIALIZATION_QUIRK_CORE_VARIABLE_SIZE | RETRO_SERIALIZATION_QUIRK_PLATFORM_DEPENDENT;
    s_env(RETRO_ENVIRONMENT_SET_SERIALIZATION_QUIRKS, &quirks);

    const std::string path = game->path;
    const size_t slash = path.find_last_of("/\\");
    const std::string folder = slash == std::string::npos ? "" : path.substr(0, slash + 1);
    const ReadFile read = [folder](const std::string &name, std::string &out) { return read_beside(folder, name, out); };
    std::string data, error;
    s_cart = std::make_unique<Cart>();
    if (!read(path.substr(folder.size()), data)) { show("Cannot open " + path); return false; }
    if (!parse_cart(data, path.substr(folder.size()), read, *s_cart, error)) { show(error); return false; }
    s_machine = std::make_unique<Machine>();
    s_machine->read = read;
    s_machine->seed = uint32_t(std::time(nullptr));
    set_up_saves(folder, path.substr(folder.size()));
    s_state_size = 0;
    if (!s_machine->load(*s_cart)) say(RETRO_LOG_ERROR, s_machine->error.c_str()); // the screen explains it
    read_options();
    return true;
}

void retro_unload_game()
{
    if (s_machine) s_machine->store_now();
    s_machine.reset();
    s_cart.reset();
}

void retro_reset()
{
    if (!s_machine) return;
    s_machine->load(*s_cart);
    s_machine->set_boost(s_boost);
    s_machine->set_spread(s_spread);
}

void retro_run()
{
    if (!s_machine) return;
    Core &c = s_machine->core();
    bool changed = false;
    if (s_env(RETRO_ENVIRONMENT_GET_VARIABLE_UPDATE, &changed) && changed) read_options();
    if (c.boost != s_boost) s_machine->set_boost(s_boost); // a loaded state may carry another speed
    s_machine->set_spread(s_spread);

    s_poll();
    // PICO-8's button order
    const unsigned order[7] = {RETRO_DEVICE_ID_JOYPAD_LEFT, RETRO_DEVICE_ID_JOYPAD_RIGHT, RETRO_DEVICE_ID_JOYPAD_UP,
        RETRO_DEVICE_ID_JOYPAD_DOWN, unsigned(s_swap ? RETRO_DEVICE_ID_JOYPAD_B : RETRO_DEVICE_ID_JOYPAD_A), unsigned(s_swap ? RETRO_DEVICE_ID_JOYPAD_A : RETRO_DEVICE_ID_JOYPAD_B), RETRO_DEVICE_ID_JOYPAD_START};
    for (int p = 0; p < 8; ++p) {
        uint8_t bits = 0;
        const int mask = s_masks ? s_input(p, RETRO_DEVICE_JOYPAD, 0, RETRO_DEVICE_ID_JOYPAD_MASK) : 0;
        for (int b = 0; b < 7; ++b)
            if (s_masks ? mask >> order[b] & 1 : s_input(p, RETRO_DEVICE_JOYPAD, 0, order[b])) bits |= 1 << b;
        s_machine->press(p, bits);
    }
    std::memcpy(c.keys, s_keys, sizeof c.keys);
    for (size_t i = 0; i < s_typed_count; ++i) s_machine->type(uint8_t(s_typed[i]));
    s_typed_count = 0;
    auto mouse = [](unsigned id) { return s_input(0, RETRO_DEVICE_MOUSE, 0, id); };
    c.mouse_x = std::clamp(c.mouse_x + mouse(RETRO_DEVICE_ID_MOUSE_X), 0, 127);
    c.mouse_y = std::clamp(c.mouse_y + mouse(RETRO_DEVICE_ID_MOUSE_Y), 0, 127);
    c.mouse_buttons = (mouse(RETRO_DEVICE_ID_MOUSE_LEFT) ? 1 : 0) | (mouse(RETRO_DEVICE_ID_MOUSE_RIGHT) ? 2 : 0) | (mouse(RETRO_DEVICE_ID_MOUSE_MIDDLE) ? 4 : 0);
    c.mouse_wheel = (mouse(RETRO_DEVICE_ID_MOUSE_WHEELUP) ? 1 : 0) - (mouse(RETRO_DEVICE_ID_MOUSE_WHEELDOWN) ? 1 : 0);
    if (s_input(0, RETRO_DEVICE_POINTER, 0, RETRO_DEVICE_ID_POINTER_PRESSED)) { // touch screens
        c.mouse_x = std::clamp((s_input(0, RETRO_DEVICE_POINTER, 0, RETRO_DEVICE_ID_POINTER_X) + 0x7fff) * 128 / 0xffff, 0, 127);
        c.mouse_y = std::clamp((s_input(0, RETRO_DEVICE_POINTER, 0, RETRO_DEVICE_ID_POINTER_Y) + 0x7fff) * 128 / 0xffff, 0, 127);
        c.mouse_buttons |= 1;
    }

    s_machine->tick();
    if (!s_machine->output.empty()) { say(RETRO_LOG_INFO, s_machine->output.c_str()); s_machine->output.clear(); }
    if (!s_machine->error.empty()) { say(RETRO_LOG_ERROR, s_machine->error.c_str()); s_machine->error.clear(); }
    s_machine->video(s_screen, 128);
    s_video(s_screen, 128, 128, 128 * 2);
    int16_t both[2 * (sizeof c.heard / sizeof *c.heard)]; // left and right
    for (uint32_t i = 0; i < c.heard_count; ++i) both[i * 2] = both[i * 2 + 1] = c.heard[i];
    s_audio(both, c.heard_count);
}

// Carts use more memory as they run, but rewind and run-ahead ask for the size once.
// So the size has room to grow, and never shrinks while a game is loaded.
size_t retro_serialize_size()
{
    if (!s_machine) return 0;
    const size_t mb = 1 << 20, now = s_machine->state_size(), max = Machine::state_size_max();
    if (now > s_state_size) s_state_size = std::min(std::max(2 * mb, (now + mb / 2 + mb - 1) / mb * mb), max);
    return s_state_size;
}

bool retro_serialize(void *out, size_t size)
{
    if (!s_machine) return false;
    const size_t n = s_machine->save(out, size);
    if (!n) return false;
    std::memset(static_cast<char *>(out) + n, 0, size - n);
    return true;
}

bool retro_unserialize(const void *in, size_t size)
{
    if (!s_machine) return false;
    if (s_machine->restore(in, size)) return true;
    show(Machine::other_version(in, size) ? "This save state is from another version of yap8c and can't be loaded" : "This save state is damaged and can't be loaded");
    return false;
}

void *retro_get_memory_data(unsigned id)
{
    if (!s_machine) return nullptr;
    return id == RETRO_MEMORY_SYSTEM_RAM ? s_machine->core().ram : nullptr;
}

size_t retro_get_memory_size(unsigned id)
{
    if (!s_machine) return 0;
    return id == RETRO_MEMORY_SYSTEM_RAM ? sizeof s_machine->core().ram : 0;
}

} // extern "C"
