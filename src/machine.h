// yap8c - Copyright (C) 2026 yap8c contributors. GPL-3.0-or-later.
#pragma once
#include "timing.h"
#include "arena.h"
#include "cart.h"
#include "draw.h"
#include "sound.h"
#include <functional>
#include <map>
#include <string>
#include <vector>

struct lua_State;

namespace yap8c {

// Everything that must survive a save state. Lives at the start of the block.
struct Core {
    Arena arena;          // must be first
    lua_State *L;         // main state
    lua_State *cart;      // coroutine the cart runs in
    uint32_t ticks;       // 60 Hz host frames
    uint32_t frames;      // frames the cart has presented
    uint32_t dropped;     // host frames lost to the cart being over budget
    uint32_t finished;    // cart returned or failed
    uint32_t wait;        // host frames left before the cart may continue
    uint32_t spent;       // host frames used by the frame being made
    uint32_t share;       // ... which are always a multiple of this
    uint32_t late, unshown; // frames left to show at the end of their time; is one waiting for that?
    uint32_t fps;         // 30 or 60
    uint32_t load;        // cycles used by the last presented frame
    uint32_t boost;       // 1 is real speed. More gives slow carts extra CPU.
    uint32_t spread;      // 1: do a frame's work bit by bit, for slow devices
    uint32_t swapped;     // 1: O on RetroPad B and X on A. Here because two players online have to agree
    uint32_t used, paid;  // host frames worked for this frame, and how many its budget covers
    uint32_t steps;       // updates in this frame: 2 when the last one ran over
    uint32_t looped, since; // has the frame loop drawn yet; where the first frame's work is counted from
    uint32_t stepped, flips, heavy, again;     // updates done so far in this frame
    uint32_t mark;        // cycle count when the latest update began
    uint32_t loop_start;  // what PICO-8 charges once, between the cart's own code and its first update
    uint32_t time60;      // cart time, in 60ths of a second
    int64_t clock;        // the real time, in seconds since 1970
    int32_t zone;         // seconds to add for the local time
    uint32_t seed;        // what the random numbers of the next cart are made from
    int32_t tline_bits;   // tline(n): bits of a map position that are for less than a pixel
    uint32_t quit;        // the cart asked to be closed
    uint32_t request;     // what the cart asked the machine to do
    uint32_t saving;      // cartdata() was called, with this name
    char save_name[65];
    uint32_t waiting;     // numbers of names the cart has left, on their way to the disk
    struct { char name[65]; uint8_t bytes[256]; } left[4];
    uint32_t paused, cursor, menu_was;
    uint32_t menu_due, menu_held; // the cart is seeing a start press; ticks start has been down
    uint32_t holding;     // the picture stays that of the cart before, until this one shows its own
    uint32_t held[8][8];  // twice the updates until btnp next says yes, and 1 more if it does now. 0: the button is up
    uint8_t input[8], pending[8], buttons[8]; // now, since last update, seen by the cart
    uint8_t stale[8]; // down since before the cart started: it doesn't see these until they are let go, as in PICO-8
    uint8_t keys[32];     // keyboard keys that are down, a bit for each SDL scan code
    char typed[32];       // characters the cart has not read yet
    uint32_t typed_count;
    int32_t mouse_x, mouse_y, mouse_buttons, mouse_wheel;
    char menu[6][20];
    char name[128], next[128], param[256], crumb[128];
    Sound sound;
    int16_t heard[(Sound::RATE + 59) / 60]; // what this host frame sounds like
    uint32_t heard_count;
    uint8_t rom[Cart::DATA];        // cstore() changes it, so it belongs here
    uint8_t shown[0x2000];          // the last presented screen
    uint8_t shown_regs[0x80];       // and the registers that affect its look
    TextState text;                 // what print() was doing when it paused
#ifdef YAP8C_GUARD                      // check_fuzz.sh looks if anything was written around the cart's memory
    uint8_t before[YAP8C_GUARD];
#endif
    alignas(16) uint8_t ram[RAM_SIZE];
#ifdef YAP8C_GUARD
    uint8_t behind[YAP8C_GUARD];
#endif
};

class Machine {
public:
    static constexpr uint32_t CYCLES_PER_SECOND = timing::CYCLES_PER_SECOND;

