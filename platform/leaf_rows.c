#include "leaf_rows.h"
/* All inputs are aligned words. This translation unit uses -fno-strict-aliasing. */
static int changed(uint32_t *last, const uint32_t *src, unsigned n,
                   LeafTilePages *pages, uint32_t *blocks) {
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
            /* Sprite tiles and palette banks are both 32 bytes. */
            if (blocks)
                blocks[i >> 8] |= 1u << ((i >> 3) & 31);
            for (unsigned j = 0; j < 4; j++)
                last[i + j] = src[i + j];
        }
    }
    return 1;
}
static const uint8_t width[3][4] = {{8, 16, 32, 64}, {16, 32, 32, 64}, {8, 8, 16, 32}};
static const uint8_t height[3][4] = {{8, 16, 32, 64}, {8, 8, 16, 32}, {16, 32, 32, 64}};

static void mark_rows(uint8_t *rows, int y, int h) {
    int end = y + h;
    if (y < 0)
        y = 0;
    if (end > LEAF_H)
        end = LEAF_H;
    for (; y < end; ++y)
        rows[y] = 1;
}

/* An 8-pixel strip references 1..16 contiguous 32-byte units. Check both
   words if the strip crosses a word boundary, wrapping at the end of VRAM. */
static int tile_strip(const uint32_t *bits, unsigned start, unsigned n) {
    unsigned word = (start >> 5) & 31, shift = start & 31;
    unsigned mask = (1u << n) - 1;
    if (bits[word] & (mask << shift))
        return 1;
    return shift + n > 32 && (bits[(word + 1) & 31] & (mask >> (32 - shift)));
}

/* NULL changes marks the entire object, for old and new attribute bounds.
   For tile edits, check both strides because mapping can change at HBlank. */
typedef struct {
    uint32_t tiles[32], banks, matrices;
    int tiles_changed;
} ObjectChanges;

static void damage(LeafRows *s, uint32_t a, uint32_t b, const ObjectChanges *changes,
                   int clip_x) {
    unsigned shape = (a >> 14) & 3, size = a >> 30;
    if (shape == 3 || (a & 0x300) == 0x200)
        return;
    int twice = (a & 0x300) == 0x300;
    int w = width[shape][size], h = height[shape][size];
    int x = (a >> 16) & 511, y = a & 255;
    if (clip_x && x >= LEAF_W && x + (w << twice) <= 512)
        return;
    if (y >= LEAF_H)
        y -= 256;
    if (y + (h << twice) <= 0)
        return;
    if (!changes || ((a & 0x100) && (changes->matrices & (1u << ((a >> 25) & 31))))) {
        mark_rows(s->objects_dirty, y, h << twice);
        return;
    }
    unsigned color256 = (a >> 13) & 1;
    if (changes->banks && (color256 || (changes->banks & (1u << ((b >> 12) & 15)))))
        mark_rows(s->dirty, y, h << twice);
    if (!changes->tiles_changed)
        return;
    unsigned base = b & 1023, n = (w >> 3) << color256;
    for (unsigned r = 0; r < (unsigned)h / 8; ++r) {
        if (!tile_strip(changes->tiles, base + r * n, n) &&
            !(r && tile_strip(changes->tiles, base + r * 32, n)))
            continue;
        if (a & 0x1100) { /* affine or mosaic, including double-size */
            mark_rows(s->objects_dirty, y, h << twice);
            return;
        }
        int offset = (int)r * 8;
        mark_rows(s->objects_dirty, y + ((a & 0x20000000u) ? h - 8 - offset : offset), 8);
    }
}

