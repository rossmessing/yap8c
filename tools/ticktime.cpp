// yap8c - Copyright (C) 2026 yap8c contributors. GPL-3.0-or-later.
// ticktime TICKS CART[?PARAM]...: how long ticks take on this computer, with scripted buttons.
#include "machine.h"
#include <algorithm>
#include <chrono>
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
int main(int argc, char **argv)
{
    for (int a = 2; a < argc; ++a) {
        std::string path = argv[a], param, data, error;
        const size_t q = path.find('?');
        if (q != std::string::npos) { param = path.substr(q + 1); path.resize(q); }
        const std::string dir = path.substr(0, path.rfind('/') + 1), name = path.substr(dir.size());
        Cart cart;
        auto read = [&](const std::string &n, std::string &o) { return slurp(dir + n, o); };
        auto m = std::make_unique<Machine>();
        m->read = read;
        if (!slurp(path, data) || !parse_cart(data, name, read, cart, error) || !m->load(cart, param)) continue;
        std::vector<double> ms;
        double sum = 0;
        for (int i = 0; i < std::atoi(argv[1]); ++i) {
            m->press(0, uint8_t((i / 20 % 3 == 1 ? 16 << (i / 60 % 2) : 0) | (i / 45 % 5 < 4 ? 1 << (i / 45 % 5) : 0)));
            const auto from = std::chrono::steady_clock::now();
            m->tick();
            ms.push_back(std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - from).count());
            sum += ms.back();
        }
        std::sort(ms.begin(), ms.end());
        const size_t n = ms.size(), late = size_t(ms.end() - std::upper_bound(ms.begin(), ms.end(), 16.6));
        std::printf("mean %6.2f  99%% %6.2f  99.9%% %6.2f  worst %6.2f  late %4zu | %s %s\n", sum / double(n), ms[n * 99 / 100], ms[n * 999 / 1000], ms[n - 1], late, name.c_str(), m->error.c_str());
    }
}
