#include "leaf_rows.h"
/* All inputs are aligned words. This translation unit uses -fno-strict-aliasing. */
static int changed(uint32_t *last, const uint32_t *src, unsigned n) {
    unsigned i = 0;
    while (i < n && !((src[i] ^ last[i]) | (src[i + 1] ^ last[i + 1]) |
                      (src[i + 2] ^ last[i + 2]) | (src[i + 3] ^ last[i + 3])))
        i += 4;
    if (i == n)
        return 0;
    for (; i < n; ++i)
        last[i] = src[i];
    return 1;
}
static void damage(LeafRows *s, uint32_t a) {
    static const uint8_t height[3][4] = {{8, 16, 32, 64}, {8, 8, 16, 32}, {16, 32, 32, 64}};
    unsigned shape = (a >> 14) & 3;
    if (shape == 3 || (a & 0x300) == 0x200)
        return;
    unsigned h = height[shape][a >> 30];
    if ((a & 0x300) == 0x300)
        h *= 2;
    int y = (int)(a & 255);
    if (y >= 160)
        y -= 256;
    for (int j = y; j < y + (int)h && j < 160; ++j)
        if (j >= 0)
            s->dirty[j] = 1;
}
void leaf_rows_begin(LeafRows *s, const void *image, const void *tiles, const void *palette,
                     const void *sprites, int stable) {
    if (!stable) {
        s->valid = 0;
        return;
    }
    int refresh = !s->valid || s->image != image;
    s->valid = 1;
    s->image = image;
    refresh |= changed(s->tiles, tiles, 24576);
    refresh |= changed(s->palette, palette, 256);
    const uint32_t *o = sprites;
    for (unsigned y = 0; y < 160; y++)
        s->dirty[y] = (uint8_t)refresh;
    for (unsigned i = 0; i < 256; i += 2) {
        uint32_t delta = s->sprites[i + 1] ^ o[i + 1];
        if (!delta && s->sprites[i] == o[i])
            continue;
        /* The fourth halfword is an affine parameter shared across objects. */
        if ((delta & 0xffff0000u) && !refresh) {
            refresh = 1;
            for (unsigned y = 0; y < 160; y++)
                s->dirty[y] = 1;
        }
        if (!refresh) {
            damage(s, s->sprites[i]);
            damage(s, o[i]);
        }
        s->sprites[i] = o[i];
        s->sprites[i + 1] = o[i + 1];
    }
}
int leaf_row_changed(LeafRows *s, unsigned y, const uint16_t *io) {
    if (!s->valid || y >= LEAF_H)
        return 1;
    uint32_t *p = s->registers[y];
    const uint32_t *r = (const uint32_t *)io;
    /* Use the general renderer for affine, bitmap and forced blank lines. */
    if (io[0] & 0x87) {
        p[0] = 0xffffffffu;
        return 1;
    }
    unsigned diff = p[0] ^ r[0];
    p[0] = r[0];
    for (unsigned i = 1; i <= 6; i++) {
        diff |= p[i] ^ r[i + 1];
        p[i] = r[i + 1];
    }
    for (unsigned i = 7; i < 13; i++) {
        diff |= p[i] ^ r[i + 9];
        p[i] = r[i + 9];
    }
    return diff != 0 || s->dirty[y];
}
