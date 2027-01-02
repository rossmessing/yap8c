// yap8c - Copyright (C) 2026 yap8c contributors. GPL-3.0-or-later.
// spread TICKS CART...: plays each cart with heavy frames done at once and spread out. Every frame must
// show the same picture, and none may come earlier, or later than its budget allows.
// Some differ because an update sees newer buttons; with IDLE=1 none are pressed.
#include "machine.h"
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <map>
#include <memory>
#include <vector>
using namespace yap8c;
static bool slurp(const std::string &p, std::string &o)
{
    std::ifstream f(p, std::ios::binary);
    if (!f) return false;
    o.assign(std::istreambuf_iterator<char>(f), {});
    return true;
}
struct Seen { int tick; uint64_t picture; };
int main(int argc, char **argv)
{
    int bad = 0;
    for (int a = 2; a < argc; ++a) {
        const std::string path = argv[a], dir = path.substr(0, path.rfind('/') + 1), name = path.substr(dir.size());
        std::string data, error;
        Cart cart;
        auto read = [&](const std::string &n, std::string &o) { return slurp(dir + n, o); };
        if (!slurp(path, data) || !parse_cart(data, name, read, cart, error)) continue;
        std::vector<Seen> all[2];
        for (int way = 0; way < 2; ++way) {
            auto m = std::make_unique<Machine>();
            m->read = read;
            m->set_spread(way);
            if (!m->load(cart)) break;
            std::vector<uint16_t> p(128 * 128);
            uint32_t last = 0;
            for (int i = 0; i < std::atoi(argv[1]); ++i) {
                if (!std::getenv("IDLE")) m->press(0, uint8_t((i / 20 % 3 == 1 ? 16 << (i / 60 % 2) : 0) | (i / 45 % 5 < 4 ? 1 << (i / 45 % 5) : 0)));
                m->tick();
                if (m->core().frames == last || m->core().unshown) continue; // done, but not shown yet
                last = m->core().frames;
                m->video(p.data(), 128);
                uint64_t h = 14695981039346656037ull;
                for (uint16_t q : p) h = (h ^ q) * 1099511628211ull;
                all[way].push_back({i, h});
            }
        }
        const size_t n = std::min(all[0].size(), all[1].size());
        std::map<int, int> later;
        size_t wrong = n;
        for (size_t i = 0; i < n; ++i) {
            ++later[all[1][i].tick - all[0][i].tick];
            if (wrong == n && all[0][i].picture != all[1][i].picture) wrong = i;
        }
        const bool ok = wrong == n && all[0].size() - n < 3 && all[1].size() - n < 3 && (later.empty() || (later.begin()->first >= 0 && later.rbegin()->first < 4));
        bad += !ok;
        std::printf("%s %zu frames, later by", ok ? "same" : "DIFFERENT", n);
        for (auto &x : later) std::printf(" %d:%d", x.first, x.second);
        if (wrong < n) std::printf(" first wrong %zu", wrong);
        std::printf(" | %s\n", name.c_str());
    }
    return bad != 0;
}
