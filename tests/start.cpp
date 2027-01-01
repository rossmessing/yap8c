// yap8c - Copyright (C) 2026 yap8c contributors. GPL-3.0-or-later.
// The start button and the picture between two carts, as measured in PICO-8 0.2.7.
#include "machine.h"
#include <cstdio>
#include <memory>
#include <string>
#include <vector>
using namespace yap8c;
static int s_bad;
static void expect(const char *what, const std::string &got, const std::string &want)
{
    if (got == want) return;
    ++s_bad;
    std::printf("%s: got \"%s\", want \"%s\"\n", what, got.c_str(), want.c_str());
}

// Plays a cart that counts its frames in 0x4300 and puts each frame that saw start in a list at 0x4310.
// Answers "frames seen; menu opened after frame", with start down from tick 40 for `ticks`.
static std::string play(const std::string &update, const std::string &draw, int ticks, bool sixty = false)
{
    auto m = std::make_unique<Machine>();
    m->load("n=0 k=0x4310\nfunction see() if btn(6) then poke(k,n) k+=1 end end\nfunction _update" + std::string(sixty ? "60" : "") +
            "() n+=1 poke(0x4300,n) see() " + update + " end\nfunction _draw() " + draw + " end\n");
    int opened = 0, first = 0;
    for (int i = 0; i < 160 && !opened; ++i) {
        m->press(0, i >= 40 && i < 40 + ticks ? 64 : 0);
        m->tick();
        if (!first && m->core().ram[0x4310]) first = m->core().ram[0x4310];
        if (m->core().paused) opened = m->core().ram[0x4300];
    }
    std::string s;
    for (int a = 0x4310; m->core().ram[a]; ++a) s += "+" + std::to_string(m->core().ram[a] - first);
    return s + (opened ? " menu +" + std::to_string(opened - first) : " no menu");
}

// What a cart leaves at 0x4300, or its error.
static std::string left(const std::string &code)
{
    auto m = std::make_unique<Machine>();
    if (!m->load(code)) return m->error;
    m->tick();
    return std::to_string(m->core().ram[0x4300]);
}

