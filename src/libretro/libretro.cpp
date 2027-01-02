// yap8c - Copyright (C) 2026 yap8c contributors. GPL-3.0-or-later.
// The RetroArch (libretro) side of yap8c.
#include "libretro.h"
#include "resample.h"
#include "pace.h"
#include "../box/box.h"
#include "files.h"
#include "play.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <fstream>
#include <iterator>
#include <memory>
#include <random>
#ifndef RETRO_ENVIRONMENT_GET_SAVESTATE_CONTEXT // newer than our libretro.h
#define RETRO_ENVIRONMENT_GET_SAVESTATE_CONTEXT (72 | RETRO_ENVIRONMENT_EXPERIMENTAL)
#define RETRO_SAVESTATE_CONTEXT_ROLLBACK_NETPLAY 3
#endif
#ifndef RETRO_ENVIRONMENT_SET_AUDIO_BUFFER_STATUS_CALLBACK
#define RETRO_ENVIRONMENT_SET_AUDIO_BUFFER_STATUS_CALLBACK 62
#endif
#ifndef RETRO_ENVIRONMENT_GET_TARGET_SAMPLE_RATE
#define RETRO_ENVIRONMENT_GET_TARGET_SAMPLE_RATE (81 | RETRO_ENVIRONMENT_EXPERIMENTAL)
#endif
#ifndef RETRO_ENVIRONMENT_GET_NETPLAY_CLIENT_INDEX
#define RETRO_ENVIRONMENT_GET_NETPLAY_CLIENT_INDEX (82 | RETRO_ENVIRONMENT_EXPERIMENTAL)
#endif
#ifndef YAP8C_NAME // another one, to try a build beside the usual one: RetroArch keeps states and settings by it
#define YAP8C_NAME "yap8c"
#endif
using namespace yap8c;

static retro_environment_t s_env;
static retro_video_refresh_t s_video;
static retro_audio_sample_batch_t s_audio;
static retro_input_poll_t s_poll;
static retro_input_state_t s_input;
static retro_log_printf_t s_log;
static std::unique_ptr<Box> s_machine;
static uint32_t s_boost = 1;
static bool s_spread;
// Builds for slow devices start with it on. ARM computers with plain Linux are mostly those, and elsewhere it does no harm.
#if defined(YAP8C_SPREAD_ON) || (defined(__linux__) && !defined(__ANDROID__) && (defined(__aarch64__) || defined(__arm__)))
static const bool s_spread_default = true;
#else
static const bool s_spread_default = false;
#endif
static bool s_masks;
static size_t s_state_size;

