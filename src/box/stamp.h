// yap8c - Copyright (C) 2026 yap8c contributors. GPL-3.0-or-later.
// A stamp that only someone with the secret can make: 8 bytes out of any number of them. Quick, because rewind needs one per frame.
#pragma once
#include <cstdint>
#include <cstring>
#include <vector>

namespace yap8c {

class Stamp {
public:
    static constexpr size_t SECRET = 16;
    explicit Stamp(const uint8_t *secret)
    {
        std::memcpy(m_key, secret, SECRET);
        for (uint64_t i = 0; i < WORDS / 2; ++i) { const uint64_t v = sip(&i, 1); std::memcpy(m_mask + i * 2, &v, 8); }
    }

    // This is how UMAC works: each kilobyte becomes 8 bytes by the NH function, which is little more than a multiplication for each 8
    // bytes. SipHash-2-4 makes the stamp out of those. HEAD goes in as it is.
    uint64_t make(uint64_t head, const void *data, size_t size) const
    {
        std::vector<uint64_t> sums = {1ull << 63, head, size}; // the first tells them from what the constructor asks for
        sums.reserve(3 + size / CHUNK + 1);
        const char *p = static_cast<const char *>(data);
        for (; size >= CHUNK; p += CHUNK, size -= CHUNK) sums.push_back(nh(p));
        if (size) {
            char last[CHUNK] = {};
            std::memcpy(last, p, size);
            sums.push_back(nh(last));
        }
        return sip(sums.data(), sums.size());
    }

private:
    static constexpr size_t WORDS = 256, CHUNK = WORDS * 4;
    uint64_t nh(const char *p) const
    {
        uint64_t sum = 0;
        for (size_t i = 0; i < WORDS; i += 8) {
            uint32_t v[8];
            std::memcpy(v, p + i * 4, sizeof v);
            for (size_t k = 0; k < 4; ++k) sum += uint64_t(v[k] + m_mask[i + k]) * uint32_t(v[k + 4] + m_mask[i + k + 4]);
        }
        return sum;
    }
    static uint64_t turn(uint64_t v, int n) { return v << n | v >> (64 - n); }
    uint64_t sip(const uint64_t *words, size_t count) const
    {
        uint64_t a = m_key[0] ^ 0x736f6d6570736575ull, b = m_key[1] ^ 0x646f72616e646f6dull, c = m_key[0] ^ 0x6c7967656e657261ull, d = m_key[1] ^ 0x7465646279746573ull;
        auto round = [&] {
            a += b; b = turn(b, 13) ^ a; a = turn(a, 32); c += d; d = turn(d, 16) ^ c;
            a += d; d = turn(d, 21) ^ a; c += b; b = turn(b, 17) ^ c; c = turn(c, 32);
        };
        for (size_t i = 0; i <= count; ++i) {
            const uint64_t w = i < count ? words[i] : uint64_t(count * 8) << 56;
            d ^= w; round(); round(); a ^= w;
        }
        c ^= 0xff;
        for (int i = 0; i < 4; ++i) round();
        return a ^ b ^ c ^ d;
    }
    uint64_t m_key[2];
    uint32_t m_mask[WORDS];
};

} // namespace yap8c
