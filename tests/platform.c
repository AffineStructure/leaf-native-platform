#include "leaf.h"
#include "leaf_rows.h"
#include "leaf_save.h"

#define VERIFY(e)                                                                              \
    do {                                                                                       \
        if (!(e))                                                                              \
            return 1000 + __LINE__;                                                            \
    } while (0)
static uint32_t pixels[LEAF_PIXELS], lcd[LEAF_SCREEN_WORDS], shadow[LEAF_SHADOW];
static uint32_t tiles[24576], pal[256], obj[256], io[24];
static LeafRows rows;
static LeafDisplay display = {lcd, shadow, 0};
static unsigned received, steps, draws, ticks;
static void step(void *arg, uint16_t keys) {
    (void)arg;
    received = keys;
    ++steps;
}
static void raster(void *arg, uint32_t *p) {
    (void)arg;
    p[0] = 0x1234;
    p[1] = 0xabcd;
    p[LEAF_PIXELS - 1] = 0xffff;
}
static void present(void *arg, const uint32_t *p) {
    (void)arg;
    leaf_blit(&display, p);
    ++draws;
}
static void tick(void *arg) {
    (void)arg;
    ++ticks;
}
static int loop_test(void) {
    LeafApp app = {0, step, raster, present, tick, tick};
    LeafLoop l = {0};
    VERIFY(leaf_frame(&l, &app, pixels) == 0);
    VERIFY(leaf_input(&l.input, 0, 'A') && leaf_input(&l.input, 0, 'a'));
    VERIFY(!leaf_input(&l.input, 0, 'Z'));
    for (int j = 0; j < 3; j++)
        leaf_tick(&l);
    VERIFY(leaf_frame(&l, &app, pixels) == 1 && steps == 1 && draws == 1 && ticks == 3);
    VERIFY(l.frames == 1 && l.ticks == 3 && received == LEAF_A);
    VERIFY(leaf_buttons(&l.input, 1) == LEAF_A && leaf_buttons(&l.input, 2) == 0);
    VERIFY(lcd[19] == 0 && lcd[20] == 0x12341234u && lcd[21] == 0xabcd1234u);
    VERIFY(lcd[22 + 800] == 0xabcdabcdu && lcd[LEAF_SCREEN_WORDS - 21] == 0xffffffffu);
    VERIFY(lcd[LEAF_SCREEN_WORDS - 20] == 0);
    display.valid = 0;
    lcd[20] = 0;
    leaf_blit(&display, pixels);
    VERIFY(lcd[20] == 0x12341234u);
    leaf_input(&l.input, 1, 'B');
    leaf_pause(&l, 1);
    leaf_tick(&l);
    VERIFY(leaf_frame(&l, &app, pixels) == 0 && !l.pending && !leaf_buttons(&l.input, 1));
    leaf_pause(&l, 0);
    for (unsigned j = 0; j < LEAF_MAX_TICKS + 2; j++)
        leaf_tick(&l);
    VERIFY(l.dropped_ticks == 2);
    VERIFY(leaf_frame(&l, &app, pixels) == 1 && steps == 2 && draws == steps &&
           ticks == 3 + LEAF_MAX_TICKS);
    return 0;
}
static int partial_blit_test(void) {
    uint8_t mask[LEAF_H] = {0};
    pixels[0] = 0x83;
    pixels[LEAF_W] = 0x45;
    display.valid = 0;
    leaf_blit_rows(&display, pixels, mask);
    VERIFY((lcd[20] & 65535) == 0x83);
    pixels[0] = 0x13;
    pixels[LEAF_W] = 0x37;
    mask[1] = 1;
    leaf_blit_rows(&display, pixels, mask);
    VERIFY((lcd[20] & 65535) == 0x83 && (lcd[1220] & 65535) == 0x37);
    VERIFY((shadow[0] & 65535) == 0x83 && (shadow[120] & 65535) == 0x37);
    leaf_blit(&display, pixels);
    VERIFY((lcd[20] & 65535) == 0x13);
    return 0;
}
static int row_test(void) {
    const uint16_t *regs = (const uint16_t *)io;
    leaf_rows_begin(&rows, pixels, tiles, pal, obj, 1);
    for (unsigned y = 0; y < LEAF_H; y++)
        VERIFY(leaf_row_changed(&rows, y, regs));
    leaf_rows_begin(&rows, pixels, tiles, pal, obj, 1);
    VERIFY(!leaf_row_changed(&rows, 20, regs));
    VERIFY(!rows.palette_changed && !rows.sprite_tiles_changed && !rows.backgrounds_changed);
    pal[5] = 7;
    leaf_rows_begin(&rows, pixels, tiles, pal, obj, 1);
    VERIFY(rows.palette_changed && !rows.geometry[20] && leaf_row_changed(&rows, 20, regs));
    VERIFY(!rows.backgrounds_changed && !rows.sprite_tiles_changed);
    tiles[16384] = 9;
    leaf_rows_begin(&rows, pixels, tiles, pal, obj, 1);
    VERIFY(!rows.backgrounds_changed && rows.sprite_tiles_changed && !rows.palette_changed);
    tiles[16383] = 15;
    leaf_rows_begin(&rows, pixels, tiles, pal, obj, 1);
    VERIFY(rows.backgrounds_changed && !rows.sprite_tiles_changed);
    leaf_rows_begin(&rows, pixels, tiles, pal, obj, 1);
    io[21] = 5;
    VERIFY(leaf_row_changed(&rows, 20, regs));
    obj[0] = 20;
    leaf_rows_begin(&rows, pixels, tiles, pal, obj, 1);
    VERIFY(leaf_row_changed(&rows, 20, regs));
    io[21] = 0;
    VERIFY(leaf_row_changed(&rows, 0, regs) && !leaf_row_changed(&rows, 40, regs));
    obj[1] = 1u << 16;
    leaf_rows_begin(&rows, pixels, tiles, pal, obj, 1);
    VERIFY(leaf_row_changed(&rows, 110, regs));
    tiles[24000] = 1;
    leaf_rows_begin(&rows, pixels, tiles, pal, obj, 1);
    VERIFY(leaf_row_changed(&rows, 150, regs));
    leaf_rows_begin(&rows, pixels, tiles, pal, obj, 0);
    VERIFY(leaf_row_changed(&rows, 150, regs));
    leaf_rows_begin(&rows, pixels, tiles, pal, obj, 1);
    VERIFY(leaf_row_changed(&rows, 150, regs));
    return 0;
}
static int tile_pages_test(void) {
    LeafTilePages reads, delta;
    leaf_rows_begin_tracked(&rows, pixels, tiles, pal, obj, 0, &delta);
    for (unsigned i = 0; i < 16; ++i)
        VERIFY(delta.bits[i] == UINT32_MAX);
    leaf_rows_begin_tracked(&rows, pixels, tiles, pal, obj, 1, &delta);
    for (unsigned i = 0; i < 16; ++i)
        VERIFY(delta.bits[i] == UINT32_MAX);
    /* Touch the last word of each even page and first word of each odd page. */
    for (unsigned i = 0; i < 512; ++i)
        tiles[32 * i + (i & 1 ? 0 : 31)] ^= 1;
    leaf_rows_begin_tracked(&rows, pixels, tiles, pal, obj, 1, &delta);
    for (unsigned i = 0; i < 16; ++i)
        VERIFY(delta.bits[i] == UINT32_MAX);
    tiles[16384] ^= 1;
    pal[0] ^= 1;
    leaf_rows_begin_tracked(&rows, pixels, tiles, pal, obj, 1, &delta);
    VERIFY(rows.sprite_tiles_changed && rows.palette_changed && !rows.backgrounds_changed);
    for (unsigned i = 0; i < 16; ++i)
        VERIFY(delta.bits[i] == 0);
    tiles[31] ^= 1;
    tiles[1024] ^= 1;
    tiles[16383] ^= 1;
    leaf_rows_begin_tracked(&rows, pixels, tiles, pal, obj, 1, &delta);
    VERIFY(rows.backgrounds_changed && rows.dirty[0]);
    VERIFY(delta.bits[0] == 1 && delta.bits[1] == 1 && delta.bits[15] == 0x80000000u);
    leaf_tile_clear(&reads);
    leaf_tile_mark(&reads, 128);
    leaf_tile_mark(&reads, 4095);
    VERIFY(!leaf_tile_overlap(&reads, &delta));
    leaf_tile_mark(&reads, 0);
    VERIFY(leaf_tile_overlap(&reads, &delta));
    leaf_tile_clear(&reads);
    leaf_tile_mark(&reads, 65535);
    VERIFY(leaf_tile_overlap(&reads, &delta));
    leaf_rows_begin_tracked(&rows, lcd, tiles, pal, obj, 1, &delta);
    for (unsigned i = 0; i < 16; ++i)
        VERIFY(delta.bits[i] == UINT32_MAX);
    leaf_rows_begin_tracked(&rows, lcd, tiles, pal, obj, 1, &delta);
    VERIFY(!leaf_tile_overlap(&reads, &delta));
    return 0;
}
static void object_begin(void) {
    leaf_rows_begin_objects(&rows, pixels, tiles, pal, obj, 1, NULL);
}
static int object_test(void) {
    const uint16_t *regs = (const uint16_t *)io;
    for (unsigned i = 0; i < 256; i += 2) {
        obj[i] = 0x200;
        obj[i + 1] = 0;
    }
    io[0] = 0x1040;
    /* 16x16, 4bpp, flipped vertically, bank 3, wrapping tile number. */
    obj[0] = (0x6000u << 16) | 20;
    obj[1] = 0x33ff;
    object_begin();
    for (unsigned y = 0; y < LEAF_H; ++y)
        leaf_row_changed(&rows, y, regs);
    tiles[16384] ^= 1;
    object_begin();
    for (unsigned y = 0; y < LEAF_H; ++y)
        VERIFY(leaf_row_changed(&rows, y, regs) == (y >= 28 && y < 36));
    /* Second strip using each mapping stride, including wrapped tile 31. */
    for (unsigned t = 1; t <= 31; t += 30) {
        tiles[16384 + t * 8] ^= 1;
        object_begin();
        for (unsigned y = 0; y < LEAF_H; ++y)
            VERIFY(rows.objects_dirty[y] == (y >= 20 && y < 28));
    }
    tiles[16384 + 500 * 8] ^= 1;
    object_begin();
    VERIFY(rows.sprite_tiles_changed && !rows.objects_dirty[20] && !rows.dirty[20]);
    pal[128 + 3 * 8] ^= 1;
    object_begin();
    VERIFY(rows.palette_changed && !rows.background_palette_changed);
    VERIFY(rows.dirty[28] && !rows.geometry[28] && !rows.objects_dirty[28] && !rows.dirty[36]);
    pal[128 + 4 * 8] ^= 1;
    object_begin();
    VERIFY(!rows.dirty[28]);
    /* Shared affine index 31, double size, x and y wrap. */
    obj[0] = ((511u | (31u << 9)) << 16) | 0x3fd;
    object_begin();
    VERIFY(rows.objects_dirty[0] && rows.objects_dirty[35] && !rows.objects_dirty[36]);
    obj[255] ^= 1u << 16;
    object_begin();
    for (unsigned y = 0; y < LEAF_H; ++y)
        VERIFY(rows.objects_dirty[y] == (y < 13));
    obj[1] ^= 1u << 16;
    object_begin();
    VERIFY(!rows.objects_dirty[0]);
    tiles[0] ^= 1;
    object_begin();
    VERIFY(rows.backgrounds_changed && rows.geometry[0] && !rows.objects_dirty[0]);
    io[0] = 0x0100;
    io[2] = 0x5f00;
    VERIFY(leaf_row_changed(&rows, 50, regs));
    tiles[16384] ^= 1;
    object_begin();
    VERIFY(!rows.objects_dirty[50] && leaf_row_changed(&rows, 50, regs));
    leaf_rows_begin_objects(&rows, lcd, tiles, pal, obj, 1, NULL);
    VERIFY(rows.objects_dirty[50] && rows.dirty[50] && rows.backgrounds_changed);
    return 0;
}
static uint8_t flash[LEAF_FLASH_SIZE];
static void store32(uint8_t *s, uint32_t v) {
    for (unsigned j = 0; j < 4; j++)
        s[j] = (uint8_t)(v >> (8 * j));
}
static int flash_test(void) {
    LeafLayout layout = {0x12345678, {0}};
    LeafSlot slot = {0};
    VERIFY(!leaf_select_slot(flash, sizeof flash, &layout, &slot));
    for (unsigned j = 0; j < 28; j++) {
        uint8_t *s = flash + 4096 * j;
        unsigned id = (j + 3) % 14;
        s[0] = (uint8_t)(id + 1);
        layout.payload[id] = 12;
        s[4084] = (uint8_t)id;
        s[4086] = s[0];
        store32(s + 4088, layout.signature);
        store32(s + 4092, j < 14 ? 0xffffffffu : 0);
    }
    VERIFY(!leaf_select_slot(flash, sizeof flash - 1, &layout, &slot));
    VERIFY(leaf_select_slot(flash, sizeof flash, &layout, &slot));
    VERIFY(slot.slot == 1 && slot.sector[3] == 14 && slot.valid_mask == 3 &&
           slot.generation == 0);
    flash[15 * 4096] ^= 7;
    VERIFY(leaf_select_slot(flash, sizeof flash, &layout, &slot) && slot.valid_mask == 1);
    flash[4084] = flash[4096 + 4084];
    VERIFY(!leaf_select_slot(flash, sizeof flash, &layout, &slot));
    return 0;
}
int platform_tests(void) {
    LeafTime now = {2024, 2, 4, 29, 13, 59, 60, 0};
    uint8_t encoded[7];
    VERIFY(leaf_rtc(&now, encoded) && encoded[3] == 4 && encoded[6] == 0x59);
    now.year = 2025;
    VERIFY(!leaf_rtc(&now, encoded));
    int result = loop_test();
    if (!result)
        result = partial_blit_test();
    if (!result)
        result = row_test();
    if (!result)
        result = tile_pages_test();
    if (!result)
        result = object_test();
    if (!result)
        result = flash_test();
    return result;
}