// The rate that the player works with, so that it has nothing to convert. Those that don't say mostly use 48000.
static int s_rate = 48000;
static Pace s_pace;
static double s_left; // for the resampler
static bool s_paced; // whether to stretch the sound: only for players that don't watch over their reserve
static double now_ms() { return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
static void choose_rate()
{
    unsigned wanted = 0;
    s_rate = s_env(RETRO_ENVIRONMENT_GET_TARGET_SAMPLE_RATE, &wanted) && wanted && wanted % 22050 == 0 ? 44100 : 48000;
}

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
static bool s_copy;          // RetroArch's second instance, which only plays ahead: it never writes
static bool s_guest;         // the numbers came from someone else's game, in netplay
static int s_online;         // not 0 while playing online: frames until we think that it's over. RetroArch asks for a state at each frame

static std::string save_path(const std::string &name)
{
#ifdef _WIN32
    // Windows keeps these for itself, whatever comes after the dot.
    const std::string n = name.substr(0, 3);
    if ((name.size() == 3 && (n == "con" || n == "prn" || n == "aux" || n == "nul")) ||
        (name.size() == 4 && (n == "com" || n == "lpt") && name[3] >= '0' && name[3] <= '9')) return s_saves + "$" + name + ".p8d.txt";
#endif
    return s_saves + name + ".p8d.txt";
}

// 64 numbers of eight hex digits, eight on a line. Returns how many there were.
static size_t from_text(const std::string &text, uint8_t *bytes)
{
    size_t digits = 0;
    uint32_t v = 0;
    for (char ch : text) {
        const int d = ch >= '0' && ch <= '9' ? ch - '0' : ch >= 'a' && ch <= 'f' ? ch - 'a' + 10 : ch >= 'A' && ch <= 'F' ? ch - 'A' + 10 : -1;
        if (d < 0) { if (std::strchr(" \t\r\n", ch) && ch) continue; break; }
        v = v << 4 | uint32_t(d);
        if (++digits % 8) continue;
        for (int b = 0; b < 4; ++b) bytes[digits / 2 - 4 + size_t(b)] = uint8_t(v >> 8 * b);
        if (digits == Machine::SAVED * 2) break;
    }
    return digits / 8;
}

static std::string to_text(const uint8_t *bytes)
{
    std::string text;
    for (size_t i = 0; i < Machine::SAVED; i += 4) {
        char hex[12];
        std::snprintf(hex, sizeof hex, "%02x%02x%02x%02x%s", bytes[i + 3], bytes[i + 2], bytes[i + 1], bytes[i], i % 32 == 28 ? "\n" : "");
        text += hex;
    }
    return text;
}

static Machine::Found find_saved(const std::string &name, uint8_t *bytes)
{
    std::string text;
    const std::string path = save_path(name);
    switch (read_file(path, text, 1 << 16)) {
    case Read::NONE: return Machine::Found::NO;
    case Read::FAILED:
        if (!s_copy) show("Can't read the save " + path + ". It is left alone, and this game's progress is not saved");
        return Machine::Found::FAILED;
    case Read::OK: break;
    }
    const size_t n = from_text(text, bytes);
    if (n == Machine::SAVED / 4) return Machine::Found::YES;
    // Damaged. The game gets what is left, and the file is put aside.
    if (s_copy) return n ? Machine::Found::YES : Machine::Found::NO;
    if (!move_file(path, path + ".damaged")) {
        show("The save " + path + " is damaged. It is left alone, and this game's progress is not saved");
        return Machine::Found::FAILED;
    }
    show("The save " + path + " was damaged. It is now called " + name + ".p8d.txt.damaged, and the game goes on with what could be read");
    if (!n) return Machine::Found::NO;
    write_file(path, to_text(bytes));
    return Machine::Found::YES;
}

static bool keep_saved(const std::string &name, const uint8_t *bytes)
{
    if (s_copy || s_guest) return false;
    make_folder(s_saves.substr(0, s_saves.size() - 1));
    const bool ok = write_file(save_path(name), to_text(bytes));
    if (!ok && !s_complained) { s_complained = true; show("Can't write saves to " + s_saves); }
    return ok;
}

// A guest's machine is given the host's saved numbers along with everything else. They must not
// replace the guest's own, and stay the host's after leaving. So nothing is written until a restart.
static void look_for_host(bool ours, bool state)
{
    int context = 0;
    const bool online = state && s_env(RETRO_ENVIRONMENT_GET_SAVESTATE_CONTEXT, &context) && context == RETRO_SAVESTATE_CONTEXT_ROLLBACK_NETPLAY;
    if (online) s_online = 60;
    if (s_guest) return;
    bool guest;
    unsigned player = 0;
    if (s_env(RETRO_ENVIRONMENT_GET_NETPLAY_CLIENT_INDEX, &player)) guest = player != 0;
    // Older versions of RetroArch don't say who is the host, so there neither side saves.
    else guest = online;
    if (!guest) return;
    if (ours) s_machine->store_now(); // until here
    s_guest = true;
    show("Netplay: progress is not saved until you restart the game");
}

// yap8c recognises its own states by a stamp, which takes a secret that every device makes for itself.
// Without it, a state counts as someone else's: it loads, but the game then runs a bit slower, with all checks on.
static const char *const SECRET = "this-device.key";
static bool find_secret(uint8_t *bytes)
{
    std::string kept;
    if (read_file(s_saves + SECRET, kept, 64) == Read::OK && kept.size() == Stamp::SECRET) { std::memcpy(bytes, kept.data(), Stamp::SECRET); return true; }
    if (s_copy) return false;
    try {
        std::random_device random;
        for (size_t i = 0; i < Stamp::SECRET; ++i) bytes[i] = uint8_t(random());
    }
    catch (...) { return false; }
    make_folder(s_saves.substr(0, s_saves.size() - 1));
    write_file(s_saves + SECRET, std::string(reinterpret_cast<char *>(bytes), Stamp::SECRET)); // if not, it is good until the game is closed
    return true;
}

static Box::Proof proof()
{
    int context = 0;
    if (!s_env(RETRO_ENVIRONMENT_GET_SAVESTATE_CONTEXT, &context)) return Box::Proof::STAMP;
    if (context == RETRO_SAVESTATE_CONTEXT_ROLLBACK_NETPLAY) return Box::Proof::NONE; // RetroArch compares the states of both players
    return context == 1 || context == 2 ? Box::Proof::HOST : Box::Proof::STAMP; // 1, 2: run-ahead, which keeps them to itself
}

// Early versions kept saves in RetroArch's .srm file: four times a number made from the name, and the
// bytes. They are read when a name has no file yet, and left alone.
static bool find_old_saved(const std::string &name, const std::string &srm, uint8_t *bytes)
{
    uint32_t id = 2166136261u;
    for (char c : name) id = (id ^ uint8_t(c)) * 16777619u;
    const size_t slot = 4 + Machine::SAVED;
    std::string all;
    if (read_file(srm, all, 4 * slot) != Read::OK || all.size() != 4 * slot) return false;
    for (size_t i = 0; i < 4; ++i) {
        uint32_t is;
        std::memcpy(&is, &all[i * slot], 4);
        if (is == id) { std::memcpy(bytes, &all[i * slot + 4], Machine::SAVED); return true; }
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
    s_complained = s_copy = s_guest = false;
    s_online = 0;
    const std::string srm = base + "/" + file.substr(0, file.find_last_of('.')) + ".srm";
    s_machine->find_saved = [srm](const std::string &name, uint8_t *bytes) {
        const Machine::Found found = find_saved(name, bytes);
        if (found != Machine::Found::NO || !find_old_saved(name, srm, bytes)) return found;
        keep_saved(name, bytes);
        return Machine::Found::YES;
    };
    s_machine->keep_saved = keep_saved;
    s_machine->secret = find_secret;
}

// ---- recordings, for finding bugs: only when someone has made a folder "recordings" among the saves ----

static Play s_play;
static Play::Saves s_known;       // the saved numbers as they are now
static std::string s_play_path;   // empty: no such folder, or nothing written yet
static uint32_t s_play_written;
static bool s_recording;

static void write_play()
{
    if (!s_recording || s_copy || s_guest || !s_play.whole || s_play.end < 300 || s_play.end == s_play_written) return;
    const bool first = s_play_path.empty();
    if (first) {
        char when[32];
        const std::time_t now = std::time(nullptr);
        std::strftime(when, sizeof when, "-%Y%m%d-%H%M%S.txt", std::localtime(&now));
        s_play_path = s_saves + "recordings/" + s_play.cart.substr(0, s_play.cart.find(".p8")) + when;
    }
    s_recording = write_file(s_play_path, s_play.text());
    s_play_written = s_play.end;
    if (first && s_recording) show("Recording this play");
}

// Every start of a cart is a play of its own, and has its own random numbers.
static void follow_play()
{
    if (s_play.seed == s_machine->seed) return;
    write_play();
    s_play = Play();
    s_play.seed = s_machine->seed;
    s_play.cart = s_machine->core().name;
    s_play.cart.erase(0, s_play.cart.find_last_of("/\\") + 1); // carts can be in a folder below the first one's
    s_play.saves = s_known;
    s_play_path.clear();
    s_play_written = 0;
}

static void set_up_recording()
{
    s_play = Play();
    s_known.clear();
    s_play_path.clear();
    s_recording = true; // until writing fails
    s_machine->find_saved = [find = s_machine->find_saved](const std::string &name, uint8_t *bytes) {
        const Machine::Found found = find(name, bytes);
        follow_play();
        if (found == Machine::Found::YES) s_play.saves[name] = s_known[name] = std::string(reinterpret_cast<char *>(bytes), Machine::SAVED);
        return found;
    };
    s_machine->keep_saved = [](const std::string &name, const uint8_t *bytes) {
        s_known[name] = std::string(reinterpret_cast<const char *>(bytes), Machine::SAVED);
        return keep_saved(name, bytes);
    };
    s_machine->seen = [](uint8_t *buttons) {
        if (!s_recording) return;
        follow_play();
        s_play.see(s_machine->core(), buttons);
        if (s_play.end >= s_play_written + 600) write_play();
    };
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
    // RetroArch stores the values as written here, so changing one resets that option for everybody who set it.
    static retro_core_option_definition options[] = {
        {"yap8c_buttons", "O and X buttons", "Which buttons of the controller are PICO-8's O and X.",
            {{"O on A, X on B", nullptr}, {"O on B, X on A", nullptr}}, "O on A, X on B"},
        {"yap8c_cpu", "CPU speed", "Accurate slows games down where PICO-8 does, and some are tuned around that. 2x and 4x give smoother play, but a few games then behave differently.",
            {{"Accurate", nullptr}, {"2x (less slowdown)", nullptr}, {"4x (almost no slowdown)", nullptr}}, "Accurate"},
        {"yap8c_spread", "Spread out heavy frames (for slow devices)", "Turn this on if the sound crackles or the picture stutters in demanding games. Fast devices don't need it.",
            {{"Off", nullptr}, {"On", nullptr}}, s_spread_default ? "On" : "Off"},
        {nullptr, nullptr, nullptr, {{nullptr, nullptr}}, nullptr},
    };
    unsigned version = 0;
    if (env(RETRO_ENVIRONMENT_GET_CORE_OPTIONS_VERSION, &version) && version >= 1) {
        env(RETRO_ENVIRONMENT_SET_CORE_OPTIONS, options);
        return;
    }
    // Older frontends take "name; default|another" and show no explanations.
    static std::string lines[3];
    static retro_variable plain[4];
    for (size_t i = 0; i < 3; ++i) {
        lines[i] = std::string(options[i].desc) + "; " + options[i].default_value;
        for (const retro_core_option_value *v = options[i].values; v->value; ++v)
            if (std::strcmp(v->value, options[i].default_value)) lines[i] += std::string("|") + v->value;
        plain[i] = {options[i].key, lines[i].c_str()};
    }
    env(RETRO_ENVIRONMENT_SET_VARIABLES, plain);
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
    if (s_machine) { s_machine->store_now(); write_play(); }
    s_machine.reset();
}

void retro_get_system_info(retro_system_info *i)
{
    std::memset(i, 0, sizeof *i);
    i->library_name = YAP8C_NAME;
    // States and netplay need the same machine on both sides. RetroArch compares this and tells the players.
    static char version[24];
    std::snprintf(version, sizeof version, "0.2 %08x", unsigned(Box::build()));
    i->library_version = version;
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
    choose_rate();
    i->timing.sample_rate = s_rate;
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
    uint64_t quirks = RETRO_SERIALIZATION_QUIRK_CORE_VARIABLE_SIZE;
    s_env(RETRO_ENVIRONMENT_SET_SERIALIZATION_QUIRKS, &quirks);

    s_paced = !s_env(RETRO_ENVIRONMENT_SET_AUDIO_BUFFER_STATUS_CALLBACK, nullptr);
    s_pace = {}; s_left = 0;
    const std::string path = game->path;
    const size_t slash = path.find_last_of("/\\");
    const std::string folder = slash == std::string::npos ? "" : path.substr(0, slash + 1);
    const ReadFile read = [folder](const std::string &name, std::string &out) { return read_beside(folder, name, out); };
    std::string data;
    if (!read(path.substr(folder.size()), data)) { show("Cannot open " + path); return false; }
    s_machine = std::make_unique<Box>();
    s_machine->read = read;
    s_machine->seed = uint32_t(std::time(nullptr));
    set_up_saves(folder, path.substr(folder.size()));
    set_up_recording();
    s_state_size = 0;
    if (!s_machine->open(path.substr(folder.size()), data)) { show(s_machine->error); s_machine.reset(); return false; }
    read_options();
    return true;
}

void retro_unload_game()
{
    if (s_machine) { s_machine->store_now(); write_play(); }
    s_machine.reset();
}

void retro_reset()
{
    if (!s_machine) return;
    if (s_guest) s_machine->forget_saves();
    s_machine->reset();
    if (!s_online) s_guest = false; // the host's reset reaches the guest too
}

void retro_run()
{
    if (!s_machine) return;
    if (s_paced) s_pace.begin(now_ms());
    Box::Seen &c = s_machine->core();
    bool changed = false;
    if (s_env(RETRO_ENVIRONMENT_GET_VARIABLE_UPDATE, &changed) && changed) read_options();
    // Both players' games have to go the same way, so online the options are those in the state, which are the host's.
    if (s_online) --s_online;
    s_machine->own_clock = !s_online;
    if (!s_online) {
        if (c.boost != s_boost) s_machine->set_boost(s_boost); // a loaded state may carry another speed
        s_machine->set_spread(s_spread);
        c.swapped = s_swap;
    }

    int shown = 0;
    if (s_env(RETRO_ENVIRONMENT_GET_AUDIO_VIDEO_ENABLE, &shown) && shown & 8) s_copy = true; // only the second instance never has sound
    look_for_host(true, false);

    s_poll();
    // PICO-8's button order
    const unsigned order[7] = {RETRO_DEVICE_ID_JOYPAD_LEFT, RETRO_DEVICE_ID_JOYPAD_RIGHT, RETRO_DEVICE_ID_JOYPAD_UP,
        RETRO_DEVICE_ID_JOYPAD_DOWN, unsigned(c.swapped ? RETRO_DEVICE_ID_JOYPAD_B : RETRO_DEVICE_ID_JOYPAD_A), unsigned(c.swapped ? RETRO_DEVICE_ID_JOYPAD_A : RETRO_DEVICE_ID_JOYPAD_B), RETRO_DEVICE_ID_JOYPAD_START};
    for (int p = 0; p < 8; ++p) {
        uint8_t bits = 0;
        const int mask = s_masks ? s_input(p, RETRO_DEVICE_JOYPAD, 0, RETRO_DEVICE_ID_JOYPAD_MASK) : 0;
        for (int b = 0; b < 7; ++b)
            if (s_masks ? mask >> order[b] & 1 : s_input(p, RETRO_DEVICE_JOYPAD, 0, order[b])) bits |= 1 << b;
        s_machine->press(p, bits);
    }
    if (s_online) { std::memset(c.keys, 0, sizeof c.keys); s_typed_count = 0; } // the other player wouldn't get them
    else std::memcpy(c.keys, s_keys, sizeof c.keys);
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

    // The end of the last frame's sound. From the machine, as run-ahead and netplay go back in time
    constexpr size_t MOST = sizeof c.heard / sizeof *c.heard;
    constexpr size_t BEFORE = Resampler::BEFORE;
    int16_t sound[BEFORE + MOST] = {};
    if (c.heard_count >= BEFORE && c.heard_count <= MOST) std::memcpy(sound, c.heard + c.heard_count - BEFORE, BEFORE * sizeof *sound);
    s_machine->tick();
    if (!s_machine->output.empty()) { say(RETRO_LOG_INFO, s_machine->output.c_str()); s_machine->output.clear(); }
    if (!s_machine->error.empty()) { say(RETRO_LOG_ERROR, s_machine->error.c_str()); s_machine->error.clear(); }
    if (s_machine->restarted) { s_machine->restarted = false; show("The game or a save state did something impossible, so the game was started again"); }
    s_video(s_machine->picture(), 128, 128, 128 * 2);
    static const Resampler resampler;
    int16_t both[Resampler::most(MOST) * 2];
    const size_t count = std::min<size_t>(c.heard_count, MOST);
    std::memcpy(sound + BEFORE, c.heard, count * sizeof *sound);
    const size_t points = resampler.run(sound, count, s_paced ? s_rate * s_pace.stretch() : s_rate, s_left, both);
    if (s_paced && s_pace.fill) { static const int16_t silence[48000 / 60 * 2] = {}; for (int i = 0; i < Pace::QUIET; ++i) s_audio(silence, size_t(s_rate / 60)); }
    const double before = s_paced ? now_ms() : 0;
    s_audio(both, points);
    if (s_paced) s_pace.sent(now_ms() - before);
    if (c.quit) { // "Quit" in a game's own menu. Not online, where this moment may still be taken back: there the game stops
        c.quit = 0;
        if (s_machine->own_clock) s_env(RETRO_ENVIRONMENT_SHUTDOWN, nullptr);
    }
}

// Carts use more memory as they run, but rewind and run-ahead ask for the size once.
// So the size has room to grow, and never shrinks while a game is loaded.
size_t retro_serialize_size()
{
    if (!s_machine) return 0;
    const size_t mb = 1 << 20, now = s_machine->state_size(), max = Box::state_size_max();
    if (now > s_state_size) s_state_size = std::min(std::max(2 * mb, (now + mb / 2 + mb - 1) / mb * mb), max);
    return s_state_size;
}

bool retro_serialize(void *out, size_t size)
{
    if (!s_machine) return false;
    look_for_host(true, true);
    const size_t n = s_machine->save(out, size, proof());
    if (!n) return false;
    std::memset(static_cast<char *>(out) + n, 0, size - n);
    return true;
}

bool retro_unserialize(const void *in, size_t size)
{
    if (!s_machine) return false;
    if (s_machine->restore(in, size, proof())) {
        look_for_host(false, true); // after restore(), which writes our own progress first
        return true;
    }
    show(Box::other_version(in, size) ? "This save state is from another version of yap8c and can't be loaded" : "This save state is damaged and can't be loaded");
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
    return id == RETRO_MEMORY_SYSTEM_RAM ? RAM_SIZE : 0;
}

} // extern "C"
