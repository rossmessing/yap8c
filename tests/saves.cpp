// yap8c - Copyright (C) 2026 yap8c contributors. GPL-3.0-or-later.
// saves CORE FOLDER: plays the part of RetroArch and checks the files that cartdata() makes.
#include "../src/libretro/libretro.h"
#include <cstdio>
#include <cstring>
#include <dlfcn.h>
#include <string>
#include <sys/stat.h>
#include <unistd.h>
static std::string dir, saves, told;
static unsigned player;
static int failed;
#define CHECK(x) ((x) ? void() : (++failed, void(std::printf("line %d: %s\n", __LINE__, #x))))
static bool env(unsigned cmd, void *data)
{
    if (cmd == RETRO_ENVIRONMENT_GET_SAVE_DIRECTORY) { *static_cast<const char **>(data) = saves.empty() ? nullptr : saves.c_str(); return true; }
    if (cmd == RETRO_ENVIRONMENT_SET_MESSAGE) { told = static_cast<retro_message *>(data)->msg; return true; }
    if (cmd == (82 | RETRO_ENVIRONMENT_EXPERIMENTAL)) { *static_cast<unsigned *>(data) = player; return true; }
    return cmd == RETRO_ENVIRONMENT_SET_PIXEL_FORMAT;
}
static std::string slurp(const std::string &path)
{
    std::string s; char b[4096]; size_t n;
    if (std::FILE *f = std::fopen(path.c_str(), "rb")) { while ((n = std::fread(b, 1, sizeof b, f))) s.append(b, n); std::fclose(f); }
    return s;
}
static void spill(const std::string &path, const std::string &s) { if (std::FILE *f = std::fopen(path.c_str(), "wb")) { std::fwrite(s.data(), 1, s.size(), f); std::fclose(f); } }
static bool there(const std::string &path) { struct stat st; return !stat(path.c_str(), &st); }
static std::string numbers(const std::string &first) // a file with these at its start
{
    std::string all = first + std::string(512 - first.size(), '0'), out;
    for (int i = 0; i < 8; ++i) out += all.substr(size_t(i) * 64, 64) + "\n";
    return out;
}
int main(int argc, char **argv)
{
    void *so = argc > 2 ? dlopen(argv[1], RTLD_NOW) : nullptr;
    if (!so) return 2;
#define F(name) const auto name = reinterpret_cast<decltype(&::name)>(dlsym(so, #name))
    F(retro_set_environment); F(retro_set_video_refresh); F(retro_set_input_poll); F(retro_set_input_state);
    F(retro_set_audio_sample_batch); F(retro_init); F(retro_load_game); F(retro_run); F(retro_unload_game); F(retro_deinit);
    F(retro_reset); F(retro_serialize_size); F(retro_serialize); F(retro_unserialize); F(retro_get_memory_data);
    retro_set_environment(env);
    retro_set_video_refresh([](const void *, unsigned, unsigned, size_t) {});
    retro_set_input_poll([] {});
    retro_set_input_state([](unsigned, unsigned, unsigned, unsigned) -> int16_t { return 0; });
    retro_set_audio_sample_batch([](const int16_t *, size_t n) { return n; });
    retro_init();
    dir = std::string(argv[2]) + "/saves_test." + std::to_string(getpid());
    mkdir(dir.c_str(), 0777);
    std::string cart_path;
    auto open = [&](const char *name, const std::string &code) {
        cart_path = dir + "/" + name + ".p8";
        spill(cart_path, "pico-8 cartridge // http://www.pico-8.com\nversion 42\n__lua__\n" + code + "\n");
        const retro_game_info game = {cart_path.c_str(), nullptr, 0, nullptr};
        CHECK(retro_load_game(&game));
        std::remove(cart_path.c_str());
    };
    auto run = [&](int n) { while (n--) retro_run(); };
    auto peek = [&](int i) { return static_cast<unsigned char *>(retro_get_memory_data(RETRO_MEMORY_SYSTEM_RAM))[i]; };
    auto state = [&] { std::string s(retro_serialize_size(), 0); CHECK(retro_serialize(&s[0], s.size())); return s; };
    auto file = [&](const char *name) { return saves + "/yap8c/" + name + ".p8d.txt"; };
    auto forget = [&](const char *name) { std::remove(file(name).c_str()); };
    saves = dir;

    // The file is there at once, looks as PICO-8's does, and follows within a second or so.
    open("one", "poke(0x4300,cartdata(\"one\") and 1 or 2) t=0 function _update60() t+=1 if t==10 then dset(0,44) dset(1,-1) dset(2,1.5) end end");
    run(3);
    CHECK(peek(0x4300) == 2 && slurp(file("one")) == numbers(""));
    run(120);
    CHECK(slurp(file("one")) == numbers("002c0000ffff000000018000"));
    CHECK(!there(file("one") + ".part"));
    retro_unload_game();

    // Another game can read it, and what it saves just before closing is kept.
    open("two", "poke(0x4300,cartdata(\"one\") and 1 or 2) poke(0x4301,dget(0)) dset(0,45) function _update60() end");
    run(3);
    CHECK(peek(0x4300) == 1 && peek(0x4301) == 44);
    retro_reset();
    CHECK(slurp(file("one")).substr(0, 8) == "002d0000");
    run(3);
    CHECK(peek(0x4301) == 45);
    retro_unload_game();

    // Loading an old state brings back the old numbers, in the file too, and undoing that puts it right.
    open("states", "cartdata(\"level\") l=0 function _update60() l+=1 if l%50==0 then dset(0,l\\50) end end");
    run(160);
    const std::string old = state();
    run(260);
    CHECK(slurp(file("level")).substr(0, 4) == "0007" || slurp(file("level")).substr(0, 4) == "0008");
    const std::string late = state();
    const int level = peek(0x5e02);
    CHECK(retro_unserialize(old.data(), old.size()) && peek(0x5e02) == 3);
    run(70);
    CHECK(slurp(file("level")).substr(0, 4) == "0003" || slurp(file("level")).substr(0, 4) == "0004");
    CHECK(retro_unserialize(late.data(), late.size()) && peek(0x5e02) == level);
    retro_unload_game();
    CHECK(slurp(file("level")).substr(0, 4) == "000" + std::to_string(level));

    // Loading a state of the time before the game used its name keeps what is saved.
    open("before", "t=0 function _update60() t+=1 if t==20 then cartdata(\"late\") dset(0,9) end end");
    run(5);
    const std::string before = state();
    run(60);
    CHECK(retro_unserialize(before.data(), before.size()));
    CHECK(slurp(file("late")).substr(0, 4) == "0009");
    retro_unload_game();

    // Run-ahead plays every frame more than once. A game that counts how often it was started, and
    // looks whether this is the first time, sees the same as without.
    for (int ahead = 0; ahead < 4; ++ahead) {
        forget("count");
        for (int start = 1; start < 4; ++start) {
            open("ahead", "poke(0x4300,cartdata(\"count\") and 1 or 2) dset(0,dget(0)+1) function _update60() dset(1,dget(1)+1) end");
            for (int i = 0; i < 100; ++i) {
                if (!ahead) { retro_run(); continue; }
                const std::string s = state(); // before the first frame as well
                for (int a = 0; a < ahead; ++a) retro_run();
                CHECK(retro_unserialize(s.data(), s.size()));
                retro_run();
            }
            CHECK(peek(0x4300) == (start == 1 ? 2 : 1) && peek(0x5e02) == start);
            retro_unload_game();
            CHECK(slurp(file("count")).substr(0, 4) == "000" + std::to_string(start));
        }
    }

    // A game that changes its numbers all the time doesn't wear the card out.
    open("busy", "cartdata(\"busy\") function _update60() dset(0,rnd()) end");
    int writes = 0;
    std::string last;
    for (int i = 0; i < 600; ++i) { retro_run(); const std::string now = slurp(file("busy")); writes += now != last; last = now; }
    CHECK(writes > 5 && writes < 12);
    retro_unload_game();

    // Saves of early versions, from the .srm of the same game only.
    std::string srm(1040, 0);
    uint32_t id = 2166136261u;
    for (char c : std::string("older")) id = (id ^ uint8_t(c)) * 16777619u;
    std::memcpy(&srm[260], &id, 4); srm[266] = 7; // 7.0 in the second slot
    spill(dir + "/srm.p8.srm", srm);
    open("srm.p8", "poke(0x4300,cartdata(\"older\") and 1 or 2) poke(0x4301,dget(0)) dset(0,8)");
    run(3);
    CHECK(peek(0x4300) == 1 && peek(0x4301) == 7);
    retro_unload_game();
    CHECK(slurp(file("older")).substr(0, 4) == "0008" && slurp(dir + "/srm.p8.srm") == srm);
    open("srm.p8", "cartdata(\"older\") poke(0x4301,dget(0))"); // read once only
    run(3);
    CHECK(peek(0x4301) == 8);
    retro_unload_game();
    forget("older");
    open("other", "poke(0x4300,cartdata(\"older\") and 1 or 2)");
    run(3);
    CHECK(peek(0x4300) == 2);
    retro_unload_game();

    // A guest in someone else's game does not get their saves.
    player = 1;
    open("guest", "cartdata(\"one\") dset(0,99) function _update60() end");
    run(90);
    retro_unload_game();
    player = 0;
    CHECK(slurp(file("one")).substr(0, 4) == "002d");

    // Names that could reach other files stop the cart. States can't smuggle them in either.
    for (const char *bad : {"../up", "a/b", "a b", "A", "", ".", "a.b"}) {
        open("bad", std::string("cartdata(\"") + bad + "\") poke(0x4300,1)");
        run(3);
        CHECK(!peek(0x4300));
        retro_unload_game();
    }
    open("state", "cartdata(\"smuggled\") function _update60() end");
    run(3);
    std::string s = state();
    const size_t at = s.find("smuggled");
    CHECK(at != std::string::npos);
    std::string evil = s;
    std::memcpy(&evil[at], "../../up", 8);
    CHECK(!retro_unserialize(evil.data(), evil.size()) && told.find("damaged") != std::string::npos);
    std::string newer = s;
    newer[4] ^= 1;
    CHECK(!retro_unserialize(newer.data(), newer.size()) && told.find("another version") != std::string::npos);
    CHECK(retro_unserialize(s.data(), s.size()));
    run(3);
    retro_unload_game();

    // A folder that can't be written to: told once, and the game goes on.
    saves = dir + "/file"; spill(saves, "x"); told.clear();
    open("full", "cartdata(\"full\") function _update60() dset(0,dget(0)+1) end");
    run(200);
    CHECK(told.find("Can't write saves") != std::string::npos);
    CHECK(peek(0x5e02) == 200);
    retro_unload_game();
    std::remove(saves.c_str());

    // RetroArch can have made a folder for this core already, or name none.
    saves = dir + "/yap8c/";
    open("sorted", "cartdata(\"sorted\")");
    run(2); retro_unload_game();
    CHECK(there(dir + "/yap8c/sorted.p8d.txt"));
    std::remove((dir + "/yap8c/sorted.p8d.txt").c_str());
    saves.clear();
    open("nowhere", "cartdata(\"nowhere\")");
    run(2); retro_unload_game();
    CHECK(there(dir + "/yap8c/nowhere.p8d.txt"));
    std::remove((dir + "/yap8c/nowhere.p8d.txt").c_str());

    saves = dir;
    for (const char *n : {"one", "level", "late", "count", "busy", "older", "smuggled"}) forget(n);
    std::remove((dir + "/srm.p8.srm").c_str());
    CHECK(!rmdir((dir + "/yap8c").c_str()) && !rmdir(dir.c_str())); // nothing else was made
    retro_deinit();
    std::puts(failed ? "failed" : "ok");
    return failed != 0;
}
