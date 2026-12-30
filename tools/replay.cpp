// yap8c - Copyright (C) 2026 yap8c contributors. GPL-3.0-or-later.
// yap8c_replay cart play          : plays a recording (src/play.h) again, and tells where it stops going the same way
// yap8c_replay --free cart play   : only the saved numbers and the length come from the recording, for a cart that
//                                   brings its own buttons (tools/replay.py). Prints "pic HASH TICK HASH SAMPLES" for each new
//                                   picture, as sdl_watch.c does. PICS=file FROM=n COUNT=n keeps some whole.
// The third number leaves out the places where PICO-8 puts dots of its own: see replay.py.
// yap8c_replay --show cart play   : both
// When the cart loads others, the times of the recording go on from cart to cart. READ=file lists what it asked for.
#include "play.h"
#include "api.h"
#include "palette32.h"
#include <cstdlib>
#include <ctime>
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
    std::FILE *asked = std::getenv("READ") ? std::fopen(std::getenv("READ"), "w") : nullptr;
    auto read = [&](const std::string &name, std::string &out) {
        if (asked) std::fprintf(asked, "%s\n", name.c_str());
        return read_beside(folder, name, out);
    };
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
    m->keep_saved = [&](const std::string &name, const uint8_t *bytes) { // for the next cart of the same game
        play.saves[name].assign(reinterpret_cast<const char *>(bytes), Machine::SAVED);
        return true;
    };
    if (!m->load(cart)) { std::fprintf(stderr, "error: %s\n", m->error.c_str()); return 1; }
    Core &c = m->core();
    seed_random(c, play.seed);
    if (show) c.mouse_x = -21; // where PICO-8 thinks the mouse is, when sdl_watch.c runs it
    if (const char *n = std::getenv("NOISE")) for (auto &h : c.sound.channels) for (auto &v : h.voices) v.wave.random ^= uint32_t(std::atoi(n)) * 0x9e3779b9u; // other random numbers in the sound
    size_t next = 0, check = 0, wrong = 0;
    uint8_t down[2] = {0, 0}, stale[2] = {0, 0}; // stale: down since before this cart started, which it does not see
    // KEYS=file: for each press, how many new pictures came since the one before, which picture is up, for how many
    // milliseconds it has been, and the buttons. So sdl_watch.c can press at the same moment, however slow a
    // frame was. PICO-8 reads the buttons shortly before or after it shows the last frame, so what counts is the one before that,
    // and a moment that is clear of both. A frame of PICO-8 takes 33.58 ms on the clock of sdl_watch.c. A minus: this picture was also there a moment ago, so the number must be right.
    std::FILE *keys = std::getenv("KEYS") ? std::fopen(std::getenv("KEYS"), "w") : nullptr;
    // STEPS=file: the buttons at each update, for a cart that prints a line "u ..." at every one.
    const char *steps = std::getenv("STEPS");
    std::vector<int> step;
    size_t printed = 0; // such lines, before those still in m->output
    auto lines = [&] {
        size_t n = 0;
        for (size_t i = 0; i < m->output.size(); i = m->output.find('\n', i) + 1) {
            n += !m->output.compare(i, 2, "u ");
            if (m->output.find('\n', i) == std::string::npos) break;
        }
        return n;
    };
    uint32_t updates = 0, fresh = 0, hash = 0, earlier[2] = {}; // the two pictures before
    const bool mask = std::getenv("MASK"); // leave out the corner where PICO-8 shows a disc while it changes carts
    uint32_t before = 0, last_time = 0; // how long the earlier carts played, and this one
    uint32_t pressed_at = 0;
    bool quiet = false; // no presses before the next cart shows something: PICO-8 needs longer to get there
    auto now60 = [&] {
        if (c.time60 < last_time) { before += last_time; std::memcpy(stale, down, 2); quiet = true; pressed_at = 0; }
        return before + (last_time = c.time60);
    };
    if (!free) m->seen = [&](uint8_t *buttons) {
        const size_t was = next;
        const uint32_t time = now60();
        ++updates;
        // In a slow frame PICO-8 updates several times at once, and no press can come in between. When it only
        // presses keys, one more frame between two presses makes sure that it sees both.
        const bool wait = show && !free && (quiet || c.stepped > 1 || c.ticks - pressed_at < (c.fps == 60 ? 2 : 4));
        while (!wait && next < play.presses.size() && play.presses[next].time <= time) std::memcpy(down, play.presses[next++].down, 2);
        if (next != was) pressed_at = c.ticks;
        if (next != was && keys) {
            std::fprintf(keys, "%s%u %08x %u %u\n", fresh > 1 && hash == earlier[1] ? "-" : "", unsigned(fresh), unsigned(hash), unsigned((updates - 1) * (c.fps == 60 ? 16.79 : 33.58) + (c.fps == 60 ? 3 : 13)), down[0] & 63);
            fresh = 0;
        }
        if (steps) step.resize(printed + lines() + 1, step.empty() ? 0 : step.back()), step.back() = down[0] & 63;
        std::memset(buttons, 0, 8);
        for (int p = 0; p < 2; ++p) buttons[p] = down[p] & ~(stale[p] &= down[p]);
        if (check < play.checks.size() && play.checks[check].time <= time) {
            const auto &k = play.checks[check++];
            if ((k.time != time || k.picture != Play::picture(c)) && !wrong++) std::printf("different from %.1f seconds on\n", k.time / 60.);
        }
    };
    std::FILE *pics = std::getenv("PICS") ? std::fopen(std::getenv("PICS"), "wb") : nullptr;
    const int from = std::getenv("FROM") ? std::atoi(std::getenv("FROM")) : 0, count = std::getenv("COUNT") ? std::atoi(std::getenv("COUNT")) : 1 << 30;
    std::FILE *sound = std::getenv("SOUND") ? std::fopen(std::getenv("SOUND"), "wb") : nullptr; // 16 bits, 22050 Hz
    const bool channels = std::getenv("CHANNELS"); // print what each plays, its own sound and the music, when it changes
    std::string channels_were;
    static uint8_t last[128 * 128];
    int shown = 0;
    size_t played = 0; // samples
    // Slow frames take longer than the cart's clock says, so there is time to spare.
    for (uint32_t tick = 0; now60() < play.end && !c.finished && tick < play.end * 8 + 600; ++tick) {
        m->tick();
        if (sound) std::fwrite(c.heard, sizeof c.heard[0], c.heard_count, sound);
        played += size_t(c.heard_count);
        if (channels) {
            std::string now = "pattern " + std::to_string(c.sound.pattern) + " fade " + std::to_string(c.sound.fade >> 20);
            for (const auto &h : c.sound.channels) now += " | " + std::to_string(h.sfx.sfx) + " " + std::to_string(h.music.sfx) + (h.music.ended ? "x" : "");
            if (now != channels_were) std::printf("channels %zu %.2f s: %s\n", played, double(played) / 22050, now.c_str());
            channels_were = now;
        }
        std::fwrite(m->output.data(), 1, m->output.size(), stdout);
        if (steps) printed += lines();
        m->output.clear();
        if (!show) continue;
        uint16_t px[128 * 128];
        uint8_t now[128 * 128];
        m->video(px, 128);
        for (int i = 0; i < 128 * 128; ++i) now[i] = nearest(px[i] >> 11 << 3, (px[i] >> 5 & 63) << 2, (px[i] & 31) << 3);
        if (mask) for (int i = 0; i < 16 * 16; ++i) now[i / 16 * 128 + i % 16] = 0;
        const bool same = shown && !std::memcmp(now, last, sizeof now);
        if (!same) { quiet = false; updates = 0; ++fresh; earlier[1] = earlier[0]; earlier[0] = hash; hash = 2166136261u; for (uint8_t p : now) hash = (hash ^ p) * 16777619u; }
        if (same) continue;
        std::memcpy(last, now, sizeof now);
        uint32_t h = 2166136261u, d = h;
        for (int i = 0; i < 128 * 128; ++i) { h = (h ^ now[i]) * 16777619u; if (i & 6 || i >> 7 & 3) d = (d ^ now[i]) * 16777619u; }
        std::printf("pic %08x %u %08x %zu\n", unsigned(h), unsigned(tick), unsigned(d), played);
        if (pics && shown >= from && shown - from < count) std::fwrite(now, 1, sizeof now, pics);
        ++shown;
    }
    if (pics) std::fclose(pics);
    if (sound) std::fclose(sound);
    if (keys) std::fclose(keys);
    if (std::FILE *f = steps ? std::fopen(steps, "w") : nullptr) { for (int s : step) std::fprintf(f, "%d\n", s); std::fclose(f); }
    if (asked) std::fclose(asked);
    if (!m->error.empty()) std::printf("error: %s\n", m->error.c_str());
    if (!show) std::printf("%s: %zu of %zu checks the same, %.1f of %.1f seconds\n", play.cart.c_str(), check - wrong, play.checks.size(), now60() / 60., play.end / 60.);
    return wrong || now60() < play.end;
}

// Some games show the date, so with DATE, in seconds since 1970, it is that day again. This takes the place of the C library's.
#ifndef _WIN32
extern "C" time_t time(time_t *to)
{
    timespec now;
    clock_gettime(CLOCK_REALTIME, &now);
    static const time_t first = now.tv_sec, day = std::getenv("DATE") ? time_t(std::atoll(std::getenv("DATE"))) : first;
    const time_t t = day + (now.tv_sec - first);
    if (to) *to = t;
    return t;
}
#endif

