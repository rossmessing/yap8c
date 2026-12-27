// yap8c - Copyright (C) 2026 yap8c contributors. GPL-3.0-or-later.
// yap8c_replay cart play          : plays a recording (src/play.h) again, and tells where it stops going the same way
// yap8c_replay --free cart play   : only the saved numbers and the length come from the recording, for a cart that
//                                   brings its own buttons (tools/replay.py). Prints "pic HASH TICK" for each new
//                                   picture, as sdl_watch.c does. PICS=file FROM=n COUNT=n keeps some whole.
// The third number leaves out the places where PICO-8 puts dots of its own: see replay.py.
// yap8c_replay --show cart play   : both
#include "play.h"
#include "api.h"
#include "palette32.h"
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <memory>
using namespace yap8c;
static bool slurp(const std::string &p, std::string &out)
{
    std::ifstream f(p, std::ios::binary);
    if (!f) return false;
    out.assign(std::istreambuf_iterator<char>(f), {});
    return true;
}
int main(int argc, char **argv)
{
    const bool free = argc > 1 && !std::strcmp(argv[1], "--free");
    const bool show = free || (argc > 1 && !std::strcmp(argv[1], "--show"));
    if (show) { ++argv; --argc; }
    if (argc < 3) return 2;
    const std::string path = argv[1], folder = path.substr(0, path.find_last_of('/') + 1);
    std::string data, text, error;
    Cart cart;
    Play play;
    auto read = [&](const std::string &name, std::string &out) { return read_beside(folder, name, out); };
    if (!slurp(path, data) || !parse_cart(data, path.substr(folder.size()), read, cart, error)) { std::fprintf(stderr, "load: %s\n", error.c_str()); return 1; }
    if (!slurp(argv[2], text) || !play.parse(text)) { std::fprintf(stderr, "not a recording: %s\n", argv[2]); return 1; }
    auto m = std::make_unique<Machine>();
    m->read = read;
    m->find_saved = [&](const std::string &name, uint8_t *bytes) {
        const auto at = play.saves.find(name);
        if (at == play.saves.end()) return Machine::Found::NO;
        std::memcpy(bytes, at->second.data(), Machine::SAVED);
        return Machine::Found::YES;
    };
    if (!m->load(cart)) { std::fprintf(stderr, "error: %s\n", m->error.c_str()); return 1; }
    Core &c = m->core();
    seed_random(c, play.seed);
    size_t next = 0, check = 0, wrong = 0;
    uint8_t down[2] = {0, 0};
    // KEYS=file: for each press, how many new pictures came since the one before, which picture is up, for how many
    // milliseconds it has been, and the buttons. So sdl_watch.c can press at the same moment, however slow a
    // frame was. PICO-8 reads the buttons shortly before or after it shows the last frame, so what counts is the one before that,
    // and a moment that is clear of both.
    std::FILE *keys = std::getenv("KEYS") ? std::fopen(std::getenv("KEYS"), "w") : nullptr;
    uint32_t updates = 0, fresh = 0, hash = 0;
    if (!free) m->seen = [&](uint8_t *buttons) {
        const size_t was = next;
        ++updates;
        while (next < play.presses.size() && play.presses[next].time <= c.time60) std::memcpy(down, play.presses[next++].down, 2);
        if (next != was && keys) {
            std::fprintf(keys, "%u %08x %u %u\n", unsigned(fresh), unsigned(hash), unsigned(c.fps == 60 ? (updates - 1) * 1000 / 60 + 3 : (updates - 1) * 1000 / 30 + 13), down[0] & 63);
            fresh = 0;
        }
        std::memset(buttons, 0, 8);
        std::memcpy(buttons, down, 2);
        if (check < play.checks.size() && play.checks[check].time <= c.time60) {
            const auto &k = play.checks[check++];
            if ((k.time != c.time60 || k.picture != Play::picture(c)) && !wrong++) std::printf("different from %.1f seconds on\n", k.time / 60.);
        }
    };
    std::FILE *pics = std::getenv("PICS") ? std::fopen(std::getenv("PICS"), "wb") : nullptr;
    const int from = std::getenv("FROM") ? std::atoi(std::getenv("FROM")) : 0, count = std::getenv("COUNT") ? std::atoi(std::getenv("COUNT")) : 1 << 30;
    std::FILE *sound = std::getenv("SOUND") ? std::fopen(std::getenv("SOUND"), "wb") : nullptr; // 16 bits, 22050 Hz
    static uint8_t last[128 * 128];
    int shown = 0;
    // Slow frames take longer than the cart's clock says, so there is time to spare.
    for (uint32_t tick = 0; c.time60 < play.end && !c.finished && tick < play.end * 8 + 600; ++tick) {
        m->tick();
        if (sound) std::fwrite(c.heard, sizeof c.heard[0], c.heard_count, sound);
        std::fwrite(m->output.data(), 1, m->output.size(), stdout);
        m->output.clear();
        if (!show) continue;
        uint16_t px[128 * 128];
        uint8_t now[128 * 128];
        m->video(px, 128);
        for (int i = 0; i < 128 * 128; ++i) now[i] = nearest(px[i] >> 11 << 3, (px[i] >> 5 & 63) << 2, (px[i] & 31) << 3);
        const bool same = shown && !std::memcmp(now, last, sizeof now);
        if (!same) { updates = 0; ++fresh; hash = 2166136261u; for (uint8_t p : now) hash = (hash ^ p) * 16777619u; }
        if (same) continue;
        std::memcpy(last, now, sizeof now);
        uint32_t h = 2166136261u, d = h;
        for (int i = 0; i < 128 * 128; ++i) { h = (h ^ now[i]) * 16777619u; if (i & 6 || i >> 7 & 3) d = (d ^ now[i]) * 16777619u; }
        std::printf("pic %08x %u %08x\n", unsigned(h), unsigned(tick), unsigned(d));
        if (pics && shown >= from && shown - from < count) std::fwrite(now, 1, sizeof now, pics);
        ++shown;
    }
    if (pics) std::fclose(pics);
    if (sound) std::fclose(sound);
    if (keys) std::fclose(keys);
    if (!m->error.empty()) std::printf("error: %s\n", m->error.c_str());
    if (!show) std::printf("%s: %zu of %zu checks the same, %.1f of %.1f seconds\n", play.cart.c_str(), check - wrong, play.checks.size(), c.time60 / 60., play.end / 60.);
    return wrong || c.time60 < play.end;
}
