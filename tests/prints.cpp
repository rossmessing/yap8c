// yap8c - Copyright (C) 2026 yap8c contributors. GPL-3.0-or-later.
// prints LIST CART...: plays carts in the box and compares what they do with the numbers in LIST: one for all pictures, one for the
// sound, one for the text they print, and how many frames they showed. The numbers are what yap8c itself did when they were written
// down, not PICO-8's: a difference says that something has changed, not that it's wrong. With NEW=1 it writes the list.
#include "../src/box/box.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>
#include <map>
#include <memory>
#include <sstream>
using namespace yap8c;

static bool slurp(const std::string &p, std::string &out)
{
    std::ifstream f(p, std::ios::binary);
    if (!f) return false;
    out.assign(std::istreambuf_iterator<char>(f), {});
    return true;
}
struct Print { uint64_t v = 14695981039346656037ull; void add(uint32_t x) { v = (v ^ x) * 1099511628211ull; } };

// The buttons at a tick: from NAME.keys beside the cart (START-END:KEY,... in seconds), or a fixed pattern.
static const char PAD[] = "<>^Vzx";
static uint8_t buttons(const std::string &keys, int i)
{
    if (keys.empty()) return uint8_t((i / 20 % 3 == 1 ? 16 << (i / 60 % 2) : 0) | (i / 45 % 5 < 4 ? 1 << (i / 45 % 5) : 0));
    uint8_t down = 0;
    double from, to; char key; int n = 0;
    for (const char *k = keys.c_str(); std::sscanf(k, "%lf-%lf:%c%n", &from, &to, &key, &n) == 3; k += n + (k[n] == ','))
        if (const char *at = std::strchr(PAD, key)) if (i >= from * 60 && i < to * 60) down |= uint8_t(1 << (at - PAD));
    return down;
}

int main(int argc, char **argv)
{
    if (argc < 3) return 2;
    const bool write = std::getenv("NEW");
    std::map<std::string, std::string> want;
    std::string text, line;
    slurp(argv[1], text);
    for (std::istringstream in(text); std::getline(in, line); ) if (line.size() && line[0] != '#') want[line.substr(0, line.find(' '))] = line.substr(line.find(' ') + 1, line.find('\r') - line.find(' ') - 1);
    std::ostringstream out;
    int wrong = 0;
    for (int a = 2; a < argc; ++a) {
        const std::string path = argv[a], folder = path.substr(0, path.find_last_of("/\\") + 1), name = path.substr(folder.size());
        std::string data, keys;
        auto box = std::make_unique<Box>();
        box->read = [&](const std::string &n, std::string &to) { return slurp(folder + n, to); };
        box->seed = 1;
        box->own_clock = false; // the time comes from the ticks
        if (!slurp(path, data)) { std::printf("%s: can't be read\n", name.c_str()); return 1; }
        slurp(path.substr(0, path.size() - 3) + ".keys", keys);
        box->open(name, data);
        Print picture, sound, said;
        for (int i = 0; i < (keys.empty() ? 1200 : 5700); ++i) {
            box->press(0, buttons(keys, i));
            box->tick();
            for (int k = 0; k < 128 * 128; k += 2) picture.add(box->picture()[k] | uint32_t(box->picture()[k + 1]) << 16);
            for (uint32_t k = 0; k < box->core().heard_count; ++k) sound.add(uint16_t(box->core().heard[k]));
            for (char c : box->output + box->error) said.add(uint8_t(c));
            box->output.clear(); box->error.clear();
        }
        char got[100];
        std::snprintf(got, sizeof got, "%016llx %016llx %016llx %u", (unsigned long long)picture.v, (unsigned long long)sound.v, (unsigned long long)said.v, unsigned(box->core().frames));
        out << name << ' ' << got << '\n';
        if (write || want[name] == got) continue;
        ++wrong;
        std::istringstream x(got), y(want[name]);
        std::string p, q, what;
        for (const char *part : {" pictures", " sound", " printed text", " number of frames"}) { q.clear(); x >> p; y >> q; if (p != q) what += part; }
        std::printf("%s: %s\n", name.c_str(), want.count(name) ? ("not as before:" + what).c_str() : "not in the list");
    }
    if (write) std::ofstream(argv[1], std::ios::binary) << "# What yap8c does in each cart, see tests/prints.cpp: pictures, sound, printed text, frames. tools/prints.sh writes this.\n" << out.str();
    else if (wrong) std::printf("%d of %d changed. If PICO-8 does the same (see docs/development.md), write them down with tools/prints.sh\n", wrong, argc - 2);
    else std::printf("%d carts as before\n", argc - 2);
    return wrong != 0;
}
