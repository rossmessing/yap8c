// yap8c - Copyright (C) 2026 yap8c contributors. GPL-3.0-or-later.
// Every number here was worked out from sounds exported or played by PICO-8 0.2.7.
#include "sound.h"
#include <algorithm>
#include <cstdlib>
#include <cstring>

namespace yap8c {

static constexpr int LOUDEST = 7 * 4096, BLEND = 64, FULL = 1 << 24;

struct Sfx {
    const uint8_t *data;
    Sfx(const uint8_t *ram, int n) : data(ram + 0x3200 + (n & 63) * 68) {}
    int bits(int i) const { return data[i * 2] | data[i * 2 + 1] << 8; }
    int key(int i) const { return data[i * 2] & 63; }
    int wave(int i) const { return bits(i) >> 6 & 7; }
    int volume(int i) const { return bits(i) >> 9 & 7; }
    int effect(int i) const { return bits(i) >> 12 & 7; }
    bool custom(int i) const { return data[i * 2 + 1] & 128; }
    int filters() const { return data[64]; }
    int speed() const { return std::max<int>(data[65], 1); }
    int begin() const { return data[66] & 127; }
    int end() const { return data[67] & 127; }
    bool drawn() const { return data[66] & 128; }
    bool loops() const { return end() > begin(); }
    int length() const { return drawn() ? 1 : end() == 0 && begin() > 0 ? std::min(begin(), 32) : 32; }
};

// ---- pitch ----

static constexpr int KEY = 1 << 16; // pitches count in these parts of a key

// One octave is stored, in whole Hz, and halved or doubled for the others. Between keys it is the frequency that slides.
static int step_between(int pitch) // Instruments can go two octaves below key 0
{
    static const int hz[13] = {523, 554, 587, 622, 659, 698, 740, 784, 831, 880, 932, 984, 1046};
    pitch = std::clamp(pitch + 24 * KEY, 0, 124 * KEY);
    const int key = pitch / KEY, n = key % 12;
    const int64_t now = hz[n] * KEY + (hz[n + 1] - hz[n]) * (pitch % KEY);
    return int(now * 65536 / (int64_t(Sound::RATE) * KEY)) << key / 12 >> 5;
}
static int step_of(int key) { return step_between(key * KEY); }

// ---- waves. Each gives -32768..32767 for a place 0..65535, and is scaled by its own peak ----

static inline int triangle(uint32_t p) { p &= 65535; return int(p < 32768 ? p : 65535 - p) * 2 - 32768; }
static inline int tilted(uint32_t p, uint32_t peak) // rises until peak, then falls
{
    p &= 65535;
    return p < peak ? int(uint64_t(p) * 65535 / peak) - 32768 : int(uint64_t(65535 - p) * 65535 / (65536 - peak)) - 32768;
}

// One wave at full volume, in 16ths of an output step.
static int shape(const uint8_t *ram, const Sound::Tone &t, uint32_t p)
{
    if (t.wave >= 8) { // drawn: 64 signed samples, joined by straight lines
        const int8_t *d = reinterpret_cast<const int8_t *>(ram + 0x3200 + (t.wave - 8) * 68);
        const int i = p >> 10 & 63, f = p & 1023;
        return (d[i] * (1024 - f) + d[(i + 1) & 63] * f) * 168 >> 6;
    }
    switch (t.wave) {
    case 0: return (t.buzz ? (triangle(p) * 3 + tilted(p, 57344)) >> 2 : triangle(p)) * 16128 >> 11;
    case 1: return tilted(p, t.buzz ? 61440 : 57344) * 16128 >> 11;
    case 2: return (int(p & 65535) - 32768) * (t.buzz ? 63 : 84) >> 4;
    case 3: return (p & 65535) >= (t.buzz ? 38912u : 32768u) ? 128998 : -128998;
    case 4: return (p & 65535) >= (t.buzz ? 51200u : 45056u) ? 128998 : -128998;
    case 5: { // a tall triangle, then a short one
        const bool first = (p & 65535) < 32768;
        const int v = first ? triangle(p * 2) * 10752 >> 11 : (triangle(p * 2) * 7168 >> 11) - 57344;
        return v;
    }
    default: return 0;
    }
}

static inline uint32_t next(Sound::Wave &w)
{
    w.random ^= w.random << 13; w.random ^= w.random >> 17; w.random ^= w.random << 5;
    return w.random;
}
static inline int among(Sound::Wave &w, int range) // evenly from -range to range
{
    return int(uint64_t(next(w)) * uint32_t(range * 2 + 1) >> 32) - range;
}

static int noise(const Sound::Tone &t, Sound::Wave &w)
{
    const int key = std::min<int>(t.key, 63);
    if (t.noiz) { // a new level now and then
        const int each = 64 - key;
        if (w.left == 0 || w.left > uint32_t(each)) { w.left = uint32_t(each); w.held_was = w.held; w.held = among(w, 128998); }
        --w.left;
        if (t.dampen == 2) return w.held - (w.held - w.held_was) * int(w.left) / each; // ramps from level to level
        return w.held;
    }
    // a walk that is clipped after each sample. Quiet notes take smaller steps, which makes them duller
    int v = w.noise;
    if (w.turn++ & 1) v += among(w, (t.step + (t.buzz ? 152 : t.volume * 21 >> 12)) >> 4);
    if (!t.buzz) { // and now and then an extra leap
        static const uint8_t one_in[14] = {141, 125, 117, 106, 92, 80, 66, 50, 40, 32, 25, 19, 12, 8}; // quarters, each 5 keys
        const int a = one_in[key / 5], b = one_in[std::min(key / 5 + 1, 13)], q = a * 5 + (b - a) * (key % 5);
        if (uint64_t(next(w)) * uint32_t(q) >> 32 < 20) v += among(w, 68 + t.volume / 1024);
    }
    w.noise = std::clamp(v, -96, 95);
    static const uint8_t quieter[16] = {0, 1, 1, 2, 2, 3, 3, 4, 4, 4, 5, 5, 6, 6, 6, 7};
    return v * 21 * (80 - quieter[std::max(key - 48, 0)]);
}

// One channel for part of a tick, before filters.
static bool silent(const Sound::Tone &t, bool echoed) { return t.volume <= 0 && !t.after && !echoed; } // echoed: in the tick before, as an instrument's echo sets in late
static void synth(const uint8_t *ram, const Sound::Tone &t, Sound::Wave &w, int32_t *out, int count, bool echoed = false)
{
    if (silent(t, echoed)) { // takes the wave back to its beginning
        for (int i = 0; i < count; ++i) out[i] = 0;
        w.at = 0;
        return;
    }
    const int64_t loud = t.volume;
    if (t.wave == 6) {
        for (int i = 0; i < count; ++i) out[i] = int32_t(noise(t, w) * loud / (LOUDEST * 16));
        if (!t.noiz) w.at += uint32_t(t.step) * uint32_t(count); // the next note goes on from there. A detuned second wave waits
        return;
    }
    // Most sounds can be two waves: one, and one at half its volume.
    const bool own = t.buzz && (t.wave == 2 || t.wave == 5); // these buzz by adding a wave of another shape
    int step2 = 0, octave = 0;
    if (t.wave == 7) step2 = t.detune == 0 ? t.step * 127 / 128 : t.detune == 1 ? t.step * 250 / 256 : t.step * 508 / 256;
    else if (t.detune) {
        if (t.wave == 0) step2 = t.detune == 1 ? t.step * 193 / 256 : t.step * 3 / 2;
        else step2 = t.step * 255 >> 8, octave = t.detune - 1;
    }
    Sound::Tone u = t;
    if (t.wave == 7) u.wave = 0;
    w.at &= 65535; w.at2 &= 131071;
    const bool quieter = t.wave >= 7 || !step2;
    for (int i = 0; i < count; ++i) {
        int64_t v = shape(ram, u, w.at);
        if (step2 || own) {
            const uint32_t q = ((step2 ? w.at2 : w.at) & 131071) << octave;
            const int v2 = !own ? shape(ram, u, q) : t.wave == 2 ? ((int(q & 65535) - 32768) * 21 >> 3) + int(q * 21 >> 4) - 172032 : (q & 65535) >= 32768 ? 64512 : -64512;
            v = quieter ? (v * 2 + v2) / 3 : (v * 2 + v2) * 5 / 12;
        }
        out[i] = int32_t(v * loud / (LOUDEST * 16));
        w.at += t.step; w.at2 += step2;
    }
    if (!step2) w.at2 = w.at;
}

// ---- notes ----

// Works out one tick of a sound. Gives a silent tone when there is nothing to play.
static Sound::Tone tone_of(const uint8_t *ram, const Sound::Track &t, int shift = 0, int whole = -1, int wobble = 0) // for an instrument: a pitch to add, and the place and wobble of the sound that plays it
{
    Sound::Tone o{};
    o.wobble = int8_t(wobble);
    if (t.sfx < 0 || t.ended) return o;
    const Sfx s(ram, t.sfx);
    const int n = t.note, speed = s.speed(), sub = std::min<int>(t.sub, speed);
    if (n >= 32) return o;
    int pitch = s.key(n) * KEY, volume = s.volume(n) * 4096;
    const int f = s.filters();
    o.wave = s.wave(n);
    o.noiz = f >> 1 & 1; o.buzz = f >> 2 & 1; o.detune = f / 8 % 3; o.reverb = f / 24 % 3; o.dampen = f / 72 % 3;
    o.after = o.reverb; o.after_dampen = o.dampen;
    const int effect = s.effect(n);
    const bool part = whole >= 0;
    const uint32_t at = uint32_t(n * speed + sub); // what wobbles goes by the place in the sound, so a loop takes it back too
    switch (effect) {
    case 1:
        if (part && n && sub == speed - 1) break; // instruments arrive a tick early
        pitch = t.key_was * KEY + (s.key(n) - t.key_was) * sub * KEY / speed;
        if (at >= uint32_t(speed)) volume = t.volume_was * 4096 + (s.volume(n) - t.volume_was) * sub * 4096 / speed;
        break;
    case 2: {
        static const int8_t wave[8] = {0, 1, 2, 1, 0, -1, -2, -1};
        o.wobble += wave[(part ? uint32_t(whole) : at) / 2 & 7];
        break;
    }
    case 4: volume = volume * sub / speed; break;
    case 5: volume = volume * (speed - sub) / speed; break;
    case 6: case 7: {
        const int each = (effect == 6 ? 4 : 8) >> (speed <= 8);
        pitch = s.key((n & ~3) | (at / each & 3)) * KEY;
        break;
    }
    }
    o.pitch = pitch = pitch + shift;
    o.key = uint8_t(std::clamp(pitch / KEY, 0, 63));
    o.step = step_between(pitch) * (128 + o.wobble) >> 7;
    if (effect == 3) o.step = part ? o.step * ((speed - sub) * 256 / speed) >> 8 : o.step * (speed - sub) / speed;
    o.volume = volume;
    return o;
}

static void start(Sound::Track &t, int n, int note, int length)
{
    t = Sound::Track{};
    t.sfx = int16_t(n); t.note = uint32_t(note); t.left = int16_t(length);
    t.key_was = 24;
}

// After silence an instrument begins anew, but which one it was is still known.
// Where one sound takes over from another, or a pattern follows a pattern, it stays where it is.
static void rewind(Sound::Voice &v) { start(v.part, v.part.sfx, 0, -1); }

// Whether nothing more is to be heard of a sound that doesn't loop, so that it ends before its time. Never with an echo.
static bool only_silence(const uint8_t *ram, const Sound::Track &t, const Sfx &s, bool echo)
{
    if (echo || s.filters() / 24 % 3) return false;
    int last = 0;
    // A slide down to silence can be heard, and so counts, after a note that sounds or at the very beginning, and so do more slides after it.
    for (int i = 0, sounds = 1; i < s.length(); ++i) if ((sounds = s.volume(i) || (s.effect(i) == 1 && sounds))) last = i + 1;
    if (!last) return true;
    const bool rings = s.custom(last - 1) && Sfx(ram, s.wave(last - 1)).filters() / 24 % 3; // an instrument with an echo
    return t.note * uint32_t(s.speed()) + t.sub >= uint32_t(last * s.speed() + (rings ? 2 : 0));
}

// Moves a sound on by a tick. The last sounding note of a sound that doesn't loop ends it.
static void advance(const uint8_t *ram, Sound::Track &t, bool stops_early, bool echo = false)
{
    if (t.sfx < 0 || t.ended) return;
    const Sfx s(ram, t.sfx);
    ++t.ticks;
    if (t.speed != s.speed()) { // a cart changed it: the place to be is worked out afresh
        if (t.speed) { const uint32_t at = t.note * t.speed + t.sub; t.note = at / uint32_t(s.speed()); t.sub = uint8_t(at % uint32_t(s.speed())); }
        t.speed = uint8_t(s.speed());
    }
    const bool past = s.loops() && !t.released && t.note >= uint32_t(s.end()); // begun after its loop: a tick later it is at the start of that
    if (past) { t.key_was = uint8_t(s.begin() ? s.key(int(t.note & 31)) : 24); t.note = uint32_t(s.begin()); t.sub = 0; if (t.left > 0) t.late = 1; return; }
    if (t.left == 1 && t.late && t.sub + 2 >= s.speed()) { t.ended = 1; return; } // but it ends in time
    if (++t.sub < s.speed()) { if (stops_early && !s.loops() && only_silence(ram, t, s, echo)) t.ended = 1; return; }
    t.sub = 0;
    if (t.note < 32) { t.key_was = uint8_t(s.key(int(t.note))); t.volume_was = uint8_t(s.volume(int(t.note))); }
    ++t.note;
    if (t.left > 0 && --t.left == 0) { t.ended = 1; return; }
    if (s.loops()) {
        if (!t.released && t.note >= uint32_t(s.end()) && !(t.note = uint32_t(s.begin()))) t.key_was = 24; // as at the start
        return;
    }
    if (stops_early && only_silence(ram, t, s, echo)) t.ended = 1;
    if (!t.full && t.note >= uint32_t(s.length())) t.ended = 1;
}

// ---- channels ----

// What a voice sounds like in this tick
static Sound::Tone voice_tone(const uint8_t *ram, Sound::Voice &c, const Sound::Track *track)
{
    Sound::Tone now{};
    if (track) now = tone_of(ram, *track);
    if (track && !track->ended && track->note < 32) {
        const Sfx s(ram, track->sfx);
        const int note = int(track->note), n = s.wave(note), key = s.key(note), effect = s.effect(note);
        c.last_key = uint8_t(key); c.last_volume = uint8_t(s.volume(note));
        if (!s.custom(note)) start(c.part, n, 0, -1); // the number is what counts, whether of a wave or an instrument
        else if (const Sfx d(ram, n); d.drawn()) { now.wave = uint8_t(8 + n); if (d.data[65] & 1) now.step = now.wobble ? step_between(now.pitch) / 2 * (128 + now.wobble) >> 7 : now.step / 2; } // an octave lower
        else {
            // The instrument carries on when the pitch stays the same, or slides. Effect 3 swaps that.
            if (track->ticks == 0) c.part_key = note ? uint8_t(s.key(note - 1)) : 255;
            bool again = c.part.sfx != n;
            if (!again && track->sub == 0)
                again = c.part.ended || effect == 4 || (effect == 3 ? c.part_key == key : effect != 1 && c.part_key != key);
            if (again) start(c.part, n, 0, -1);
            else { advance(ram, c.part, false); if (c.part.ended && track->sub == 0) start(c.part, n, 0, -1); }
            Sound::Tone o = tone_of(ram, c.part, now.pitch - 24 * KEY, note * s.speed() + track->sub, now.wobble);
            o.after = now.reverb; o.after_dampen = now.dampen; o.part_dampen = o.dampen;
            const int64_t loud = int64_t(o.volume) * now.volume;
            o.volume = loud < LOUDEST * 3 / 2 ? 0 : int(loud / LOUDEST); // a wave stands still until it can be heard
            o.buzz |= now.buzz; o.noiz |= now.noiz;
            o.detune = std::max(o.detune, now.detune); o.reverb = std::max(o.reverb, now.reverb); o.dampen = std::max(o.dampen, now.dampen);
            now = o;
        }
        c.part_key = uint8_t(key);
    }
    return now;
}

// The sounds a channel is playing, or null. The music is not heard while a sound of the cart's own plays, but goes on,
// and comes back when that begins its last tick.
void Sound::play(const uint8_t *ram, Channel &c, const Track *sfx, const Track *music, int number, int32_t *out)
{
    bool covered = sfx;
    if (sfx) { Track after = *sfx; advance(ram, after, true); covered = !after.ended; }
    std::memset(out, 0, sizeof *out * TICK);
    bool off[2] = {};
    const int strong = ram[0x5f41] >> number & 1 ? 2 : ram[0x5f41] >> (number + 4) & 1; // an echo switched on by the cart
    if (sfx) c.heard = 0;
    else if (music) c.heard = 1;
    for (int i = 0; i < 2; ++i) {
        Voice &v = c.voices[i];
        const Track *track = i ? music : sfx;
        Tone now = voice_tone(ram, v, track);
        if (!track && v.tone.volume <= 0 && !v.tone.reverb) { v.tone = now; continue; }
        const bool echoed = track && (strong || (v.tone.reverb && track->ticks));
        // each tick takes over from the one before it
        int32_t before[BLEND], one[TICK] = {};
        Wave old = v.wave;
        old.random ^= 0x9e3779b9;
        if (!old.random) old.random = 1;
        synth(ram, v.tone, old, before, BLEND);
        if (track) synth(ram, now, v.wave, one, TICK, echoed);
        else { // between sounds the wave waits where the last one faded out. A silent note takes it back to the beginning.
            if (v.tone.volume > 0) { v.wave.at = old.at; v.wave.at2 = old.at2; }
            now.reverb = now.after = v.tone.after; // an instrument's own ends with it
        }
        off[i] = track && silent(now, echoed);
        for (int k = 0; k < BLEND; ++k) one[k] = (before[k] * (BLEND - k) + one[k] * k) / BLEND;
        v.tone = now;
        if (i && covered) continue;
        for (int k = 0; k < TICK; ++k) out[k] += i && fade != FULL ? int32_t(int64_t(one[k]) * fade >> 24) : one[k];
    }
    const Tone &now = c.voices[c.heard].tone;

    const bool quiet = off[c.heard]; // not even the echo is heard then
    const int reverb = strong ? strong : now.reverb;
    static const uint8_t slower[4] = {1, 2, 4, 16}; // 1 leaves the sound as it is
    const int heavy = ram[0x5f43] >> number & 17, own = std::max(now.after_dampen, c.damped); // that of an instrument comes and goes a tick late
    const int dampen = slower[heavy ? (heavy & 1) * 2 + (heavy >> 4) : now.wave == 6 && now.noiz && own == 2 ? 0 : own];
    const auto echo = [&](int far) { return far && !quiet ? c.echo[(c.echo_at + 732 - 366 * far) % 732] / 2 : 0; };
    for (int i = 0; i < TICK; ++i) { // an echo comes and goes as notes do
        const int e = echo(reverb);
        int v = out[i] + (i < BLEND && reverb != c.echoed ? (echo(c.echoed) * (BLEND - i) + e * i) / BLEND : e);
        v = c.damp[0] = c.damp[0] + (v - c.damp[0]) / dampen;
        c.echo[c.echo_at] = int16_t(std::clamp(v, -32768, 32767));
        c.echo_at = (c.echo_at + 1) % 732;
        out[i] = v;
    }
    c.echoed = uint8_t(reverb); if (sfx || music) c.damped = now.part_dampen; // and stays when the sound has ended
}

// Anything above three quarters of full volume is squeezed almost flat.
static inline int limit(int v)
{
    const int m = std::min(std::abs(v), 32767);
    const int k = m > 24576 ? 24576 + (m - 24576) / 126 : m;
    return v < 0 ? -k : k;
}

void Sound::tick(const uint8_t *ram, int32_t *out, bool paused)
{
    int32_t one[TICK];
    std::memset(out, 0, sizeof one);
    if (paused) return;
    if (pattern >= 0) advance_music(ram);
    for (int i = 0; i < 4; ++i) {
        Channel &c = channels[i];
        const bool own = c.sfx.sfx >= 0 && !c.sfx.ended;
        const bool song = pattern >= 0 && c.music.sfx >= 0 && !c.music.ended;
        const int slow = ram[0x5f40] >> i & 17;
        const bool repeat = slow & 1 && c.half;
        if (repeat) for (int k = 0; k < TICK; ++k) one[k] = c.rest[(k + 1) / 2];
        else {
            play(ram, c, own ? &c.sfx : nullptr, song ? &c.music : nullptr, i, one);
            if (slow & 1) {
                for (int k = 0; k <= TICK / 2; ++k) c.rest[k] = int16_t(std::clamp(one[TICK / 2 + k], -32768, 32767));
                for (int k = TICK - 1; k >= 0; --k) one[k] = one[k / 2];
            }
        }
        c.half = slow & 1 && !repeat;
        const int crush = ram[0x5f42] >> i & 17;
        for (int k = 0; k < TICK; ++k) {
            int v = one[k];
            if (crush) v = crush & 1 ? v / 4096 * 4096 : v & ~4095;
            out[k] += limit(v);
        }
        if (c.half) continue; // this tick takes twice as long
        if (own) { advance(ram, c.sfx, true, ram[0x5f41] >> i & 17); if (c.sfx.ended) c.sfx.sfx = -1; }
        if (pattern >= 0) advance(ram, c.music, false);
    }
    if (pattern >= 0) { ++pattern_ticks; next_pattern(ram); }
}

// Sound a cart makes by itself: 5512.5 samples a second.
int Sound::streamed(bool smooth)
{
    if (pcm_part == 0) {
        if (pcm_count) { pcm_now = (pcm[pcm_from] - 128) * 256; pcm_from = (pcm_from + 1) % sizeof pcm; --pcm_count; pcm_part = 4; }
        else pcm_now = 0;
    }
    if (pcm_part) --pcm_part;
    const int v = smooth ? (pcm_now + pcm_was) / 2 : pcm_now;
    pcm_was = pcm_now;
    return v;
}

int Sound::write(const uint8_t *ram, int from, int count)
{
    count = std::min<int>(count, int(sizeof pcm - pcm_count));
    for (int i = 0; i < count; ++i) pcm[(pcm_from + pcm_count++) % sizeof pcm] = ram[(from + i) & 0xffff];
    return count;
}

// ---- music ----

void Sound::start_pattern(const uint8_t *ram, int n)
{
    int looping = 0, once = 0;
    const uint8_t *p = ram + 0x3100 + n * 4;
    for (int i = 0; i < 4 && n >= 0 && n < 64; ++i) {
        if (p[i] & 64) continue;
        const Sfx s(ram, p[i]);
        if (s.loops()) looping = std::max(looping, 32 * s.speed());
        else if (!once) once = s.length() * s.speed();
    }
    pattern_ticks = 0;
    pattern_length = once ? once : looping;
    if (!pattern_length) {
        pattern = -1; mask = 0;
        for (Channel &c : channels) c.music.sfx = -1;
        return;
    }
    pattern = n;
    for (int i = 0; i < 4; ++i) {
        if (p[i] & 64 || channels[i].lost) channels[i].music.sfx = -1;
        else { start(channels[i].music, p[i] & 63, 0, -1); channels[i].music.full = 1; }
    }
}

void Sound::advance_music(const uint8_t *ram)
{
    if (fade_step) {
        fade += fade_step;
        if (fade <= 0) { pattern = -1; mask = 0; for (Channel &c : channels) c.music.sfx = -1; return; }
        if (fade >= FULL) { fade = FULL; fade_step = 0; }
    }
}

void Sound::next_pattern(const uint8_t *ram)
{
    if (pattern_ticks < pattern_length) return;
    const uint8_t *p = ram + 0x3100;
    int n = pattern;
    ++played;
    if (p[n * 4 + 2] & 128) n = -1;
    else if (p[n * 4 + 1] & 128) while (n > 0 && !(p[n * 4] & 128)) --n;
    else ++n;
    start_pattern(ram, n);
}

void Sound::music(const uint8_t *ram, int n, int fade_ms, int reserve)
{
    const int step = fade_ms > 0 ? std::max<int>(1, int(int64_t(FULL) * TICK * 1000 / RATE / fade_ms)) : 0;
    if (n < 0 || n > 63) {
        if (pattern < 0) { fade = fade_step = 0; return; }
        if (step) fade_step = -std::max<int>(1, int(int64_t(fade) * step >> 24)); // takes all of the time, from wherever it is
        else { pattern = -1; mask = 0; fade = fade_step = 0; for (Channel &c : channels) c.music.sfx = -1; }
        return;
    }
    for (Channel &c : channels) c.lost = 0;
    played = 0; mask = reserve & 15;
    if (!step) fade = FULL;
    else if (fade != FULL || fade_step) fade = 0; // music that plays, or ended by itself, at full volume leaves nothing to fade in
    fade_step = fade == FULL ? 0 : step;
    if (pattern < 0) for (Channel &c : channels) rewind(c.voices[1]);
    start_pattern(ram, n & 63);
}

// ---- what carts ask for ----

int Sound::sfx(const uint8_t *ram, int n, int channel, int offset, int length)
{
    if (n > 63 || channel > 3) return -1;
    if (n < -2) n = 0;
    bool was[4];
    for (int i = 0; i < 4; ++i) was[i] = channels[i].sfx.sfx >= 0;
    if (n >= 0) for (int i = 0; i < 4; ++i) { // one of each at a time, and the music is the one that gives way
        Channel &c = channels[i];
        if (channel != -2 && c.sfx.sfx == n) c.sfx.sfx = -1;
        if (pattern >= 0 && c.music.sfx == n) { c.music.sfx = -1; c.lost = 1; mask &= ~(1u << i); }
    }
    if (n < 0 || channel == -2) {
        for (int i = 0; i < 4; ++i) {
            if (channel >= 0 && i != channel) continue;
            Track &t = channels[i].sfx;
            if (n >= 0 && t.sfx != n) continue;
            if (n == -2) t.released = 1; else t.sfx = -1;
        }
        return -1;
    }
    if (channel < 0) {
        auto open = [&](int i) { return !(mask >> i & 1); };
        for (int i = 0; i < 4 && channel < 0; ++i) if (open(i) && channels[i].sfx.sfx < 0 && (pattern < 0 || channels[i].music.sfx < 0)) channel = i;
        for (int i = 0; i < 4 && channel < 0; ++i) if (open(i) && channels[i].sfx.sfx < 0) channel = i;
        int best = 256;
        if (channel < 0) for (int i = 0; i < 4; ++i) if (open(i)) {
            const int speed = Sfx(ram, channels[i].sfx.sfx).speed();
            if (speed <= best) { best = speed; channel = i; }
        }
        if (channel < 0) return -1;
    }
    if (!was[channel]) rewind(channels[channel].voices[0]);
    Track &t = channels[channel].sfx;
    start(t, n, std::clamp(offset, 0, 31), length > 0 ? length : -1);
    const Voice &v = channels[channel].voices[0];
    if (t.note) { t.key_was = v.last_key; t.volume_was = v.last_volume; } // in the middle, a slide goes on from what was played before
    return channel;
}

int Sound::stat(const uint8_t *ram, int n) const
{
    if (n >= 16 && n < 26) n += 30; // the old numbers for the same things
    if (n == 26) { // but this one follows the first sound of the music
        for (const Channel &c : channels) if (pattern >= 0 && c.music.sfx >= 0) return int(c.music.note) * Sfx(ram, c.music.sfx).speed() + c.music.sub;
        return pattern < 0 ? -1 : 0;
    }
    if (n >= 46 && n <= 53) {
        const Channel &c = channels[(n - 46) & 3];
        const Track *t = c.sfx.sfx >= 0 ? &c.sfx : pattern >= 0 && c.music.sfx >= 0 && !c.music.ended ? &c.music : nullptr;
        return !t ? -1 : n < 50 ? t->sfx : int(t->note);
    }
    switch (n) {
    case 54: return pattern;
    case 55: return pattern < 0 ? -1 : played;
    case 56:
        for (const Channel &c : channels) if (pattern >= 0 && c.music.sfx >= 0) return int(pattern_ticks);
        return pattern < 0 ? -1 : 0; // all its channels went to the cart's own sounds
    case 57: return pattern >= 0;
    }
    return -1;
}

void Sound::reset()
{
    std::memset(static_cast<void *>(this), 0, sizeof *this);
    for (Channel &c : channels) {
        c.sfx.sfx = c.music.sfx = c.voices[0].part.sfx = c.voices[1].part.sfx = -1;
        for (Voice &v : c.voices) v.wave.random = 0x12345678 + uint32_t(&c - channels) * 0x1234567 + uint32_t(&v - c.voices) * 0x7654321;
    }
    pattern = -1; block_at = TICK;
    channels[0].voices[0].wave.at = channels[0].voices[0].wave.at2 = 26049; // where PICO-8's own sound at the start leaves it
}

void Sound::render(const uint8_t *ram, int16_t *out, int count, bool paused)
{
    while (count-- > 0) {
        if (block_at == TICK) {
            int32_t all[TICK];
            tick(ram, all, paused);
            for (int i = 0; i < TICK; ++i) block[i] = int16_t(limit(all[i]));
            block_at = 0;
        }
        *out++ = int16_t(std::clamp(block[block_at++] + (paused ? 0 : streamed(!(ram[0x5f36] & 0x20))), -32767, 32767));
        ++samples;
    }
}

} // namespace yap8c
