// yap8c - Copyright (C) 2026 yap8c contributors. GPL-3.0-or-later.
// yap8c_run cart [ticks] [picture.ppm] : run and print what the cart printed.
// yap8c_run --text cart > cart.p8 : convert, for comparing with PICO-8.
#include "machine.h"
#include "charset.h"
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <memory>
#include <sstream>
using namespace yap8c;

static bool slurp(const std::string &p, std::string &out)
{
    std::ifstream f(p, std::ios::binary);
    if (!f) return false;
    std::stringstream ss;
    ss << f.rdbuf();
    out = ss.str();
    return true;
}

static void hex(const uint8_t *p, int n, bool swap)
{
    for (int i = 0; i < n; ++i) std::printf("%02x", swap ? (p[i] << 4 | p[i] >> 4) & 255 : p[i]);
    std::puts("");
}

int main(int argc, char **argv)
{
    const bool text = argc > 2 && !std::strcmp(argv[1], "--text");
    if (text) { ++argv; --argc; }
    if (argc < 2) return 2;
    const std::string path = argv[1], folder = path.substr(0, path.rfind('/') == std::string::npos ? 0 : path.rfind('/') + 1);
    std::string data, error;
    Cart cart;
    auto read = [&](const std::string &name, std::string &out) { return read_beside(folder, name, out); };
    if (!slurp(path, data) || !parse_cart(data, path.substr(folder.size()), read, cart, error)) {
        std::fprintf(stderr, "load: %s\n", error.c_str());
        return 1;
    }
    if (text) {
        std::printf("pico-8 cartridge // http://www.pico-8.com\nversion 42\n__lua__\n");
        for (char ch : cart.code) { const uint8_t c = uint8_t(ch); if (UTF8[c][0] && c != 9 && c != 10 && c != 13) std::fputs(UTF8[c], stdout); else std::putchar(ch); }
        std::puts("\n__gfx__"); for (int i = 0; i < 128; ++i) hex(cart.rom + i * 64, 64, true);
        std::puts("__gff__"); for (int i = 0; i < 2; ++i) hex(cart.rom + 0x3000 + i * 128, 128, false);
        std::puts("__map__"); for (int i = 0; i < 32; ++i) hex(cart.rom + 0x2000 + i * 128, 128, false);
        std::puts("__sfx__");
        for (int i = 0; i < 64; ++i) {
            const uint8_t *s = cart.rom + 0x3200 + i * 68;
            for (int k = 64; k < 68; ++k) std::printf("%02x", s[k]);
            for (int k = 0; k < 32; ++k) { const int n = s[k * 2] | s[k * 2 + 1] << 8; std::printf("%02x%x%x%x", n & 63, (n >> 6 & 7) | n >> 15 << 3, n >> 9 & 7, n >> 12 & 7); }
            std::puts("");
        }
        std::puts("__music__");
        for (int i = 0; i < 64; ++i) {
            const uint8_t *s = cart.rom + 0x3100 + i * 4;
            std::printf("%02x %02x%02x%02x%02x\n", s[0] >> 7 | s[1] >> 7 << 1 | s[2] >> 7 << 2 | s[3] >> 7 << 3, s[0] & 127, s[1] & 127, s[2] & 127, s[3] & 127);
        }
        return 0;
    }
    auto m = std::make_unique<Machine>();
    m->read = read;
    if (!m->load(cart)) { std::fprintf(stderr, "error: %s\n", m->error.c_str()); return 1; }
    const int ticks = argc > 2 ? std::atoi(argv[2]) : 600;
    double worst = 0, total = 0;
    std::FILE *sound = std::getenv("SOUND") ? std::fopen(std::getenv("SOUND"), "wb") : nullptr; // 22050 Hz, 16 bits
    for (int i = 0; i < ticks && !m->core().finished; ++i) {
        const auto t0 = std::chrono::steady_clock::now();
        // With MASH=tick set, buttons are pressed in a fixed pattern from then on, to get past title screens.
        if (const char *k = std::getenv("KEYS")) { // as WATCH_KEYS in sdl_watch.c: START-END:KEY,...
            double from, to; char key; int n = 0; uint8_t down = 0;
            std::memset(m->core().keys, 0, sizeof m->core().keys);
            static bool shift; shift = false;
            for (; std::sscanf(k, "%lf-%lf:%c%n", &from, &to, &key, &n) == 3; k += n + (k[n] == ','))
                if (i >= from * 60 && i < to * 60) {
                    static const char *const pad = "<>^Vzx", *const special = "REBT D";
                    static const int codes[] = {40, 41, 42, 43, 44, 76}, arrows[] = {80, 79, 82, 81};
                    int code = key == 'S' ? 225 : key == '0' ? 39 : key >= '1' && key <= '9' ? key - '1' + 30 : key - 'a' + 4;
                    if (const char *at = std::strchr(pad, key)) { down |= uint8_t(1 << (at - pad)); if (at - pad < 4) code = arrows[at - pad]; }
                    if (const char *at = std::strchr(special, key)) code = codes[at - special];
                    shift |= key == 'S';
                    m->core().keys[code >> 3] |= uint8_t(1 << (code & 7));
                    if (i - 1 < from * 60) {
                        if (key == 'R' || key == 'B' || key == 'T') m->type(key == 'R' ? 13 : key == 'B' ? 8 : 9);
                        else if (key == ' ' || (key >= '0' && key <= '9')) m->type(key);
                        else if (key >= 'a' && key <= 'z') m->type(shift ? key - 32 : key);
                    }
                }
            m->press(0, down);
        }
        if (std::getenv("MASH") && i >= std::atoi(std::getenv("MASH"))) m->press(0, uint8_t((i / 20 % 3 == 1 ? 16 << (i / 60 % 2) : 0) | (i / 45 % 5 < 4 ? 1 << (i / 45 % 5) : 0)));
        m->tick();
        const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
        total += ms;
        if (sound) std::fwrite(m->core().heard, 2, m->core().heard_count, sound);
        if (ms > worst) worst = ms;
        std::fwrite(m->output.data(), 1, m->output.size(), stdout);
        m->output.clear();
    }
    if (argc > 3) {
        std::vector<uint16_t> px(128 * 128);
        m->video(px.data(), 128);
        std::ofstream f(argv[3], std::ios::binary);
        f << "P6 128 128 255\n";
        for (uint16_t p : px) { const char c[3] = {char(p >> 11 << 3), char((p >> 5 & 63) << 2), char((p & 31) << 3)}; f.write(c, 3); }
    }
    const Core &c = m->core();
    std::fprintf(stderr, "%s ticks %u frames %u dropped %u finished %u heap %u mean %.2fms worst %.2fms\n", c.name, c.ticks, c.frames,
                 c.dropped, c.finished, c.arena.high, total / (c.ticks ? c.ticks : 1), worst);
    if (!m->error.empty()) { std::fprintf(stderr, "error: %s\n", m->error.c_str()); return 1; }
    return 0;
}
