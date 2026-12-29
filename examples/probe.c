/* A portable integration test. No assets, filesystem or audio device needed. */
#include "leaf.h"
#include "leaf_clock.h"
#include "leaf_pcm.h"
#ifdef LEAF_CE
#include "ce.h"
#include "wince.h"
IMPORT(GetDC);
IMPORT(ReleaseDC);
IMPORT(GetTickCount);
IMPORT(Sleep);
static LeafCE ce;
#else
#include <stdio.h>
static uint32_t panel[LEAF_SCREEN_WORDS];
#endif

static uint32_t pixels[LEAF_PIXELS], shadow[LEAF_SHADOW];
static LeafLoop loop;
static LeafStats stats;
static LeafPair input[224];
static LeafOutput filter;
static uint32_t fraction, packet[370];
static unsigned x = 36, delivered;
static void update(void *unused, uint16_t buttons) {
    (void)unused;
    x = (x + ((buttons & LEAF_RIGHT) ? 3 : 1)) % 224;
}
static void render(void *unused, uint32_t *out) {
    (void)unused;
    for (unsigned y = 0; y < 160; y++)
        for (unsigned j = 0; j < 240; j++) {
            unsigned color = ((j / 16 + y / 16) & 1) ? 0x18c6 : 0x2129;
            if (y >= 72 && y < 88 && j >= x && j < x + 16)
                color = 0x47d5;
            out[y * 240 + j] = color;
        }
}
static void present(void *unused, const uint32_t *in) {
    (void)unused;
#ifdef LEAF_CE
    if (!leaf_ce_present(&ce, in))
        return;
#else
    static LeafDisplay display = {panel, shadow, 0};
    leaf_blit(&display, in);
#endif
    ++delivered;
}
static void tick(void *unused) {
    (void)unused;
    /* A silent block exercises the clock and output boundary. */
    unsigned n = leaf_next_block(&fraction);
    leaf_output(&filter, input, 224, packet, n, &stats);
}
static const LeafApp app = {0, update, render, present, tick, tick};

#ifdef LEAF_CE
int WinMainCRTStartup(void) {
    uint32_t dc = CE(GetDC, 0);
    if (!dc)
        return 2;
    if (!leaf_ce_open(&ce, dc, shadow)) {
        CE(ReleaseDC, 0, dc);
        return 3;
    }
    uint32_t start = CE0(GetTickCount);
    for (unsigned n = 0; n < 120; n++) {
        uint32_t target = n * 4389000u / 262144u;
        while (CE0(GetTickCount) - start < target)
            CE(Sleep, 1);
        leaf_tick(&loop);
        leaf_frame(&loop, &app, pixels);
    }
    leaf_ce_close(&ce);
    CE(ReleaseDC, 0, dc);
    return delivered == 120 ? 0 : 4;
}
#else
int main(void) {
    for (unsigned n = 0; n < 120; n++) {
        if (n == 30)
            leaf_input(&loop.input, n, 'E');
        if (n == 60)
            leaf_input(&loop.input, n, 'e');
        leaf_tick(&loop);
        if (leaf_frame(&loop, &app, pixels) != 1)
            return 1;
    }
    printf("%u frames, %u stereo frames, LCD %08x\n", delivered, stats.frames,
           (unsigned)leaf_hash(panel, sizeof panel));
    return !(delivered == 120 && stats.frames == (120ull * 22050 * 4389 >> 18) && x == 216);
}
#endif
