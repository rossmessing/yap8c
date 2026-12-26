// yap8c - Copyright (C) 2026 yap8c contributors. GPL-3.0-or-later.
// hash TICKS CART...: plays carts with fixed random numbers and scripted buttons, and prints one number
// for all pictures and one for all sound. They must be the same on every kind of computer.
#include "machine.h"
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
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
template<class T> static void mix(uint64_t &h, const T *p, size_t n) { for (size_t i = 0; i < n; ++i) h = (h ^ uint16_t(p[i])) * 1099511628211ull; }
int main(int argc, char **argv)
{
    for (int a = 2; a < argc; ++a) {
        const std::string path = argv[a], dir = path.substr(0, path.rfind('/') + 1), name = path.substr(dir.size());
        std::string data, error;
        Cart cart;
        auto read = [&](const std::string &n, std::string &o) { return slurp(dir + n, o); };
        auto m = std::make_unique<Machine>();
        m->read = read;
        uint64_t seen = 14695981039346656037ull, heard = seen;
        if (!slurp(path, data) || !parse_cart(data, name, read, cart, error) || !m->load(cart)) { std::printf("can't load | %s\n", name.c_str()); continue; }
        std::vector<uint16_t> picture(128 * 128);
        for (int i = 0; i < std::atoi(argv[1]); ++i) {
            m->press(0, uint8_t((i / 20 % 3 == 1 ? 16 << (i / 60 % 2) : 0) | (i / 45 % 5 < 4 ? 1 << (i / 45 % 5) : 0)));
            m->tick();
            m->video(picture.data(), 128);
            mix(seen, picture.data(), picture.size());
            mix(heard, m->core().heard, m->core().heard_count);
        }
        std::printf("%016llx %016llx | %s\n", (unsigned long long)seen, (unsigned long long)heard, name.c_str());
    }
}
