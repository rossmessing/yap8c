// yap8c - Copyright (C) 2026 yap8c contributors. GPL-3.0-or-later.
// yap8c_fuzz SEED COUNT [FOLDER]: runs COUNT made-up carts that call everything with odd arguments, or, with a folder of carts,
// reads damaged copies of those. Best built with -fsanitize=address,undefined; see check_fuzz.sh. Prints what takes too long.
// "yap8c_fuzz SEED 0" prints the made-up cart of that seed.
#include "arena.h"
#include "files.h"
#include "machine.h"
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <memory>
#include <random>
#include <string>
#include <vector>
using namespace yap8c;

static std::mt19937 s_random;
static int pick(int n) { return int(s_random() % uint32_t(n)); }

static const char *const CALLS[] = {
    "cls", "pset", "pget", "line", "rect", "rectfill", "oval", "ovalfill", "rrect", "rrectfill", "circ", "circfill", "spr", "sspr", "map",
    "tline", "mget", "mset", "sget", "sset", "fget", "fset", "camera", "clip", "color", "cursor", "fillp", "pal", "palt", "print", "printh",
    "btn", "btnp", "reload", "cstore", "cartdata", "dget", "dset", "menuitem", "time", "stat", "flip", "sfx", "music", "serial", "trace",
    "extcmd", "reset", "cocreate", "coresume", "yield", "costatus", "add", "del", "deli", "all", "peek", "peek2", "peek4", "poke", "poke2",
    "poke4", "memcpy", "memset", "pack", "unpack", "count", "rnd", "srand", "sub", "max", "min", "mid", "ceil", "flr", "cos", "sin", "atan2",
    "sqrt", "abs", "sgn", "band", "bor", "bxor", "bnot", "shl", "shr", "lshr", "rotl", "rotr", "tostr", "tonum", "chr", "ord", "split",
    "next", "pairs", "ipairs", "inext", "rawget", "rawset", "rawequal", "rawlen", "setmetatable", "getmetatable", "select", "type", "assert"};
static const char *const ARGUMENTS[] = {
    "0", "1", "-1", "2", "7", "8", "15", "16", "31", "32", "63", "64", "127", "128", "129", "255", "256", "-128", "32767", "-32768", "0x7fff.ffff",
    "0x8000", "0.5", "-0.5", "0x0.0001", "0x2000", "0x3000", "0x3200", "0x4300", "0x5600", "0x5f00", "0x5f28", "0x5f54", "0x5f55", "0x5f57", "0x6000", "0x7fff",
    "0x8000", "0xe000", "0xffff", "0x1000", "0x808", "nil", "true", "false", "\"\"", "\"a\"", "\"1\"", "\"abc,2,,3\"", "t", "u", "f", "c", "s", "x", "y",
    "rnd(256)-64", "rnd(65535)", "print", "t[1]", "unpack(u)", "s..s", "#s"};
static const char *const CODES[] = {"\\*", "\\#", "\\-", "\\|", "\\+", "\\^", "\\a", "\\b", "\\t", "\\n", "\\v", "\\f", "\\r", "\\014", "\\015", "\\0",
    "\\^w", "\\^t", "\\^#", "\\^i", "\\^p", "\\^u", "\\^-", "\\^x", "\\^y", "\\^o", "\\^:", "\\^.", "\\^@", "\\^!", "\\^c", "\\^d", "\\^j", "\\^r", "\\^s", "\\^g", "\\^h"};

static std::string text()
{
    std::string s = "\"";
    for (int n = pick(12); n >= 0; --n) {
        if (pick(2)) s += CODES[pick(int(sizeof CODES / sizeof *CODES))];
        else for (int k = pick(6); k >= 0; --k) s += "0123456789abcdefghijklmnopqrstuvwxyz #!,.-"[pick(42)];
    }
    return s + "\"";
}

static std::string call(int depth)
{
    std::string s = std::string(CALLS[pick(int(sizeof CALLS / sizeof *CALLS))]) + "(";
    for (int n = pick(9), i = 0; i < n; ++i) {
        if (i) s += ",";
        if (depth < 2 && !pick(8)) s += call(depth + 1);
        else if (!pick(8)) s += text();
        else s += ARGUMENTS[pick(int(sizeof ARGUMENTS / sizeof *ARGUMENTS))];
    }
    return s + ")";
}

