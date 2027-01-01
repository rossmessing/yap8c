// yap8c - Copyright (C) 2026 yap8c contributors. GPL-3.0-or-later.
// The sound chip: four channels playing the sounds and music found in a cart's memory.
// All of it is plain data that lives in the machine's block, and all of it is done with
// whole numbers, so that every device plays, saves and replays exactly the same sound.
#pragma once
#include <cstdint>

namespace yap8c {

struct Sound {
    static constexpr int RATE = 22050, TICK = 183; // samples a second, and in one tick of a sound

    struct Tone {               // what one channel should sound like during one tick
        int32_t step;           // how far the wave moves each sample, 65536 being all of it
        int32_t volume;         // 7 * 4096 is the loudest
        int32_t pitch;          // the note, in parts of a key (KEY in sound.cpp), before vibrato
        int32_t wobble;         // vibrato, in 128ths
        uint8_t wave;           // 0..7, or 8 + n for the waveform drawn in sound n
        uint8_t key, buzz, detune, noiz, reverb, dampen;
        uint8_t after, after_dampen; // the filters of the sound itself, without its instrument. They stay when it has ended
        uint8_t part_dampen;    // of the instrument
    };
    struct Wave {               // where each channel's waves have got to
        uint32_t at, at2;
        int32_t noise, held, held_was;
        uint32_t left, random, turn;
    };
    struct Track {              // a sound being played
        int16_t sfx;            // -1 for none
        int16_t left;           // notes still to play, or -1 for no limit
        uint8_t sub, released, ended, full; // full: plays all its notes, whatever its length
        uint32_t note;          // goes on past 32, in silence, once a loop is released
        uint8_t key_was, volume_was, speed;
        uint8_t late;           // jumped into its loop after one tick
        uint32_t ticks;         // since it started
    };
    struct Voice {
        Track part;             // the sound used as an instrument
        uint8_t part_key;
        uint8_t last_key, last_volume; // of the note played last
        Tone tone;
        Wave wave;
    };
    struct Channel {
        Track sfx, music;
        Voice voices[2];        // for sfx, which is heard first, and for music, which goes on unheard meanwhile
        uint8_t heard, half;
        uint8_t lost;           // to the cart's own sounds: the music stays away until it starts again
        int16_t rest[TICK / 2 + 1]; // for half speed: what the next tick will repeat
        int32_t damp[2];
        uint8_t echoed, damped; // the echo of the tick before, and the dampening of its instrument
        uint32_t echo_at;
        int16_t echo[732];
    };
    Channel channels[4];

    int32_t pattern, played;    // music: -1 when none
    uint32_t pattern_ticks, pattern_length, mask;
    int32_t fade, fade_step;    // 1 << 24 is full volume

    static constexpr int PCM_FULL = 256;
    uint8_t pcm[8192];          // audio written with serial(0x808)
    uint32_t pcm_from, pcm_count, pcm_part;
    int32_t pcm_now, pcm_was;

    int16_t block[TICK];        // the tick being handed out
    uint32_t block_at;
    uint32_t samples;

    void reset();
    int sfx(const uint8_t *ram, int n, int channel, int offset, int length); // the channel, or -1
    void music(const uint8_t *ram, int pattern, int fade_ms, int mask);
    int write(const uint8_t *ram, int from, int count); // adds to pcm, returns how many fit
    void render(const uint8_t *ram, int16_t *out, int count, bool paused);
    int stat(const uint8_t *ram, int n) const; // 46..57

    void tick(const uint8_t *ram, int32_t *out, bool paused); // one tick of all channels, added up
    void play(const uint8_t *ram, Channel &c, const Track *sfx, const Track *music, int number, int32_t *out);

private:
    int streamed(bool smooth);
    void start_pattern(const uint8_t *ram, int n);
    void advance_music(const uint8_t *ram);
    void next_pattern(const uint8_t *ram);
};

} // namespace yap8c
