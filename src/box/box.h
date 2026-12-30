// yap8c - Copyright (C) 2026 yap8c contributors. GPL-3.0-or-later.
// A Machine that lives in a box: to the RetroArch side it looks like one, but after loading a save state from elsewhere
// nothing in it can reach anything outside its own memory. There is only one, because its memory has a fixed place.
#pragma once
#include "front.h"
#include "../machine.h"
#include "stamp.h"
#include <functional>
#include <memory>
#include <string>

namespace yap8c {

class Box {
public:
    struct Seen : Front {
        uint8_t *ram = nullptr;
        int16_t heard[(Sound::RATE + 59) / 60];
    };
    using Found = Machine::Found;
    static constexpr size_t SAVED = Machine::SAVED;

    // The cart's file. False if it can't be read, and `error` says why. A cart with mistakes in its code is fine: the screen shows them.
    bool open(const std::string &name, const std::string &data);
    void close();
    static uint32_t build();       // the same for all builds with the same machine
    void reset();                  // starts the cart again
    void tick();
    void type(int character);
    void press(int player, uint8_t buttons) { m_seen.input[player & 7] = buttons; }
    const uint16_t *picture() const { return m_picture; } // 128 x 128, RGB565
    void set_boost(uint32_t times) { m_seen.boost = times; }
    void set_spread(bool on) { m_seen.spread = on; }
    void store_now();
    void forget_saves();

    size_t state_size() const;
    static size_t state_size_max();
    // How a state shows that it was made here, by someone who has the secret. Any other one is taken as well, but from then on
    // everything that the machine does is checked, until the cart is started again.
    enum class Proof {
        NONE,  // it doesn't, because it has to be the same on two devices
        STAMP, // with a stamp that only fits this state
        HOST,  // the host says so: the state never left this process
    };
    size_t save(void *out, size_t capacity, Proof proof = Proof::STAMP) const;
    bool restore(const void *in, size_t size, Proof proof = Proof::STAMP);
    bool checked() const { return m_checked; }
    static bool other_version(const void *state, size_t size);

    Seen &core() { return m_seen; }
    const Seen &core() const { return m_seen; }

    bool restarted = false;        // it broke, and tick() started it again. For telling the player
    bool careful = false;          // checks everything from the start, not only after a state from elsewhere
    bool own_clock = true;
    uint32_t seed = 0;
    ReadFile read;
    std::function<Found(const std::string &name, uint8_t *bytes)> find_saved;
    std::function<bool(const std::string &name, const uint8_t *bytes)> keep_saved;
    std::function<void(uint8_t *buttons)> seen;
    std::function<bool(uint8_t *secret)> secret; // Stamp::SECRET random bytes, always the same on this device. Asked for once
    std::string output, error;

private:
    template<typename F> bool enter(F f);
    bool start();
    void look();
    void give();
    Seen m_seen;
    std::string m_name, m_data;
    uint16_t m_picture[128 * 128] = {};
    const Stamp *stamp() const;
    mutable std::unique_ptr<Stamp> m_stamp;
    mutable bool m_asked = false;
    bool m_foreign = false; // has loaded a state from elsewhere since the start
    bool m_checked = false; // else it runs without checks
    bool m_loaded = false; // a state, since the start
    bool m_open = false;
    bool m_broke = false;  // it tried what it can't do, or didn't end. The next tick() starts the cart again
    uint32_t m_since = 0;  // ticks since the start
    friend struct Outside;
};

} // namespace yap8c
