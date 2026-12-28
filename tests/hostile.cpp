// yap8c - Copyright (C) 2026 yap8c contributors. GPL-3.0-or-later.
// hostile FOLDER: carts that try to crash or freeze the core or to read other files, and states and
// saves that arrive from other sessions. FOLDER is a place for a few temporary files.
#include "files.h"
#include "machine.h"
#include "arena.h"
#include <chrono>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <memory>
#include <string>
using namespace yap8c;
static int s_bad;
#define CHECK(x) do { if (!(x)) { ++s_bad; std::printf("line %d: %s\n", __LINE__, #x); } } while (0)

static std::unique_ptr<Machine> play(const std::string &code, int ticks = 60)
{
    auto m = std::make_unique<Machine>();
    if (m->load(code)) for (int i = 0; i < ticks; ++i) m->tick();
    return m;
}
static bool has(const std::string &s, const char *part) { return s.find(part) != std::string::npos; }
static void put(const std::string &path, const std::string &data) { std::ofstream(path, std::ios::binary) << data; }
static std::string save(const Machine &m) { std::string s(m.state_size(), 0); CHECK(m.save(&s[0], s.size()) == s.size()); return s; }

int main(int argc, char **argv)
{
    if (argc < 2) return 2;
    const auto t0 = std::chrono::steady_clock::now();

    // Memory almost full, then a call that wants a lot of stack.
    const std::string fill = "t={} for size in all({4096,512,64}) do while stat(99)<LIMIT-size/32 do local u={} for i=1,size do u[i]=i end add(t,u) end end\n";
    for (const char *limit : {"3500", "3600", "3700", "3800", "3840"}) {
        const std::string full = fill.substr(0, fill.find("LIMIT")) + limit + fill.substr(fill.find("LIMIT") + 5);
        const bool stopped = !play(full + "ord(\"a\",1,32767)")->error.empty();
        CHECK(stopped || sizeof(void *) == 4 || std::strcmp(limit, "3800")); // with less in use it may fit, and 32-bit values are smaller
        play(full + "c=cocreate(function(...) yield() end) coresume(c,unpack(split(sub(\"" + std::string(400, ',') + "\",1,199))))");
        play(full + "a=chr(unpack(t[1])) b=pack(unpack(t[1])) c=split(a,1)");
    }

    // Loops where the cart can't be paused.
    CHECK(has(play("m=setmetatable({},{__eq=function() while true do end end}) del({m},setmetatable({},getmetatable(m)))")->error, "never ends"));
    CHECK(has(play("m=setmetatable({},{__eq=function() while true do coresume(cocreate(function() while true do end end)) end end}) del({m},setmetatable({},getmetatable(m)))")->error, "never ends"));
    play("setmetatable({},{__gc=function() while true do end end}) for i=1,30000 do local a={i} end");
    {
        auto m = play("menuitem(1,\"x\",function() while true do end end) function _update() n=(n or 0)+1 poke(0x4300,n) end", 20);
        const int down = m->core().ram[0x4300];
        for (uint8_t b : {64, 0, 8, 0, 16, 0}) { m->press(0, b); m->tick(); }
        for (int i = 0; i < 20; ++i) m->tick();
        CHECK(m->core().ram[0x4300] != down); // goes on
    }

    // Numbers that don't fit are the same on every processor.
    CHECK(play("poke4(0x4300,99999999999999999999,tonum(\"-99999999999999999999\"),1)")->core().ram[0x4300] == 0xff);
    CHECK(play("poke4(0x4300,99999999999999999999,tonum(\"-99999999999999999999\"),1)")->core().ram[0x4304] == 0);

    // A list with every whole number in it.
    play("x={} for i=1,32767 do add(x,1) end for i=1,32767 do add(x,1) end for i=1,20000 do add(x,1) end while true do end", 60);

    // The cycle count neither runs backwards nor wraps.
    play("while true do ord(\"a\",1,-32768) end");
    play("s=\"\" for i=1,16 do s..=\"\\n\" end for i=1,12 do s..=s end print(s) while true do end");
    // Text that repeats something slow, more output than anyone reads, comments that never end, and names without end.
    play("poke(0x5600,255,255,255) poke(0x5f58,0x81) s=\"\" for i=1,16 do s..=\"\\^w\\^t\\^#\\*zx\" end for i=1,8 do s..=s end print(s)", 9);
    CHECK(play("s=\"aaaaaaaaaaaaaaaa\" for i=1,16 do s..=s end function _update() for i=1,1000 do printh(s) end end", 9)->output.size() < 4 << 20);
    std::string comments = "x=\n";
    for (int i = 0; i < 100000; ++i) comments += "--[[";
    CHECK(!play(comments)->error.empty());
    {
        auto m = std::make_unique<Machine>();
        int files = 0;
        m->keep_saved = [&](const std::string &, const uint8_t *) { ++files; return true; };
        CHECK(m->load("for i=1,2000 do cartdata(\"n\"..i) end"));
        for (int i = 0; i < 60; ++i) m->tick();
        CHECK(files > 9 && files <= 200);
    }
    CHECK(std::chrono::steady_clock::now() - t0 < std::chrono::seconds(30));

    // flip() and stop() in a coroutine are for the whole cart, as in PICO-8 0.2.7.
    CHECK(play("c=cocreate(function() stop() end) coresume(c) poke(0x4300,1)")->core().ram[0x4300] == 0);
    CHECK(play("c=cocreate(function() cocreate(flip) coresume(cocreate(function() flip() flip() end)) poke(0x4301,1) end) coresume(c) poke(0x4300,t()*30+.5)")->core().ram[0x4300] == 3);

    // Files: only beside the cart or below it, only plain ones, and not huge.
    const std::string dir = std::string(argv[1]) + "/", name(140, 'n');
    std::string data;
    put(dir + "yap8c_a.lua", "x=1");
    CHECK(read_beside(dir, "yap8c_a.lua", data) && data == "x=1");
    CHECK(read_beside(dir, "./yap8c_a.lua", data));
    for (const char *n : {"", ".", "..", "../yap8c_a.lua", "./../x", "a/../../x", "/etc/hosts", "\\x", "a\\..\\x", "no such file"}) CHECK(!read_beside(dir, n, data));
    CHECK(!read_beside("/dev/", "zero", data));
    std::remove((dir + "yap8c_a.lua").c_str());

    // A picture that claims to be enormous is refused before it is unpacked.
    Cart cart; std::string why;
    const std::string png("\x89PNG\r\n\x1a\n\0\0\0\rIHDR\0\0\x75\x30\0\0\x75\x30\x08\x06\0\0\0\x9f\x0e\x5a\x1c", 33);
    CHECK(!parse_cart(png, "a.p8.png", nullptr, cart, why));

    // Files: names in any language, old contents replaced, folders and missing files told apart.
    const std::string odd = dir + "\xc3\xa9\xe3\x83\x9d.p8d.txt";
    std::string back;
    CHECK(read_file(odd, back, 100) == Read::NONE);
    CHECK(write_file(odd, "one") && write_file(odd, "two") && read_file(odd, back, 100) == Read::OK && back == "two");
    CHECK(read_file(odd, back, 2) == Read::FAILED && read_file(dir, back, 100) == Read::FAILED);
    CHECK(read_file(odd + ".part", back, 100) == Read::NONE);
    CHECK(move_file(odd, dir + "yap8c_moved") && read_file(odd, back, 100) == Read::NONE);
    std::remove((dir + "yap8c_moved").c_str());

    // The newest typing counts.
    auto typist = play("function _update() end");
    for (int i = 0; i < 40; ++i) typist->type('z');
    typist->type('a');
    CHECK(typist->core().typed_count == 32 && typist->core().typed[31] == 'a' && typist->core().typed[0] == 'z');

    // Saved numbers follow their name, through other names and into other sessions.
    CHECK(play("cartdata(\"a\") dset(0,5) cartdata(\"b\") dset(0,6) cartdata(\"a\") poke(0x4300,dget(0))")->core().ram[0x4300] == 5);
    auto one = play("cartdata(\"one\") dset(0,7) function _update() dset(1,8) end");
    const std::string state = save(*one);
    auto two = std::make_unique<Machine>();
    CHECK(two->load("function _update() end"));
    uint8_t kept[256] = {9};
    two->keep_saved("other", kept); // another game's
    CHECK(two->restore(state.data(), state.size()));
    for (int i = 0; i < 62; ++i) two->tick();
    CHECK(two->find_saved("one", kept) == Machine::Found::YES && kept[2] == 7 && kept[6] == 8);
    CHECK(two->find_saved("other", kept) == Machine::Found::YES && kept[0] == 9);

    // Restarting works with a long file name.
    Cart longer; longer.name = name + ".p8"; longer.code = "poke(0x4300,1) if stat(6)==\"\" then run(\"again\") end poke(0x4301,1)";
    auto m = std::make_unique<Machine>();
    CHECK(m->load(longer));
    for (int i = 0; i < 9; ++i) m->tick();
    CHECK(m->error.empty() && m->core().ram[0x4301] == 1);

    // Damaged states are refused where that can be told.
    std::string bad = state;
    for (size_t n : {size_t(0), size_t(3), size_t(24), state.size() / 2, state.size() - 1}) CHECK(!m->restore(bad.data(), n));
    for (int i = 0; i < 16; ++i) { bad = state; bad[size_t(i)] ^= 0x55; CHECK(!m->restore(bad.data(), bad.size())); }

    std::puts(s_bad ? "failed" : "ok");
    return s_bad != 0;
}
