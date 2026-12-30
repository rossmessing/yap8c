// yap8c - Copyright (C) 2026 yap8c contributors. GPL-3.0-or-later.
// box: which states run without checks. Only those made here, unchanged, and not by a game that has loaded any other.
#include "../src/box/box.h"
#include <cstdio>
#include <cstring>
#include <memory>
using namespace yap8c;
using Proof = Box::Proof;
static int failed;
#define CHECK(x) ((x) ? void() : (++failed, void(std::printf("line %d: %s\n", __LINE__, #x))))

static const std::string CART = "pico-8 cartridge // http://www.pico-8.com\nversion 42\n__lua__\nn=0 t={} function _update() n+=1 t[n%9]={n} poke(0x4300,n) end\n";
static std::vector<std::string> s_read;
static int s_asked;

static std::unique_ptr<Box> device(uint8_t secret, const std::string &cart = CART, bool own_clock = true) // there is only one box, so the one before has to be gone
{
    auto b = std::make_unique<Box>();
    if (secret) b->secret = [secret](uint8_t *bytes) { ++s_asked; std::memset(bytes, secret, Stamp::SECRET); return true; };
    b->read = [](const std::string &name, std::string &) { s_read.push_back(name); return false; };
    b->seed = 1;
    b->own_clock = own_clock;
    CHECK(b->open("test.p8", cart));
    CHECK(!b->checked());
    return b;
}
static std::string state(Box &b, Proof proof = Proof::STAMP)
{
    std::string s(b.state_size(), 0);
    CHECK(b.save(&s[0], s.size(), proof) == s.size());
    return s;
}
static void run(Box &b, int ticks) { while (ticks--) b.tick(); }
static bool load(Box &b, const std::string &s, Proof proof = Proof::STAMP) { return b.restore(s.data(), s.size(), proof); }

int main()
{
    auto a = device(7);
    run(*a, 60);
    const std::string own = state(*a), online = state(*a, Proof::NONE), ahead = state(*a, Proof::HOST);
    CHECK(s_asked == 1);
    const uint8_t n = a->core().ram[0x4300];
    CHECK(n > 0);
    run(*a, 20);
    CHECK(load(*a, own) && !a->checked() && a->core().ram[0x4300] == n);
    CHECK(load(*a, ahead, Proof::HOST) && !a->checked());
    CHECK(state(*a) == own);

    // The same device, later
    a.reset(); a = device(7);
    CHECK(load(*a, own) && !a->checked());

    // Changed anywhere: it loads, with checks, until a restart. So do the ones without a stamp, and those that only pretend.
    for (size_t at : {size_t(16), size_t(23), own.size() / 2, own.size() - 1}) {
        std::string bad = own;
        bad[at] = char(bad[at] ^ 1);
        CHECK(load(*a, bad) && a->checked());
        a->reset();
        CHECK(!a->checked());
        run(*a, 2);
        CHECK(!a->restarted);
    }
    CHECK(load(*a, ahead) && a->checked()); a->reset();                     // from a file, though it says that it wasn't
    CHECK(load(*a, online) && a->checked()); a->reset();
    CHECK(load(*a, online, Proof::HOST) && a->checked()); a->reset();
    CHECK(load(*a, own, Proof::NONE) && a->checked()); a->reset();
    CHECK(!a->checked());

    // From someone else
    a.reset(); auto b = device(8);
    CHECK(load(*b, ahead, Proof::HOST) && b->checked()); b->reset();        // even if the host says that it never left it
    std::string one = ahead; std::memset(&one[16], 0, 8); one[16] = 1;
    CHECK(load(*b, one, Proof::HOST) && b->checked()); b->reset();
    CHECK(load(*b, own) && b->checked() && b->core().ram[0x4300] == n);
    run(*b, 20);
    const std::string later = state(*b), later_ahead = state(*b, Proof::HOST);
    CHECK(load(*b, later) && b->checked());                                 // what comes out of it isn't ours
    b.reset(); b = device(8);
    CHECK(load(*b, later) && b->checked()); b->reset();
    CHECK(load(*b, later_ahead, Proof::HOST) && b->checked()); b->reset();
    const std::string mine = state(*b);
    CHECK(load(*b, own) && load(*b, mine) && b->checked());                 // nor does one of ours clean up
    // online, a restart has to be the same for both, so it changes nothing here
    b->own_clock = false; b->reset(); CHECK(b->checked());
    b->own_clock = true; b->reset(); CHECK(!b->checked());

    // Two players have different secrets, and the same states
    b.reset(); b = device(8, CART, false); run(*b, 60);
    const std::string first = state(*b, Proof::NONE);
    b.reset(); b = device(9, CART, false); run(*b, 60);
    CHECK(state(*b, Proof::NONE) == first);
    // Without a secret nothing is trusted, and everything works
    b.reset(); b = device(0); run(*b, 60);
    CHECK(load(*b, state(*b)) && b->checked());
    // A damaged state right after the start doesn't end the game
    b.reset(); b = device(9);
    std::string bad = own;
    for (size_t at = bad.size() - 30000 & ~size_t(3); at + 4 <= bad.size(); at += 4) std::memset(&bad[at], 0x7f, 4);
    CHECK(load(*b, bad));
    run(*b, 200);
    CHECK(b->restarted && !b->checked() && b->core().ram[0x4300] > 0);

    // Carts can't get at the secret
    b.reset(); b = device(9, "pico-8 cartridge // http://www.pico-8.com\nversion 42\n__lua__\nreload(0,0,1,\"yap8c/This-Device.KEY\") reload(0,0,1,\"other.p8\")\n");
    s_read.clear();
    run(*b, 60);
    bool other = false;
    for (auto &r : s_read) { CHECK(r.find("KEY") == std::string::npos); other |= r == "other.p8"; }
    CHECK(other || s_read.empty());
    std::printf("%zu reads\n", s_read.size());
    std::puts(failed ? "failed" : "ok");
    return failed != 0;
}
