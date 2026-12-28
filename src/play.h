// yap8c - Copyright (C) 2026 yap8c contributors. GPL-3.0-or-later.
// A recorded play: the buttons the cart saw at each moment of its own clock, and all else that a second
// run needs to go the same way. tools/replay.py plays them again, here and in PICO-8.
#pragma once
#include "machine.h"
#include <cstdio>
#include <cstring>
#include <map>
#include <sstream>
#include <string>
#include <vector>

namespace yap8c {
struct Play {
    struct Press { uint32_t time; uint8_t down[2]; };  // from this time on, in 60ths of a second
    struct Check { uint32_t time, picture; };          // to find out whether a second run went the same way
    using Saves = std::map<std::string, std::string>;
    static constexpr uint32_t EVERY = 300;

    std::string cart;
    uint32_t seed = 0, end = 0;
    bool whole = true; // false: a loaded state skipped part of it
    Saves saves;       // cartdata() name, and the bytes it had at the start
    std::vector<Press> presses;
    std::vector<Check> checks;

    template<typename C> static uint32_t picture(const C &c) // a Core, or what Box shows of one
    {
        uint32_t h = 2166136261u;
        for (int i = 0; i < 0x2000; ++i) h = (h ^ c.ram[0x6000 + i]) * 16777619u;
        return h;
    }

    // Rewind, run-ahead and loaded states turn the clock back; what came after is then played anew.
    template<typename C> void see(const C &c, const uint8_t *buttons)
    {
        const uint32_t now = c.time60;
        while (!presses.empty() && presses.back().time >= now) presses.pop_back();
        while (!checks.empty() && checks.back().time >= now) checks.pop_back();
        if (end && now > end + 2) whole = false;
        end = now;
        const uint8_t none[2] = {0, 0}, *was = presses.empty() ? none : presses.back().down;
        if (std::memcmp(was, buttons, 2)) presses.push_back({now, {buttons[0], buttons[1]}});
        if (now / EVERY != (checks.empty() ? 0 : checks.back().time / EVERY)) checks.push_back({now, picture(c)});
    }

    std::string text() const
    {
        char line[64];
        std::snprintf(line, sizeof line, "\nseed %08x\n", unsigned(seed));
        std::string out = "yap8c play 1\ncart " + cart + line;
        for (auto &s : saves) {
            out += "save " + s.first + " ";
            for (char b : s.second) { std::snprintf(line, sizeof line, "%02x", uint8_t(b)); out += line; }
            out += "\n";
        }
        for (auto &p : presses) { std::snprintf(line, sizeof line, "press %u %u %u\n", unsigned(p.time), p.down[0], p.down[1]); out += line; }
        for (auto &k : checks) { std::snprintf(line, sizeof line, "check %u %08x\n", unsigned(k.time), unsigned(k.picture)); out += line; }
        std::snprintf(line, sizeof line, "end %u\n", unsigned(end));
        return out + line;
    }

    bool parse(const std::string &text)
    {
        std::istringstream in(text);
        std::string line, word, name, hex;
        if (!std::getline(in, line) || line != "yap8c play 1") return false;
        *this = Play();
        while (std::getline(in, line)) {
            std::istringstream l(line);
            unsigned a = 0, b = 0, c = 0;
            l >> word;
            if (word == "cart") cart = line.substr(5);
            else if (word == "seed" && l >> std::hex >> a) seed = a;
            else if (word == "press" && l >> a >> b >> c) presses.push_back({a, {uint8_t(b), uint8_t(c)}});
            else if (word == "check" && l >> a >> std::hex >> b) checks.push_back({a, b});
            else if (word == "end" && l >> a) end = a;
            else if (word == "save" && l >> name >> hex) {
                std::string &s = saves[name];
                for (size_t i = 0; i + 1 < hex.size(); i += 2) s += char(std::strtoul(hex.substr(i, 2).c_str(), nullptr, 16));
                s.resize(Machine::SAVED);
            }
        }
        return end > 0;
    }
};
} // namespace yap8c