    Machine();
    ~Machine();
    Machine(const Machine &) = delete;
    Machine &operator=(const Machine &) = delete;

    bool load(const std::string &lua_source); // code only
    bool load(const Cart &cart, const std::string &param = "", const std::string &crumb = "");
    void set_spread(bool on) { m_core->spread = on; }
    bool own_clock = true; // false: the clock goes on from where it stands in the block, for two players online
    void tick();                              // one 60 Hz host frame, then see video() and core().heard

    size_t state_size() const;                // bytes save() needs right now
    static size_t state_size_max();
    // Bytes written, 0 on failure. "Numbered" states are the same, byte by byte, in every process that went the same way.
    size_t save(void *out, size_t capacity, bool numbered = false) const;
    bool restore(const void *in, size_t size);     // leaves the machine alone on failure
    static bool other_version(const void *state, size_t size); // whether that is why
    // For src/box, which copies states by itself: whether one with this first part, a Core, is good. If so, it has to follow.
    bool accept(const char *block, uint32_t used);

    Core &core() { return *m_core; }
    const Core &core() const { return *m_core; }
    uint32_t cycles() const;
    uint32_t budget() const { return CYCLES_PER_SECOND / m_core->fps * m_core->boost; }
    uint32_t thirtieth() const { return CYCLES_PER_SECOND / 30 * m_core->boost; }

    void type(int character); // from a keyboard
    void press(int player, uint8_t buttons) { m_core->input[player & 7] = buttons; }
    void video(uint16_t *rgb565, size_t pitch_in_pixels) const; // 128 x 128
    void set_boost(uint32_t times);

    // Where the 256 bytes behind each cartdata() name are kept: in memory, unless the host sets these.
    // The cart's changes stay in the block at first, so that states, rewind and run-ahead can take them
    // back, and are written a second later.
    static constexpr size_t SAVED = 256;
    enum class Found { NO, YES, FAILED }; // FAILED: there is something, which must not be replaced
    std::function<Found(const std::string &name, uint8_t *bytes)> find_saved;
    std::function<bool(const std::string &name, const uint8_t *bytes)> keep_saved;
    // Called whenever the cart is about to be given new buttons, which it may change: play.h
    std::function<void(uint8_t *buttons)> seen;
    void store_now();     // before closing
    void forget_saves();  // the numbers are someone else's: drop them

    // For the cart-facing functions.
    static const char *save_name_error(const std::string &name) // null if PICO-8 takes it
    {
        if (name.empty()) return "bad cart data id";
        for (char c : name)
            if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_' || c == '-')) return "cart data id: bad char";
        return nullptr;
    }
    bool open_save(const std::string &name);
    void sample(bool clock = true);        // time and buttons, once per update
    bool fetch(const std::string &name, Cart &out);

    ReadFile read;        // how to reach files next to the cart
    uint32_t seed = 0;    // 0 gives the same random numbers every time

    std::string output;   // printh
    std::string error;

private:
    void boot();
    bool start(const std::string &code);
    void present();
    void run();
    void listen();
    void open_menu();
    void run_menu();
    void fail(const std::string &message);
    void change_cart();
    struct Kept { Found found = Found::NO; uint8_t bytes[SAVED] = {}; };
    Kept &kept(const std::string &name);
    bool changed(const std::string &name, const uint8_t *bytes);
    bool store(const std::string &name, const uint8_t *bytes);
    void leave_save();
    void store_soon();
    void store_before(const char *block);
    bool good_block(const char *block, uint32_t used) const;
    std::map<std::string, Kept> m_kept;     // what the disk has, as far as we know
    Kept m_spare;                           // for names beyond the most we keep
    uint32_t m_since = 0, m_next = 0;       // ticks: when the first unwritten change was seen, and when writing is allowed
    bool m_unwritten = false;
    Cart m_cart;
    Core *m_core;
    void number(char *block, size_t used, bool back) const;
    std::vector<const void *> m_static; // code and constants the heap points at
    std::vector<std::pair<uint64_t, size_t>> m_numbers; // the same, sorted, with their places
};

} // namespace yap8c
