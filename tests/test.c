/* In-memory arithmetic tests. No media files, audio device or system clock. */
#include "leaf_clock.h"
#include "leaf_pcm.h"
#ifndef TEST_FREESTANDING
#include <stdio.h>
#endif

#define ONE (1u << 23)
#define CHECK(condition)                                                                       \
    do {                                                                                       \
        if (!(condition))                                                                      \
            return __LINE__;                                                                   \
    } while (0)
static LeafPair bus[LEAF_FRAMES];
static uint32_t words[2048];

static int check_voice(void) {
    static const int8_t samples[] = {-4, 1, 5, 6};
    LeafVoice voice = {.source = samples, .length = 4, .step = ONE, .left = 3, .right = 2};
    leaf_clear(bus, 8);
    CHECK(!leaf_voice(bus, 8, &voice, 0, 0, 1));
    CHECK(voice.pos == 4 && bus[0].l == -12 && bus[0].r == -8);
    CHECK(bus[3].l == 18 && bus[4].r == 0);
    voice.pos = 3;
    voice.reverse = 1;
    CHECK(!leaf_voice(bus, 4, &voice, 0, 0, 1));
    CHECK(bus[0].l == 6 && bus[3].r == 4);
    voice.reverse = 0;
    voice.looping = 1;
    voice.loop = 1;
    voice.pos = 2;
    voice.step = ONE / 2;
    leaf_clear(bus, 8);
    CHECK(leaf_voice(bus, 5, &voice, 0, 0, 1));
    CHECK(bus[0].l == 15 && bus[1].l == 15 && bus[2].l == 18 && bus[4].r == 2);
    CHECK(voice.pos == 1 && voice.frac == ONE / 2);
    LeafVoice silent = voice;
    voice.step = silent.step = 7 * ONE + ONE / 4;
    CHECK(leaf_voice(bus, 3, &silent, 0, 0, 0));
    CHECK(bus[0].l == 15);
    CHECK(leaf_voice(bus, 3, &voice, 0, 0, 1));
    CHECK(voice.pos == silent.pos && voice.frac == silent.frac && voice.pos == 2);
    voice.loop = 4;
    CHECK(!leaf_voice(bus, 3, &voice, 0, 0, 1));
    voice.loop = 1;
    voice.step = 0;
    CHECK(!leaf_voice(bus, 3, &voice, 0, 0, 1));
    return 0;
}

static int check_delta(void) {
    static const int8_t delta[16] = {[1] = 3, [2] = -4};
    static const int8_t two[66] = {[0] = 7, [1] = 0x21, [33] = 12};
    static const int8_t other[33] = {-12};
    LeafCache cache = {0};
    LeafVoice voice = {.source = two, .length = 128, .step = ONE, .left = 1, .compressed = 1};
    leaf_clear(bus, 66);
    CHECK(!leaf_voice(bus, 1, &voice, 0, delta, 1));
    CHECK(!leaf_voice(bus, 1, &voice, &cache, 0, 1));
    CHECK(leaf_voice(bus, 66, &voice, &cache, delta, 1));
    CHECK(bus[0].l == 7 && bus[1].l == 10 && bus[2].l == 6);
    CHECK(bus[63].l == 6 && bus[64].l == 12 && cache.block == 1);
    voice.pos = 0;
    voice.source = other;
    voice.length = 64;
    CHECK(leaf_voice(bus, 1, &voice, &cache, delta, 1) && bus[0].l == -5);
    voice.pos = 0;
    voice.source = two;
    CHECK(leaf_voice(bus, 1, &voice, &cache, delta, 1) && bus[0].l == 2);
    return 0;
}

static int check_chip(void) {
    static const uint8_t wave[16] = {0x1f};
    LeafChip pulse = {0}, table = {0}, noise = {0};
    leaf_clear(bus, 32);
    leaf_chip(bus, 8, &pulse, 0, 1u << 21, 2, 2, 0, 0);
    CHECK(bus[3].l == 16 && bus[4].l == -16 && pulse.phase == 0);
    leaf_chip(bus, 32, &table, 2, 1u << 19, 0, 0, 1, wave);
    CHECK(bus[0].r == -7 && bus[1].r == 7 && bus[2].r == -8);
    leaf_chip(bus, 32, &noise, 3, 1u << 24, 0, 1, 0, 0);
    CHECK(noise.noise != 0 && noise.noise != 0x7fff && bus[0].l == 8);
    return 0;
}

static int check_output(void) {
    LeafOutput out = {0};
    LeafStats stats = {0};
    leaf_clear(bus, LEAF_FRAMES);
    words[0] = 9;
    CHECK(!leaf_output(&out, bus, 0, words, 8, &stats));
    CHECK(!leaf_output(&out, bus, 2, words, 2049, &stats));
    CHECK(!leaf_output(&out, bus, LEAF_FRAMES + 1, words, 2, &stats));
    CHECK(words[0] == 9 && !stats.frames);
    bus[1] = (LeafPair){400, -400};
    CHECK(leaf_output(&out, bus, 2, words, 4, &stats) == 4);
    CHECK(!words[0] && (int16_t)words[1] == 100 && (int16_t)(words[1] >> 16) == -100);
    CHECK(stats.frames == 4 && stats.active == 3 && stats.peak == 200);
    out = (LeafOutput){0};
    bus[0] = (LeafPair){100000, -100000};
    CHECK(leaf_output(&out, bus, 1, words, 1, &stats) == 1);
    CHECK(stats.clips == 2 && stats.peak == 31000);
    CHECK((int16_t)words[0] == 31000 && (int16_t)(words[0] >> 16) == -31000);
    for (unsigned i = 0; i < 12; ++i)
        CHECK(leaf_output(&out, bus, 1, words, 512, &stats) == 512);
    CHECK(out.dc_l <= 255 && out.dc_l >= 0 && out.dc_r == 0);
    leaf_clear(bus, LEAF_FRAMES);
    out = (LeafOutput){0};
    stats = (LeafStats){0};
    uint32_t fraction = 0;
    for (unsigned i = 0; i < 600; i++) {
        unsigned count = leaf_next_block(&fraction);
        CHECK(count == 369 || count == 370);
        CHECK(leaf_output(&out, bus, 224, words, count, &stats) == count);
    }
    CHECK(stats.frames == (600ull * 22050 * 4389 >> 18) && !stats.peak && !stats.active);
    return 0;
}

int platform_tests(void);
int pace_tests(void);
int test_all(void) {
    int r = check_voice();
    if (!r)
        r = check_delta();
    if (!r)
        r = check_chip();
    if (!r)
        r = check_output();
    if (!r)
        r = platform_tests();
    if (!r)
        r = pace_tests();
    return r;
}
#ifndef TEST_FREESTANDING
int main(void) {
    int line = test_all();
    if (line)
        fprintf(stderr, "Failed on line %d\n", line);
    else
        puts("PASS audio, cadence, input, presentation, dirty rows, RTC and save recovery");
    return line != 0;
}
#endif
