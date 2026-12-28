// yap8c - Copyright (C) 2026 yap8c contributors. GPL-3.0-or-later.
// Do two players' states stay the same, byte by byte? RetroArch counts any difference as a game that went another way, and sends
// everything again. One process plays each cart with random buttons, and leaves a state and the sums of later ones. The other plays
// something else first, loads that state, and has to get the same sums. tools/check_twins.sh runs both.
// twin host|guest FOLDER CART...    With TICK=n both leave their state of that tick as FOLDER/NAME.host and NAME.guest.
#include "cart.h"
#include "files.h"
#include "machine.h"
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <memory>
#include <string>
using namespace yap8c;

static const int JOIN = 300, END = 1500, EVERY = 100;

int main(int argc, char **argv)
{
    if (argc < 4) return 2;
    const bool host = argv[1][0] == 'h';
    const int look = std::getenv("TICK") ? std::atoi(std::getenv("TICK")) : -1;
    int same = 0, bad = 0;
    for (int i = 3; i < argc; ++i) {
        const std::string path = argv[i], folder = path.substr(0, path.rfind('/') + 1), name = path.substr(folder.size()), file = std::string(argv[2]) + "/" + name;
        std::string data, why;
        Cart cart;
        auto m = std::make_unique<Machine>();
        m->read = [&](const std::string &f, std::string &out) { return read_beside(folder, f, out); };
        if (read_file(path, data, 1 << 26) != Read::OK || !parse_cart(data, name, m->read, cart, why)) { std::printf("%s: %s\n", name.c_str(), why.c_str()); ++bad; continue; }
        m->seed = 7;
        m->load(cart);
        m->own_clock = false;
        auto play = [&](int t) {
            uint32_t r = uint32_t(t / 5 + 99) * 2654435761u;
            r ^= r >> 15;
            m->press(0, (r >> 24) & (r >> 16) & 0x3f);
            m->press(1, (r >> 8) & r & 0x3f);
            m->tick();
        };
        auto state = [&] { std::string s(m->state_size(), 0); m->save(&s[0], s.size(), true); return s; };
        int t = 0;
        if (host) for (; t < JOIN; ++t) play(t);
        else for (; t < 150; ++t) play(3 * t);
        std::fstream sums(file + ".sums", host ? std::ios::out : std::ios::in);
        if (host) std::ofstream(file + ".state", std::ios::binary) << state();
        else if (read_file(file + ".state", data, 1 << 26) != Read::OK || !m->restore(data.data(), data.size())) { std::printf("%s: can't load the state\n", name.c_str()); ++bad; continue; }
        for (t = JOIN; t < END; ++t) {
            if (t == look) std::ofstream(file + (host ? ".host" : ".guest"), std::ios::binary) << state();
            if (t % EVERY == 0) {
                uint64_t sum = 14695981039346656037ull, theirs = 0;
                for (char c : state()) sum = (sum ^ uint8_t(c)) * 1099511628211ull;
                if (host) sums << sum << "\n";
                else if (!(sums >> theirs) || theirs != sum) { std::printf("%s: not the same at tick %d\n", name.c_str(), t); ++bad; break; }
                else ++same;
            }
            play(t);
        }
    }
    if (!host) std::printf("%d states the same, %d carts not\n", same, bad);
    return bad > 0;
}
