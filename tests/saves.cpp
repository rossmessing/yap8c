// yap8c - Copyright (C) 2026 yap8c contributors. GPL-3.0-or-later.
// saves CORE FOLDER: plays the part of RetroArch and checks the files that cartdata() makes.
#include "../src/libretro/libretro.h"
#include <cstdio>
#include <cstring>
#include <dlfcn.h>
#include <map>
#include <string>
#include <sys/stat.h>
#include <unistd.h>
static std::string dir, saves, told;
static unsigned player;
static std::map<std::string, std::string> options;
static bool index_known = true;   // does this RetroArch say who is the host
static int context, shown = 3;
static unsigned held = 99;        // this button of everyone
static int failed;
#define CHECK(x) ((x) ? void() : (++failed, void(std::printf("line %d: %s\n", __LINE__, #x))))
static bool env(unsigned cmd, void *data)
{
    if (cmd == RETRO_ENVIRONMENT_GET_SAVE_DIRECTORY) { *static_cast<const char **>(data) = saves.empty() ? nullptr : saves.c_str(); return true; }
    if (cmd == RETRO_ENVIRONMENT_SET_MESSAGE) { told = static_cast<retro_message *>(data)->msg; return true; }
    if (cmd == (82 | RETRO_ENVIRONMENT_EXPERIMENTAL)) { *static_cast<unsigned *>(data) = player; return index_known; }
    if (cmd == (72 | RETRO_ENVIRONMENT_EXPERIMENTAL)) { *static_cast<int *>(data) = context; return true; }
    if (cmd == RETRO_ENVIRONMENT_GET_AUDIO_VIDEO_ENABLE) { *static_cast<int *>(data) = shown; return true; }
    if (cmd == RETRO_ENVIRONMENT_GET_VARIABLE_UPDATE) { *static_cast<bool *>(data) = true; return true; }
    if (cmd == RETRO_ENVIRONMENT_GET_VARIABLE) {
        retro_variable *v = static_cast<retro_variable *>(data);
        const auto at = options.find(v->key);
        v->value = at == options.end() ? nullptr : at->second.c_str();
        return v->value;
    }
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
    retro_set_input_state([](unsigned, unsigned device, unsigned, unsigned id) -> int16_t { return device == RETRO_DEVICE_JOYPAD && id == held; });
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

    // The file is there after a second, looks as PICO-8's does, and follows.
    open("one", "poke(0x4300,cartdata(\"one\") and 1 or 2) t=0 function _update60() t+=1 if t==10 then dset(0,44) dset(1,-1) dset(2,1.5) end end");
    run(3);
    CHECK(peek(0x4300) == 2 && !there(file("one")));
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
    CHECK(writes == 2);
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

    // A file that can't be read is not a missing one.
    saves = dir; told.clear();
    spill(file("locked"), numbers("0009"));
    chmod(file("locked").c_str(), 0);
    if (slurp(file("locked")).empty()) { // not as root, nor on storage without permissions
        open("locked", "poke(0x4300,cartdata(\"locked\") and 1 or 2) dset(0,1) cartdata(\"else\") cartdata(\"locked\") poke(0x4301,dget(0)) function _update60() end");
        run(400);
        CHECK(peek(0x4300) == 1 && peek(0x4301) == 1 && told.find("Can't read") != std::string::npos);
        retro_unload_game();
    }
    chmod(file("locked").c_str(), 0644);
    CHECK(slurp(file("locked")) == numbers("0009"));

    // Half a file: what is left goes on, and the file is put aside.
    told.clear();
    spill(file("half"), numbers("00070000" "00080000").substr(0, 100));
    open("half", "poke(0x4300,cartdata(\"half\") and 1 or 2) poke(0x4301,dget(0)) dset(1,9) function _update60() end");
    run(3);
    CHECK(peek(0x4300) == 1 && peek(0x4301) == 7 && told.find("damaged") != std::string::npos);
    retro_unload_game();
    CHECK(slurp(file("half")) == numbers("00070000" "00090000") && slurp(file("half") + ".damaged").size() == 100);
    std::remove((file("half") + ".damaged").c_str());
    spill(file("half"), "");
    open("half", "poke(0x4300,cartdata(\"half\") and 1 or 2)");
    run(3);
    CHECK(peek(0x4300) == 2);
    retro_unload_game();
    std::remove((file("half") + ".damaged").c_str());

    // A state from before the first cartdata(), in the first session of all.
    open("first", "t=0 function _update60() t+=1 if t==20 then if not cartdata(\"first\") then dset(0,1) end end if (t==40) dset(0,10) end");
    run(5);
    const std::string title = state();
    run(100);
    CHECK(retro_unserialize(title.data(), title.size()));
    run(18);
    CHECK(peek(0x5e02) == 10);
    retro_unload_game();

    // Names switched within a frame, under run-ahead.
    for (int ahead = 0; ahead < 3; ++ahead) {
        forget("g"); forget("h");
        open("switch", "poke(0x4300,cartdata(\"g\") and 1 or 2) dset(0,dget(0)+1) cartdata(\"h\") cartdata(\"g\") function _update60() end");
        for (int i = 0; i < 90; ++i) {
            std::string s = state();
            for (int a = 0; a < ahead; ++a) retro_run();
            CHECK(retro_unserialize(s.data(), s.size()));
            retro_run();
        }
        CHECK(peek(0x4300) == 2 && peek(0x5e02) == 1);
        retro_unload_game();
        CHECK(slurp(file("g")).substr(0, 4) == "0001" && slurp(file("h")) == numbers(""));
    }

    // RetroArch's second instance: another copy of the core, ahead of this one, and closed first.
    {
        const std::string other = std::string(argv[1]) + ".two"; // programs may not run from the save folder
        spill(other, slurp(argv[1]));
        void *two = dlopen(other.c_str(), RTLD_NOW);
        CHECK(two);
#define G(name) const auto two_##name = reinterpret_cast<decltype(&::name)>(dlsym(two, #name))
        G(retro_set_environment); G(retro_set_video_refresh); G(retro_set_input_poll); G(retro_set_input_state); G(retro_set_audio_sample_batch);
        G(retro_init); G(retro_load_game); G(retro_run); G(retro_unload_game); G(retro_deinit); G(retro_unserialize); G(retro_get_memory_data);
        two_retro_set_environment(env);
        two_retro_set_video_refresh([](const void *, unsigned, unsigned, size_t) {});
        two_retro_set_input_poll([] {});
        two_retro_set_input_state([](unsigned, unsigned device, unsigned, unsigned id) -> int16_t { return device == RETRO_DEVICE_JOYPAD && id == held; });
        two_retro_set_audio_sample_batch([](const int16_t *, size_t n) { return n; });
        two_retro_init();
        const std::string code = "t=0 function _update60() t+=1 if t==5 then poke(0x4300,cartdata(\"ahead\") and 1 or 2) dset(0,1) end if (t==150) dset(0,9) end";
        spill(dir + "/two.p8", "pico-8 cartridge // http://www.pico-8.com\nversion 42\n__lua__\n" + code + "\n");
        const std::string path = dir + "/two.p8";
        const retro_game_info game = {path.c_str(), nullptr, 0, nullptr};
        CHECK(retro_load_game(&game) && two_retro_load_game(&game));
        for (int i = 0; i < 30; ++i) { // off again within a second of saving
            retro_run();
            const std::string s = state();
            shown = 8;
            CHECK(two_retro_unserialize(s.data(), s.size()));
            two_retro_run(); two_retro_run();
            shown = 3;
        }
        const auto *ram = static_cast<unsigned char *>(two_retro_get_memory_data(RETRO_MEMORY_SYSTEM_RAM));
        CHECK(peek(0x4300) == 2 && ram[0x4300] == 2);
        run(500); // run-ahead is off now
        CHECK(slurp(file("ahead")).substr(0, 4) == "0009");
        two_retro_unload_game(); two_retro_deinit();
        retro_unload_game();
        CHECK(slurp(file("ahead")).substr(0, 4) == "0009");
        std::remove(path.c_str());
        dlclose(two);
        std::remove(other.c_str());
    }

    // A guest keeps their own save, after leaving as well, until the game is restarted.
    for (int old = 0; old < 2; ++old) {
        index_known = !old;
        const char *code = "t=0 cartdata(\"net\") function _update60() t+=1 if (t%100==0) dset(1,t) end";
        spill(file("net"), numbers("0003"));
        open("net", code);
        run(150);
        const std::string host = state();
        retro_unload_game();
        spill(file("net"), numbers("0032"));
        open("net", code);
        run(120);
        told.clear();
        player = 1; context = 3; // joins
        CHECK(retro_unserialize(host.data(), host.size()));
        run(300);
        player = 0; context = 0; // leaves
        run(400);
        CHECK(peek(0x5e02) == 3 && told.find("not saved") != std::string::npos);
        CHECK(slurp(file("net")).substr(0, 12) == "003200000064"); // with what they had just done
        retro_reset();
        run(130);
        CHECK(peek(0x5e02) == 0x32);
        retro_unload_game();
        CHECK(slurp(file("net")).substr(0, 4) == "0032");
    }
    index_known = true;

    // Two players online: the options and the clock are the host's, so that both games stay the same byte by byte.
    {
        const char *code = "a={} function _update() for i=1,3000 do a[i%50]={i} end poke(0x4300,stat(1)*9,btn()) srand(stat(95)) poke4(0x4304,rnd()) end";
        auto online = [&](int n) { while (n--) { state(); retro_run(); } };
        open("online", code);
        context = 3;
        online(100);
        held = RETRO_DEVICE_ID_JOYPAD_B;
        const std::string from = state();
        online(150);
        const std::string to = state();
        retro_unload_game();
        context = 0;
        options = {{"yap8c_cpu", "4x"}, {"yap8c_spread", "On"}, {"yap8c_buttons", "O on B, X on A"}};
        open("online", code);
        run(77);
        usleep(1100000);
        player = 1; context = 3;
        CHECK(retro_unserialize(from.data(), from.size()));
        online(150);
        CHECK(peek(0x4301) == 32); // not swapped
        const std::string got = state();
        if (got.compare(16, 8, to, 16, 8)) std::puts("(another address: states not compared)");
        else CHECK(got == to);
        player = 0; context = 0;
        run(100);
        CHECK(peek(0x4301) == 16); // their own options again
        retro_unload_game();
        options.clear();
        held = 99;
    }

    // A state full of wrong addresses: the game starts again, tells why, and works.
    open("wrecked", "n=0 t={} function _update() n+=1 t[n%50]={n,tostr(n)} poke4(0x4300,n) end");
    {
        run(100);
        std::string state(retro_serialize_size(), 0);
        CHECK(retro_serialize(&state[0], state.size()));
        uint32_t used;
        std::memcpy(&used, &state[8], 4);
        for (size_t at = (24 + used - 40000) & ~size_t(3); at < used; at += 4) std::memset(&state[at], 0x7f, 4);
        told.clear();
        CHECK(retro_unserialize(state.data(), state.size()));
        run(200);
        CHECK(told.find("started again") != std::string::npos);
        const uint8_t *ram = static_cast<const uint8_t *>(retro_get_memory_data(RETRO_MEMORY_SYSTEM_RAM));
        const int now = ram[0x4302] | ram[0x4303] << 8;
        run(20);
        CHECK(now > 0 && (ram[0x4302] | ram[0x4303] << 8) == now + 10);
        retro_unload_game();
    }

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
    for (const char *n : {"one", "level", "late", "count", "busy", "older", "smuggled", "locked", "else", "half", "first", "g", "h", "ahead", "net"}) forget(n);
    std::remove((dir + "/srm.p8.srm").c_str());
    std::string secret = slurp(dir + "/yap8c/this-device.key");
    CHECK(secret.size() == 16 && secret != std::string(16, secret[0]));
    std::remove((dir + "/yap8c/this-device.key").c_str());
    CHECK(!rmdir((dir + "/yap8c").c_str()) && !rmdir(dir.c_str())); // nothing else was made
    retro_deinit();
    std::puts(failed ? "failed" : "ok");
    return failed != 0;
}
