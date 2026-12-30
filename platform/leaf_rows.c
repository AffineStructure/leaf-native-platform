#include "leaf_rows.h"
/* All inputs are aligned words. This translation unit uses -fno-strict-aliasing. */
static int changed(uint32_t *last, const uint32_t *src, unsigned n,
                   LeafTilePages *pages) {
    unsigned i = 0;
    while (i < n && !((src[i] ^ last[i]) | (src[i + 1] ^ last[i + 1]) |
                      (src[i + 2] ^ last[i + 2]) | (src[i + 3] ^ last[i + 3])))
        i += 4;
    if (i == n)
        return 0;
    /* Only write changed groups. Small changes are common in tile maps. */
    for (; i < n; i += 4) {
        if (src[i] != last[i] || src[i + 1] != last[i + 1] || src[i + 2] != last[i + 2] ||
            src[i + 3] != last[i + 3]) {
            /* Each aligned 16-byte group stays within a single page. */
            if (pages)
                leaf_tile_mark(pages, (uint16_t)(i * 4));
            for (unsigned j = 0; j < 4; j++)
                last[i + j] = src[i + j];
        }
    }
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
    leaf_rows_begin_tracked(s, image, tiles, palette, sprites, stable, NULL);
}
void leaf_rows_begin_tracked(LeafRows *s, const void *image, const void *tiles,
                             const void *palette, const void *sprites, int stable,
                             LeafTilePages *pages) {
    int refresh = !stable || !s->valid || s->image != image;
    if (pages) {
        for (unsigned i = 0; i < 16; ++i)
            pages->bits[i] = refresh ? UINT32_MAX : 0;
    }
    if (!stable) {
        s->valid = 0;
        s->backgrounds_changed = s->sprite_tiles_changed = s->palette_changed = 1;
        for (unsigned y = 0; y < LEAF_H; y++)
            s->geometry[y] = s->dirty[y] = 1;
        return;
    }
    s->valid = 1;
    s->image = image;
    /* The 64 KiB split is for regular tiled layers. Continue comparing
       both regions even when the surface was invalidated. */
    const uint32_t *v = tiles;
    s->backgrounds_changed = refresh | changed(s->tiles, v, 16384, pages);
    s->sprite_tiles_changed = refresh | changed(s->tiles + 16384, v + 16384, 8192, NULL);
    s->palette_changed = refresh | changed(s->palette, palette, 256, NULL);
    refresh = s->backgrounds_changed || s->sprite_tiles_changed;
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
    for (unsigned y = 0; y < LEAF_H; ++y) {
        s->geometry[y] = s->dirty[y];
        if (s->palette_changed)
            s->dirty[y] = 1;
    }
}
int leaf_row_changed(LeafRows *s, unsigned y, const uint16_t *io) {
    if (!s->valid || y >= LEAF_H)
        return 1;
    uint32_t *p = s->registers[y];
    const uint32_t *r = (const uint32_t *)io;
    /* Use the general renderer for affine, bitmap and forced blank lines. */
    if (io[0] & 0x87) {
        s->geometry[y] = s->dirty[y] = 1;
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
    if (diff)
        s->geometry[y] = s->dirty[y] = 1;
    return s->dirty[y];
}

void leaf_index_sprites(LeafSprites *rows, const void *sprites) {
    static const uint8_t w[3][4] = {{8, 16, 32, 64}, {16, 32, 32, 64}, {8, 8, 16, 32}};
    static const uint8_t h[3][4] = {{8, 16, 32, 64}, {8, 8, 16, 32}, {16, 32, 32, 64}};
    const uint32_t *words = sprites;
    for (int y = 0; y < LEAF_H; y++)
        rows->count[y] = rows->modes[y] = 0;
    for (int i = 127; i >= 0; --i) {
        unsigned attrs = words[i * 2], shape = (attrs >> 14) & 3u, sz = attrs >> 30;
        if (shape == 3 || (attrs & 0x300) == 0x200)
            continue;
        int twice = (attrs & 0x300) == 0x300;
        int x = (attrs >> 16) & 511;
        if (x >= LEAF_W && x + (w[shape][sz] << twice) <= 512)
            continue;
        int y = attrs & 255;
        if (y >= LEAF_H)
            y -= 256;
        int end = y + (h[shape][sz] << twice);
        unsigned bit = 1u << ((attrs >> 10) & 3);
        if (end > LEAF_H)
            end = LEAF_H;
        if (y < 0)
            y = 0;
        for (; y < end; ++y) {
            rows->item[y][rows->count[y]++] = (uint8_t)i;
            rows->modes[y] |= (uint8_t)bit;
        }
    }
}

void leaf_recolor_row(uint32_t *dst, const uint16_t *indices, const uint32_t *palette) {
    for (unsigned x = 0; x < LEAF_W; x += 4) {
        dst[x] = palette[indices[x]];
        dst[x + 1] = palette[indices[x + 1]];
        dst[x + 2] = palette[indices[x + 2]];
        dst[x + 3] = palette[indices[x + 3]];
    }
}

uint16_t leaf_mix555(uint16_t foreground, uint16_t background, unsigned weight) {
    if (weight > 16)
        weight = 16;
    unsigned b = 16 - weight;
    /* Together the red and blue lanes need at most nine bits each. */
    unsigned rb = (foreground & 0x7c1fu) * weight + (background & 0x7c1fu) * b;
    unsigned green = (foreground & 0x3e0u) * weight + (background & 0x3e0u) * b;
    return (uint16_t)(((rb >> 4) & 0x7c1fu) | ((green >> 4) & 0x3e0u));
}
