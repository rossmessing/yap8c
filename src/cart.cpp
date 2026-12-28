// yap8c - Copyright (C) 2026 yap8c contributors. GPL-3.0-or-later.
// The decompressors follow zepto8 by Sam Hocevar (WTFPL).
#include "cart.h"
#include "charset.h"
#include "files.h"
#include "lodepng.h"
#include <algorithm>
#include <cstring>
#include <utility>
#include <vector>

namespace yap8c {

bool read_beside(const std::string &folder, const std::string &name, std::string &data)
{
    if (name.empty() || name[0] == '/' || name[0] == '\\' || name.find('\0') != std::string::npos) return false;
#ifdef _WIN32
    if (name.find(':') != std::string::npos) return false; // another drive
#endif
    for (size_t at = 0; at < name.size(); ) {
        const size_t end = std::min(name.find_first_of("/\\", at), name.size());
        if (name.compare(at, end - at, "..") == 0) return false;
        at = end + 1;
    }
    return read_file(folder + name, data, 4 << 20) == Read::OK;
}

static constexpr size_t ROM = 0x8000, CODE = ROM - Cart::DATA;

static std::string unpack_pxa(const uint8_t *in)
{
    const size_t length = in[4] << 8 | in[5], bits = std::min<size_t>(in[6] << 8 | in[7], CODE) * 8;
    size_t pos = 64;
    auto get = [&](int n) {
        uint32_t v = 0;
        for (int i = 0; i < n && pos < bits; ++i, ++pos) v |= uint32_t(in[pos >> 3] >> (pos & 7) & 1) << i;
        return v;
    };
    uint8_t recent[256];
    for (int i = 0; i < 256; ++i) recent[i] = uint8_t(i);
    std::string out;
    while (out.size() < length && pos < bits) {
        if (get(1)) {
            int n = 4;
            while (n < 16 && get(1)) ++n; // the 0 that ends this is always there
            const uint32_t at = get(n) + (1u << n) - 16;
            if (at > 255) break;
            const uint8_t ch = recent[at];
            std::memmove(recent + 1, recent, at);
            recent[0] = ch;
            if (!ch) break;
            out.push_back(char(ch));
            continue;
        }
        const int n = get(1) ? get(1) ? 5 : 10 : 15;
        const size_t back = get(n) + 1;
        if (n == 10 && back == 1) { // a run of plain bytes
            while (uint32_t ch = get(8)) out.push_back(char(ch));
            continue;
        }
        size_t len = 3;
        for (uint32_t k = 7; k == 7 && pos < bits; len += k) k = get(3);
        if (back > out.size()) break;
        while (len--) out.push_back(out[out.size() - back]);
    }
    return out;
}

static std::string unpack_old(const uint8_t *in)
{
    static const char table[] = "\n 0123456789abcdefghijklmnopqrstuvwxyz!#%(){}[]<>+=/*:;.,~_";
    const size_t length = in[4] << 8 | in[5];
    std::string out;
    for (size_t i = 8; i + 1 < CODE && out.size() < length; ++i) {
        if (in[i] < 0x3c) { out += in[i] ? table[in[i] - 1] : char(in[i + 1]); i += !in[i]; continue; }
        const size_t back = (in[i] - 0x3c) * 16 + (in[i + 1] & 15);
        size_t len = in[i + 1] / 16 + 2;
        ++i;
        if (back && back <= out.size()) while (len--) out += out[out.size() - back];
    }
    out.resize(std::strlen(out.c_str()));
    // PICO-8 used to append this for old versions, sometimes without the line break before it.
    const size_t junk = out.rfind("if(_update60)_update=function()");
    if (junk != std::string::npos && out.find('\n', junk) == std::string::npos) out.resize(junk);
    return out;
}

static void from_rom(const uint8_t *rom, Cart &out)
{
    std::memcpy(out.rom, rom, Cart::DATA);
    const uint8_t *c = rom + Cart::DATA;
    if (!std::memcmp(c, "\0pxa", 4)) out.code = unpack_pxa(c);
    else if (!std::memcmp(c, ":c:\0", 4)) out.code = unpack_old(c);
    else out.code.assign(reinterpret_cast<const char *>(c), std::find(c, c + CODE, uint8_t(0)) - c);
}

static std::string from_utf8(const std::string &s)
{
    static const auto table = [] { // by first byte, the longest first
        std::vector<std::vector<std::pair<std::string, char>>> t(256);
        for (int i = 0; i < 256; ++i) if (UTF8[i][0]) t[uint8_t(UTF8[i][0])].emplace_back(UTF8[i], char(i));
        for (auto &v : t) std::stable_sort(v.begin(), v.end(), [](const auto &a, const auto &b) { return a.first.size() > b.first.size(); });
        return t;
    }();
    std::string out;
    for (size_t i = 0; i < s.size(); ) {
        if (!(s[i] & 0x80)) { out += s[i++]; continue; }
        size_t n = 0;
        for (const auto &one : table[uint8_t(s[i])])
            if (!s.compare(i, one.first.size(), one.first)) { n = one.first.size(); out += one.second; break; }
        if (!n && !s.compare(i, 3, "\xef\xb8\x8f")) n = 3; // a stray "show as emoji" mark
        if (!n) out += s[i], n = 1;
        i += n;
    }
    return out;
}

static std::vector<std::string> split_lines(const std::string &s)
{
    std::vector<std::string> out;
    for (size_t i = 0; i < s.size(); ) {
        size_t e = s.find('\n', i);
        if (e == std::string::npos) e = s.size();
        out.push_back(s.substr(i, e - i));
        if (!out.back().empty() && out.back().back() == '\r') out.back().pop_back();
        i = e + 1;
    }
    return out;
}

static bool include(const std::string &line, const ReadFile &read, std::string &code, size_t &total, std::string &error)
{
    std::string file = line.substr(9);
    while (!file.empty() && std::isspace(uint8_t(file.back()))) file.pop_back();
    while (!file.empty() && std::isspace(uint8_t(file.front()))) file.erase(0, 1);
    int tab = -1;
    const size_t colon = file.rfind(':');
    if (colon != std::string::npos) { tab = std::atoi(file.c_str() + colon + 1); file.resize(colon); }
    std::string data;
    Cart other;
    if (!read || !read(file, data)) { error = "missing file: " + file; return false; }
    if ((total += data.size() + 1000) > 64 << 20) { error = "too many includes: " + file; return false; }
    if (!parse_cart(data, file, nullptr, other, error)) return false;
    std::string text = other.code;
    for (; tab > 0 && !text.empty(); --tab) {
        const size_t at = text.find("\n-->8");
        text = at == std::string::npos ? "" : text.substr(std::min(text.size(), text.find('\n', at + 1)));
    }
    if (tab >= 0) text = text.substr(0, text.find("\n-->8"));
    if (code.size() + text.size() > 8 << 20) { error = "too much code: " + file; return false; }
    code += text;
    if (code.empty() || code.back() != '\n') code += '\n';
    return true;
}

static int digit(char c)
{
    return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : 0;
}

static bool from_text(const std::string &data, const ReadFile &read, Cart &out, std::string &error, bool plain)
{
    for (int i = 0; i < 0x100; ++i) out.rom[0x3100 + i] = uint8_t(0x41 + i % 4);
    for (int i = 0; i < 64; ++i) out.rom[0x3200 + i * 68 + 65] = i ? 16 : 1; // speed of an empty sound
    std::string section = plain ? "__lua__" : "";
    int row = 0;
    size_t included = 0; // bytes
    for (const std::string &line : split_lines(data)) {
        if (!plain && line.size() > 4 && line[0] == '_' && line[1] == '_' && line.find_last_not_of("_abcdefghijklmnopqrstuvwxyz") == std::string::npos &&
            !line.compare(line.size() - 2, 2, "__")) { section = line; row = 0; continue; }
        if (section == "__lua__") {
            if (!line.compare(0, 9, "#include ")) { if (!include(line, read, out.code, included, error)) return false; }
            else out.code += from_utf8(line) + "\n";
            continue;
        }
        const int n = int(line.size());
        auto byte = [&](int i) { return i + 1 < n ? digit(line[size_t(i)]) << 4 | digit(line[size_t(i + 1)]) : 0; };
        if (section == "__gfx__" && row < 128)
            for (int i = 0; i < 128 && i + 1 < n; i += 2)
                out.rom[row * 64 + i / 2] = uint8_t(digit(line[size_t(i)]) | digit(line[size_t(i + 1)]) << 4);
        else if (section == "__gff__" && row < 2)
            for (int i = 0; i < 128; ++i) out.rom[0x3000 + row * 128 + i] = uint8_t(byte(i * 2));
        else if (section == "__map__" && row < 32)
            for (int i = 0; i < 128; ++i) out.rom[0x2000 + row * 128 + i] = uint8_t(byte(i * 2));
        else if (section == "__sfx__" && row < 64) {
            uint8_t *s = out.rom + 0x3200 + row * 68;
            for (int i = 0; i < 4 && i * 2 + 1 < n; ++i) s[64 + i] = uint8_t(byte(i * 2));
            for (int i = 0; i < 32 && 8 + i * 5 + 4 < n; ++i) {
                const char *p = &line[size_t(8 + i * 5)];
                const int wave = digit(p[2]);
                const int note = (byte(8 + i * 5) & 63) | (wave & 7) << 6 | (digit(p[3]) & 7) << 9 | (digit(p[4]) & 7) << 12 | (wave >> 3) << 15;
                s[i * 2] = uint8_t(note);
                s[i * 2 + 1] = uint8_t(note >> 8);
            }
        }
        else if (section == "__music__" && row < 64 && n >= 11)
            for (int i = 0; i < 4; ++i)
                out.rom[0x3100 + row * 4 + i] = uint8_t((byte(3 + i * 2) & 0x7f) | (byte(0) >> i & 1) << 7);
        ++row;
    }
    return true;
}

bool parse_cart(const std::string &data, const std::string &name, const ReadFile &read, Cart &out, std::string &error)
{
    out = Cart();
    out.name = name;
    const uint8_t *p = reinterpret_cast<const uint8_t *>(data.data());
    if (!data.compare(0, 4, "\x89PNG")) {
        std::vector<uint8_t> px;
        unsigned w = 0, h = 0;
        lodepng::State png;
        png.decoder.read_text_chunks = 0;
        if (lodepng_inspect(&w, &h, &png, p, data.size()) || w != 160 || h != 205 || // before it is unpacked
            lodepng::decode(px, w, h, png, p, data.size()) || w != 160 || h != 205) {
            error = name + " is not a PICO-8 cartridge image";
            return false;
        }
        std::vector<uint8_t> rom(ROM);
        for (size_t i = 0; i < ROM; ++i) {
            const uint8_t *c = &px[i * 4];
            rom[i] = uint8_t((c[3] & 3) << 6 | (c[0] & 3) << 4 | (c[1] & 3) << 2 | (c[2] & 3));
        }
        from_rom(rom.data(), out);
        return true;
    }
    const size_t bom = !data.compare(0, 3, "\xef\xbb\xbf") ? 3 : 0;
    if (!data.compare(bom, 16, "pico-8 cartridge")) return from_text(data.substr(bom), read, out, error, false);
    if (data.size() >= ROM && data.size() <= ROM + 0x100) { from_rom(p, out); return true; }
    if (data.find('\0') == std::string::npos && !data.empty() && name.size() > 4 && !name.compare(name.size() - 4, 4, ".lua"))
        return from_text(data.substr(bom), read, out, error, true);
    error = name + " is not a PICO-8 cartridge";
    return false;
}

} // namespace yap8c
