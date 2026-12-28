// yap8c - Copyright (C) 2026 yap8c contributors. GPL-3.0-or-later.
// yap8c_boxed cart [ticks] [WRECKS [SEED]]
// Plays a cart with buttons mashed in the plain machine and in the box at once: pictures, sound and memory have to be the same.
// From time to time the box saves, plays on, and loads. With WRECKS it then loads that many damaged states and plays each for a
// while. FAST=1: without the box's checks until then. The box may start the cart again, but this program has to survive.
#include "../src/box/box.h"
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <memory>
#include <random>
#include <sstream>
using namespace yap8c;
using Clock = std::chrono::steady_clock;

static uint8_t mash(int i) { return uint8_t((i / 20 % 3 == 1 ? 16 << (i / 60 % 2) : 0) | (i / 45 % 5 < 4 ? 1 << (i / 45 % 5) : 0)); }
static double since(Clock::time_point t) { return std::chrono::duration<double, std::milli>(Clock::now() - t).count(); }

int main(int argc, char **argv)
{
    if (argc < 2) return 2;
    const std::string path = argv[1], folder = path.substr(0, path.rfind('/') == std::string::npos ? 0 : path.rfind('/') + 1), name = path.substr(folder.size());
    const int ticks = argc > 2 ? std::atoi(argv[2]) : 600, wrecks = argc > 3 ? std::atoi(argv[3]) : 0;
    const ReadFile read = [&](const std::string &n, std::string &out) { return read_beside(folder, n, out); };
    std::string data, error;
    Cart cart;
    auto plain = std::make_unique<Machine>();
    auto box = std::make_unique<Box>();
    std::map<std::string, std::string> saved;
    auto find = [&](const std::string &n, uint8_t *b) { const auto at = saved.find(n); if (at == saved.end()) return Box::Found::NO; std::memcpy(b, at->second.data(), Box::SAVED); return Box::Found::YES; };
    box->find_saved = find;
    box->keep_saved = [&](const std::string &n, const uint8_t *b) { saved[n].assign(reinterpret_cast<const char *>(b), Box::SAVED); return true; };
    plain->read = box->read = read;
    box->careful = !std::getenv("FAST"); // else without checks, until the damaged states
    box->secret = [](uint8_t *bytes) { std::memset(bytes, 1, Stamp::SECRET); return true; };
    plain->seed = box->seed = 1;
    plain->own_clock = box->own_clock = false;
    if (!read(name, data)) { std::printf("%s: can't be read\n", name.c_str()); return 1; }
    const bool good = parse_cart(data, name, read, cart, error);
    if (box->open(name, data) != good || (!good && box->error != error)) { std::printf("%s: box says '%s', plain '%s'\n", name.c_str(), box->error.c_str(), error.c_str()); return 1; }
    if (!good) { std::printf("%s: %s\n", name.c_str(), error.c_str()); return 0; }
    plain->load(cart);
    if (std::getenv("SPREAD")) { plain->set_spread(true); box->set_spread(true); } // as builds for handhelds do

    double t[2] = {}, worst[2] = {}, state = 0;
    std::vector<uint16_t> picture(128 * 128);
    std::vector<char> kept;
    size_t states = 0, size = 0;
    for (int i = 0; i < ticks; ++i) {
        for (int p = 0; p < 2; ++p) {
            const auto from = Clock::now();
            if (p) { box->press(0, mash(i)); box->tick(); }
            else { plain->press(0, mash(i)); plain->tick(); plain->video(picture.data(), 128); }
            const double ms = since(from);
            t[p] += ms;
            if (ms > worst[p]) worst[p] = ms;
        }
        const Core &a = plain->core();
        const Box::Seen &b = box->core();
        const char *what = box->restarted ? "the box broke" : std::memcmp(picture.data(), box->picture(), 32768) ? "picture" :
            a.heard_count != b.heard_count || std::memcmp(a.heard, b.heard, a.heard_count * 2) ? "sound" :
            std::memcmp(a.ram, b.ram, RAM_SIZE) ? "memory" : plain->output != box->output ? "printh" : plain->error != box->error ? "error" : nullptr;
        if (what) { std::printf("%s: %s differs at tick %d %s\n", name.c_str(), what, i, box->error.c_str()); return 1; }
        plain->output.clear(); box->output.clear(); plain->error.clear(); box->error.clear();
        if (i % 97 == 50) { // save, go another way, come back
            kept.resize(box->state_size());
            const auto from = Clock::now();
            size = box->save(kept.data(), kept.size());
            state += since(from);
            for (int k = 0; k < 7; ++k) { box->press(0, uint8_t(k)); box->tick(); }
            const auto to = Clock::now();
            if (!size || !box->restore(kept.data(), size)) { std::printf("%s: state not taken at tick %d\n", name.c_str(), i); return 1; }
            state += since(to);
            ++states;
            box->output.clear(); box->error.clear();
        }
    }
    std::printf("%s: same, plain %.3f %.2f box %.3f %.2f ms, state %.3f ms %zu KB (plain %zu)\n", name.c_str(), t[0] / ticks, worst[0], t[1] / ticks, worst[1],
                states ? state / double(states) : 0, size >> 10, plain->state_size() >> 10);
    if (box->checked() != box->careful) { std::printf("%s: its own states aren't recognised\n", name.c_str()); return 1; }
    if (!wrecks || kept.empty()) return 0;

    std::mt19937 r(argc > 4 ? unsigned(std::atoi(argv[4])) : 1);
    int refused = 0, broke = 0, went = 0;
    double longest = 0;
    for (int n = 0; n < wrecks; ++n) {
        std::vector<char> bad(kept.begin(), kept.begin() + long(size));
        const size_t head = 24 + 8; // leaves what is checked first, or most would be refused
        for (int k = 1 << r() % 12; k--; ) {
            const size_t at = head + r() % (n % 3 ? size - head : sizeof(Core)) & ~size_t(3);
            uint32_t v;
            std::memcpy(&v, &bad[at], 4);
            const uint32_t with[6] = {uint32_t(r()), v + 4, v - 4, 0, v ^ 1u << r() % 32, 0x7ffffff0u};
            v = with[r() % 6];
            std::memcpy(&bad[at], &v, 4);
        }
        if (!box->restore(bad.data(), bad.size())) ++refused;
        else {
            if (!box->checked()) { std::printf("%s: a damaged state is taken for a good one\n", name.c_str()); return 1; }
            for (int i = 0; i < 60 && !box->restarted; ++i) {
                const auto from = Clock::now();
                box->press(0, mash(i));
                box->tick();
                longest = std::max(longest, since(from));
            }
            ++(box->restarted ? broke : went);
            if (!box->restarted && r() % 4 == 0) box->reset();
        }
        box->restarted = false;
        box->output.clear(); box->error.clear();
        if (n % 5 == 4) { // as good as new?
            if (!box->open(name, data)) { std::printf("%s: doesn't start any more\n", name.c_str()); return 1; }
        }
    }
    std::printf("  wrecks: %d refused, %d started again, %d went on, longest %.0f ms\n", refused, broke, went, longest);
    return 0;
}
