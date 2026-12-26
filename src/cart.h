// yap8c - Copyright (C) 2026 yap8c contributors. GPL-3.0-or-later.
#pragma once
#include <cstdint>
#include <functional>
#include <string>

namespace yap8c {

struct Cart {
    static constexpr size_t DATA = 0x4300;
    uint8_t rom[DATA] = {};   // sprites, map, flags, music and sound
    std::string code;         // in PICO-8's own character set
    std::string name;         // file name, without its folder
};

// Reads a file that sits next to the cart. Used for #include and multi-cart games.
using ReadFile = std::function<bool(const std::string &name, std::string &data)>;

// Reads a cart or script in `folder`, or in a folder below it. Names come from carts, which may
// come from strangers: anything that leads elsewhere, isn't a plain file or is too big is refused.
bool read_beside(const std::string &folder, const std::string &name, std::string &data);

// Accepts .p8, .p8.png, .p8.rom and .lua, told apart by content.
bool parse_cart(const std::string &data, const std::string &name, const ReadFile &read, Cart &out, std::string &error);

} // namespace yap8c