int main()
{
    // Buttons that are down when a cart starts, or start another
    {
        auto m = std::make_unique<Machine>();
        Cart cart; cart.name = "held.p8";
        cart.code = ("n=0 function _update60() n+=1 if btn(5) then poke(0x4300,@0x4300+1) end if n==60 and stat(6)==\"\" then run(\"again\") end end");
        m->load(cart);
        auto hold = [&](int ticks, uint8_t b) { for (int i = 0; i < ticks; ++i) { m->press(0, b); m->tick(); } return std::to_string(m->core().ram[0x4300]); };
        expect("held from before", hold(20, 32), "0");
        hold(2, 0);
        expect("pressed again", hold(10, 32), "10");
        expect("held through run()", hold(240, 32), "38"); // the 28 before it, and none after
        hold(2, 0);
        expect("pressed after run()", hold(10, 32), "48");
    }
    // A press is seen right after the wait it comes in, by PICO-8's loop and by the cart's own.
    for (int tick = 20; tick < 24; ++tick) {
        auto seen = [&](const std::string &code) {
            auto m = std::make_unique<Machine>();
            m->load("n=0 function see() n+=1 if btnp(5) then poke(0x4300,n) end end " + code);
            for (int i = 0; i < 40; ++i) { m->press(0, i >= tick && i < tick + 4 ? 32 : 0); m->tick(); }
            return std::to_string(m->core().ram[0x4300]);
        };
        const std::string normal = seen("function _update() see() end");
        expect("own loop", seen("while true do see() flip() end"), normal);
        expect("loop in _init", seen("function _init() while true do see() flip() end end function _update() end"), normal);
    }
    // How many updates each of the first pictures has, in a cart that comes first and in one started by run().
    {
        auto updates = [&](const std::string &work, const std::string &draw, int again = 0) { // 1: run() before the first frame, 2: in the first update
            auto m = std::make_unique<Machine>();
            Cart cart; cart.name = "slow.p8";
            cart.code = "function burn(c) c+=stat(1) while stat(1)<c do end end s=\"\" u=0 d=0 if stat(6)==\"\" and " + std::string(again == 1 ? "true" : "false") + " then run(\"again\") end " + work +
                        "\nfunction _update() u+=1 " + (again == 2 ? "if stat(6)==\"\" then run(\"again\") end" : "") + " end function _draw() d+=1 " + draw + " s..=u u=0 if d==5 then printh(s) end end";
            m->load(cart);
            for (int i = 0; i < 60; ++i) m->tick();
            return m->output;
        };
        const std::string near = "if d==1 then burn(.99) end"; // less than a frame, but more than the limit for getting out of slow ones
        expect("first cart", updates("", ""), "11111\n");
        expect("nearly slow, first cart", updates("", near), "11111\n");
        expect("after run() at the start", updates("", "", 1), "11111\n");
        expect("nearly slow, after run() at the start", updates("", near, 1), "11111\n");
        expect("after run() in _update", updates("", "", 2), "12111\n");
        expect("nearly slow, after run() in _update", updates("", near, 2), "12211\n");
        expect("nearly slow, after some work", updates("burn(1.9)", near), "12211\n");
    }
    // Before the first update, a frame begins where the last one really ended. And memory copied to itself costs nothing.
    {
        auto clock = [&](const std::string &code) {
            auto m = std::make_unique<Machine>();
            m->load(code + "\nfunction _update() if not p then p=true printh(t()) end end");
            for (int i = 0; i < 100; ++i) m->tick();
            return m->output;
        };
        expect("big steps", clock("while stat(1)<7.0881 do reload(0x8000,0,0x2000) end"), "0.2667\n");
        expect("small steps", clock("while stat(1)<7.0881 do end"), "0.3\n");
        expect("30 frames of work", clock("cls() local k,n,l=0,0,t() while n<30 do k+=1 rectfill(0,0,127,127,k%16) local a=t() if a!=l then l=a n+=1 end end p=true printh(k)"), "4079\n"); // each a little later than the last
        expect("copied to itself", clock("for i=1,400 do memcpy(0x8000,0x8000,0x7000) end"), "0.0667\n");
    }
    // A cart saved as a picture, which the game asks for without ".png"
    {
        auto m = std::make_unique<Machine>();
        std::string asked;
        m->read = [&](const std::string &name, std::string &) { asked += name + " "; return false; };
        Cart out;
        m->fetch("a.p8", out);
        expect("names tried", asked, "a.p8 a.p8.p8 a.p8.p8.png a.p8.png ");
    }
    expect("comment in a comment", left("--[[ a\n[[ b ]]) c\n--]]\npoke(0x4300,7)"), "7");
    expect("comments apart", left("--[[ a [[ b ]]\npoke(0x4300,7)\n--]]"), "7");
    expect("another error", left("--[[ a\n[[ b ]]) c\n--]]\npoke(0x4300,7"), "cart:2: unexpected symbol near ')'");
    expect("menu", play("", "", 3), "+0 menu +0");
    expect("kept away before", play("poke(0x5f30,1)", "", 3), "+0 no menu");
    expect("kept away in the same update", play("if btn(6) then poke(0x5f30,1) end", "", 3), "+0 no menu");
    expect("kept away in _draw", play("", "if btn(6) then poke(0x5f30,1) end", 3), "+0 no menu");
    expect("a third of a second", play("poke(0x5f30,1)", "", 18), "+0 no menu");
    expect("held", play("poke(0x5f30,1)", "", 100), "+0 menu +14");
    expect("held at 60", play("poke(0x5f30,1)", "", 100, true), "+0 menu +29");

    // The picture of one cart, colours and all, stays until the next cart has a frame of its own.
    auto m = std::make_unique<Machine>();
    const std::string work = "for j=1,25 do for i=1,30000 do end end ";
    m->read = [&](const std::string &name, std::string &out) {
        if (name != "b.p8") return false;
        out = "pico-8 cartridge // http://www.pico-8.com\nversion 42\n__lua__\n" + work + "rectfill(0,0,9,9,7) " + work + "flip() " + work + "\nfunction _draw() cls(1) end\n";
        return true;
    };
    m->load("function _update() n=(n or 0)+1 if n==9 then load(\"b.p8\") end end\nfunction _draw() cls(3) pal(3,8,1) end");
    std::vector<uint16_t> p(128 * 128);
    std::string seen;
    uint32_t last = 0x10000;
    for (int i = 0; i < 400; ++i) {
        m->tick();
        m->video(p.data(), 128);
        const uint32_t now = p[5 * 128 + 5];
        if (now != last) { char s[8]; std::snprintf(s, sizeof s, "%04x ", now); seen += s; }
        last = now;
    }
    expect("between carts", seen, "f809 ff9d 194a ");
    if (!s_bad) std::printf("start button and cart change: all as in PICO-8\n");
    return s_bad;
}
