#include "leaf.h"
#include "leaf_pace.h"
#include "leaf_rows.h"

#define CHECK(x)                                                                               \
    do {                                                                                       \
        if (!(x))                                                                              \
            return 2000 + __LINE__;                                                            \
    } while (0)
static unsigned input_calls, presents, audio;
static void step(void *unused, uint16_t k) {
    (void)unused;
    (void)k;
    input_calls++;
}
static void paint(void *unused, uint32_t *p) {
    (void)unused;
    ++p[0];
}
static void present(void *unused, const uint32_t *p) {
    (void)unused;
    (void)p;
    ++presents;
}
static void tick(void *unused) {
    (void)unused;
    ++audio;
}
static int cadence(void) {
    LeafPacer clock;
    uint32_t start = 0xfffffff0u;
    leaf_pacer_reset(&clock, start, 240);
    CHECK(!leaf_present_due(&clock, start + 239, 1));
    CHECK(!leaf_present_due(&clock, start + 240, 0));
    for (unsigned i = 0; i < 3000; i++) {
        uint32_t now = start + 240 + (uint32_t)((i * 4389ull * 1000000) >> 18);
        CHECK(clock.due_us == now);
        CHECK(leaf_present_due(&clock, now, 1));
        CHECK(!leaf_present_due(&clock, now, 1));
    }
    CHECK(!leaf_audio_ready(3000, 1000, 49999, 50000, 0));
    CHECK(!leaf_audio_ready(999, 1000, 51000, 50000, 0));
    CHECK(leaf_audio_ready(1000, 1000, 50000, 50000, 0));
    CHECK(leaf_audio_ready(1, 1000, 100, 50000, 1));
    CHECK(!leaf_audio_ready(0, 1000, 100, 50000, 1));
    LeafLoop loop = {0};
    LeafApp app = {0, step, paint, present, tick, tick};
    uint32_t pixel = 0;
    for (int j = 0; j < 7; j++)
        leaf_tick(&loop);
    for (int j = 0; j < 7; j++)
        CHECK(leaf_frame_keep(&loop, &app, &pixel, LEAF_MAX_TICKS) == 1);
    CHECK(pixel == 7 && loop.frames == 7 && loop.ticks == 7 && input_calls == 7 &&
          presents == 7 && audio == 7);
    CHECK(!leaf_frame_keep(&loop, &app, &pixel, 2));
    for (int j = 0; j < 7; j++)
        leaf_tick(&loop);
    CHECK(leaf_frame_keep(&loop, &app, &pixel, 2));
    CHECK(loop.pending == 2 && loop.ticks == 12 && loop.frames == 8 && audio == 12);
    return 0;
}

static LeafSprites sprites;
static uint32_t oam[256];
static int index_test(void) {
    leaf_index_sprites(&sprites, oam);
    CHECK(sprites.count[0] == 128 && sprites.item[0][0] == 127 && sprites.item[0][127] == 0);
    for (int i = 0; i < 128; ++i)
        oam[i * 2] = 0x200;
    oam[0] = 254u | (511u << 16) | (2u << 10);
    oam[2] = 159u | 0x300u | (1u << 10);
    oam[4] = (240u << 16);
    oam[6] = 0xc000u;
    oam[8] = 0x300u | (3u << 30) | (456u << 16);
    leaf_index_sprites(&sprites, oam);
    CHECK(sprites.count[0] == 2 && sprites.item[0][0] == 4 && sprites.item[0][1] == 0);
    CHECK(sprites.modes[0] == 5 && sprites.count[5] == 2 && sprites.count[6] == 1);
    CHECK(sprites.count[127] == 1 && sprites.count[128] == 0 && sprites.modes[159] == 2);
    return 0;
}
static int palette_test(void) {
    uint16_t row[LEAF_W];
    uint32_t palette[512], out[LEAF_W];
    for (unsigned i = 0; i < LEAF_W; i++)
        row[i] = (i * 13) & 511;
    for (unsigned i = 0; i < 512; i++)
        palette[i] = i * 97;
    leaf_recolor_row(out, row, palette);
    for (unsigned i = 0; i < LEAF_W; i++)
        CHECK(out[i] == palette[row[i]]);
    for (unsigned k = 0; k <= 17; k++) {
        for (unsigned i = 0; i < 1024; i++) {
            unsigned a = (i * 137) & 0x7fff, b = (i * 731 + 815) & 0x7fff, w = k > 16 ? 16 : k;
            unsigned ref = 0;
            for (unsigned shift = 0; shift <= 10; shift += 5) {
                unsigned lane = (((a >> shift) & 31) * w + ((b >> shift) & 31) * (16 - w)) >> 4;
                ref |= lane << shift;
            }
            CHECK(leaf_mix555(a, b, k) == ref);
        }
    }
    return 0;
}
int pace_tests(void) {
    int r = cadence();
    if (!r)
        r = index_test();
    return r ? r : palette_test();
}