static std::string cart()
{
    // Each call is in a coroutine of its own, so that errors don't end the cart
    std::string s = "t={1,2,3} u={4,\"5\",{}} s=" + text() + " x,y=5,-3 f=function(a) x=a yield(a) y=a end c=cocreate(f)\n"
                    "function go(g) local k=cocreate(g) for i=1,4 do if costatus(k)==\"suspended\" then coresume(k) end end end\n";
    if (!pick(3)) s += "setmetatable(t,{__index=function(q,k) return k end,__len=function() return x end,__eq=function() return y end})\n";
    const char *const where[] = {"", "function _update()\n", "function _draw()\n", "function _update60()\n"};
    for (const char *w : where) {
        if (*w && pick(2)) continue;
        s += w;
        for (int n = pick(25); n >= 0; --n) {
            const char *const to[] = {"", "x=", "y=", "s=", "t=", "u=", "t[x]=", "u[#u+1]=", "c="};
            const char *into = pick(3) ? "" : to[pick(9)];
            s += "go(function() " + std::string(into) + call(0) + " end)\n";
            if (!pick(4)) s += "if(type(s)!=\"string\") s=\"a\"\nif(type(t)!=\"table\") t={3,2}\nif(type(u)!=\"table\") u={}\n";
        }
        if (*w) s += "end\n";
    }
    return s;
}

static void run(const Cart &c, uint32_t seed, double &longest)
{
    static const auto still = [](const std::string &, std::string &) { return false; };
    auto m = std::make_unique<Machine>();
    m->read = still;
    m->seed = seed;
    m->load(c);
    static uint16_t picture[128 * 128];
    for (int i = 0; i < 40; ++i) {
        const auto t0 = std::chrono::steady_clock::now();
        m->press(0, uint8_t(i % 7 ? pick(64) : 64));
        m->type(pick(256));
        m->tick();
        m->video(picture, 128);
        if (i == 20) {
            std::string state(m->state_size(), 0);
            if (m->save(&state[0], state.size()) != state.size() || !m->restore(state.data(), state.size())) { std::printf("seed %u: state lost\n", seed); std::exit(1); }
            auto other = std::make_unique<Machine>(); // at another address
            if (!other->restore(state.data(), state.size())) { std::printf("seed %u: state can't move\n", seed); std::exit(1); }
            other->tick();
        }
        const double took = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        if (took > longest) longest = took;
    }
#ifdef YAP8C_GUARD
    for (const uint8_t *g : {m->core().before, m->core().behind})
        for (size_t i = 0; i < YAP8C_GUARD; ++i) if (g[i]) { std::printf("seed %u: wrote outside its memory\n", seed); std::exit(1); }
#endif
}

int main(int argc, char **argv)
{
    if (argc < 3) return 2;
    const uint32_t seed = uint32_t(std::strtoul(argv[1], nullptr, 10));
    const int count = std::atoi(argv[2]);
    s_random.seed(seed);
    if (!count) { std::fputs(cart().c_str(), stdout); return 0; }

    std::vector<std::string> files;
    if (argc > 3) for (const auto &f : std::filesystem::directory_iterator(argv[3])) if (f.is_regular_file()) files.push_back(f.path().string());
    std::sort(files.begin(), files.end());
    const double most = std::getenv("SLOW") ? std::atof(std::getenv("SLOW")) : 5;
    int slow = 0, read = 0;
    double worst = 0;
    for (int i = 0; i < count; ++i) {
        const uint32_t own = seed + uint32_t(i);
        s_random.seed(own);
        std::fprintf(stderr, "\r%u ", own); // the last one is what crashed
        const auto t0 = std::chrono::steady_clock::now();
        double longest = 0;
        if (files.empty()) { Cart c; c.name = "fuzz.p8"; c.code = cart(); run(c, own, longest); }
        else {
            const std::string &file = files[size_t(pick(int(files.size())))];
            std::string data, why;
            if (read_file(file, data, 4 << 20) != Read::OK || data.empty()) continue;
            Cart c;
            const bool image = data.compare(0, 4, "\x89PNG") == 0;
            std::string name = file.substr(file.find_last_of('/') + 1);
            if (image && pick(4) && parse_cart(data, name, nullptr, c, why)) { // what is in the picture, damaged, without its code packed again
                data.assign(reinterpret_cast<char *>(c.rom), Cart::DATA);
                data += pick(2) ? std::string("\0pxa", 4) : std::string(":c:\0", 4);
                while (data.size() < 0x8000) data += char(pick(3) ? pick(256) : 255);
            }
            for (int n = 1 + pick(20); n > 0; --n) {
                const size_t at = s_random() % data.size();
                switch (pick(4)) {
                case 0: data[at] = char(pick(256)); break;
                case 1: data.erase(at, size_t(pick(100))); break;
                case 2: data.insert(at, data.substr(s_random() % data.size(), size_t(pick(300)))); break;
                default: data[at] = char(data[at] ^ 1 << pick(8));
                }
                if (data.empty()) data = "x";
            }
            if (!parse_cart(data, name, nullptr, c, why)) continue;
            ++read;
            run(c, own, longest);
        }
        if (longest > worst) worst = longest;
        const double all = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        if (all > most) { ++slow; std::printf("seed %u: %.1f s, one frame %.2f s\n", own, all, longest); }
    }
    std::fprintf(stderr, "\r");
    std::printf("%d carts%s, %d too slow, longest frame %.2f s\n", files.empty() ? count : read, files.empty() ? "" : " could be read", slow, worst);
    return slow != 0;
}