static void begin(LeafRows *s, const void *image, const void *tiles, const void *palette,
                  const void *sprites, int stable, LeafTilePages *pages, int fine) {
    int refresh = !stable || !s->valid || s->image != image;
    if (pages) {
        for (unsigned i = 0; i < 16; ++i)
            pages->bits[i] = refresh ? UINT32_MAX : 0;
    }
    if (!stable) {
        s->valid = 0;
        s->backgrounds_changed = s->sprite_tiles_changed = s->palette_changed = 1;
        s->background_palette_changed = 1;
        for (unsigned y = 0; y < LEAF_H; y++)
            s->objects_dirty[y] = s->geometry[y] = s->dirty[y] = 1;
        return;
    }
    s->valid = 1;
    s->image = image;
    const uint32_t *v = tiles, *p = palette, *o = sprites;
    ObjectChanges changes;
    changes.matrices = changes.banks = 0;
    fine &= !refresh;
    if (fine)
        for (unsigned i = 0; i < 32; ++i)
            changes.tiles[i] = 0;
    s->backgrounds_changed = refresh | changed(s->tiles, v, 16384, pages, NULL);
    changes.tiles_changed = changed(s->tiles + 16384, v + 16384, 8192, NULL,
                                    fine ? changes.tiles : NULL);
    s->sprite_tiles_changed = refresh | changes.tiles_changed;
    s->background_palette_changed = refresh | changed(s->palette, p, 128, NULL, NULL);
    s->palette_changed = s->background_palette_changed |
                         changed(s->palette + 128, p + 128, 128, NULL, fine ? &changes.banks : NULL);
    int all_objects = refresh || (!fine && s->sprite_tiles_changed);
    for (unsigned y = 0; y < LEAF_H; ++y) {
        s->objects_dirty[y] = (uint8_t)all_objects;
        s->dirty[y] = fine ? s->background_palette_changed : s->palette_changed;
    }
    for (unsigned i = 0; i < 256; i += 2) {
        uint32_t delta = s->sprites[i + 1] ^ o[i + 1];
        if (!delta && s->sprites[i] == o[i])
            continue;
        /* The fourth halfword belongs to one of 32 shared affine matrices. */
        if (delta & 0xffff0000u)
            changes.matrices |= 1u << (i >> 3);
        if (!all_objects && ((delta & 0xffffu) || s->sprites[i] != o[i])) {
            damage(s, s->sprites[i], 0, NULL, fine);
            damage(s, o[i], 0, NULL, fine);
        }
        s->sprites[i] = o[i];
        s->sprites[i + 1] = o[i + 1];
    }
    if (fine && (changes.tiles_changed || changes.matrices || changes.banks))
        for (unsigned i = 0; i < 256; i += 2)
            damage(s, o[i], o[i + 1], &changes, 1);
    for (unsigned y = 0; y < LEAF_H; ++y) {
        if (!fine && changes.matrices)
            s->objects_dirty[y] = 1;
        s->geometry[y] = s->objects_dirty[y] | s->backgrounds_changed;
        s->dirty[y] |= s->geometry[y];
    }
}
void leaf_rows_begin(LeafRows *s, const void *image, const void *tiles, const void *palette,
                     const void *sprites, int stable) {
    begin(s, image, tiles, palette, sprites, stable, NULL, 0);
}
void leaf_rows_begin_tracked(LeafRows *s, const void *image, const void *tiles,
                             const void *palette, const void *sprites, int stable,
                             LeafTilePages *pages) {
    begin(s, image, tiles, palette, sprites, stable, pages, 0);
}
void leaf_rows_begin_objects(LeafRows *s, const void *image, const void *tiles,
                             const void *palette, const void *sprites, int stable,
                             LeafTilePages *pages) {
    begin(s, image, tiles, palette, sprites, stable, pages, 1);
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
    /* Some text map configurations can read past 64 KiB into object
       memory. Include a possible second horizontal block for wide maps. */
    if (s->sprite_tiles_changed && !s->dirty[y] && !diff) {
        for (unsigned bg = 0; bg < 4; ++bg) {
            unsigned c = io[4 + bg], size = c >> 14;
            unsigned blocks = size == 0 ? 1 : size == 1 ? 2 : 4;
            if ((io[0] & (0x100u << bg)) && ((c >> 8) & 31) + blocks > 32) {
                diff = 1;
                break;
            }
        }
    }
    if (diff)
        s->geometry[y] = s->dirty[y] = 1;
    return s->dirty[y];
}

void leaf_index_sprites(LeafSprites *rows, const void *sprites) {
    const uint32_t *words = sprites;
    for (int y = 0; y < LEAF_H; y++)
        rows->count[y] = rows->modes[y] = 0;
    for (int i = 127; i >= 0; --i) {
        unsigned attrs = words[i * 2], shape = (attrs >> 14) & 3u, sz = attrs >> 30;
        if (shape == 3 || (attrs & 0x300) == 0x200)
            continue;
        int twice = (attrs & 0x300) == 0x300;
        int x = (attrs >> 16) & 511;
        if (x >= LEAF_W && x + (width[shape][sz] << twice) <= 512)
            continue;
        int y = attrs & 255;
        if (y >= LEAF_H)
            y -= 256;
        int end = y + (height[shape][sz] << twice);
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
