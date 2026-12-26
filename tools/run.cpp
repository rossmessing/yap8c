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
    auto read = [&](const std::string &name, std::string &out) { return slurp(folder + name, out); };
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
