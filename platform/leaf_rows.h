#ifndef LEAF_ROWS_H
#define LEAF_ROWS_H
#include "leaf.h"
#define LEAF_OBJECT_ROWS 1

/* Conservatively invalidate retained RGB565 rows. The caller guarantees that
   tile, palette and object memory stay constant for the whole raster pass.
   Per-line register changes are allowed and are compared independently. */
typedef struct {
    uint32_t tiles[24576], palette[256], sprites[256], registers[LEAF_H][13];
    uint8_t dirty[LEAF_H], geometry[LEAF_H];
    /* Object geometry only. Includes attributes, affine coefficients, tile
       edits and surface reset. Excludes register, BG and palette changes. */
    uint8_t objects_dirty[LEAF_H];
    uint8_t backgrounds_changed, sprite_tiles_changed, palette_changed;
    uint8_t background_palette_changed;
    int valid;
    const void *image;
} LeafRows;
void leaf_rows_begin(LeafRows *, const void *image, const void *tiles, const void *palette,
                     const void *sprites, int stable);
int leaf_row_changed(LeafRows *, unsigned y, const uint16_t *io);

/* Optional tracking for cached backgrounds. One bit per 128-byte page
   in the 64 KiB background region. Record every page read, including
   map entries and transparent tiles. Keep the normal row checks. */
typedef struct {
    uint32_t bits[16];
} LeafTilePages;
static inline void leaf_tile_clear(LeafTilePages *pages) {
    for (unsigned i = 0; i < 16; ++i)
        pages->bits[i] = 0;
}
static inline void leaf_tile_mark(LeafTilePages *pages, uint16_t byte_offset) {
    pages->bits[byte_offset >> 12] |= 1u << ((byte_offset >> 7) & 31);
}
static inline int leaf_tile_overlap(const LeafTilePages *a, const LeafTilePages *b) {
    for (unsigned i = 0; i < 16; ++i)
        if (a->bits[i] & b->bits[i])
            return 1;
    return 0;
}
/* As leaf_rows_begin, plus an output mask of changed background pages.
   First use, surface changes and unstable snapshots mark all pages. */
void leaf_rows_begin_tracked(LeafRows *, const void *image, const void *tiles,
                             const void *palette, const void *sprites, int stable,
                             LeafTilePages *changed_pages);

/* Like leaf_rows_begin_tracked, with finer sprite damage on the fixed
   240x160 screen. Check leaf_row_changed for each line as usual. A retained
   object cache must also check mapping and mosaic registers independently.
   Both sprite mapping strides are covered, even if they vary by scanline. */
void leaf_rows_begin_objects(LeafRows *, const void *image, const void *tiles,
                             const void *palette, const void *sprites, int stable,
                             LeafTilePages *changed_pages);

/* Scanline lists are rebuilt after the caller changes any object attributes.
   Entries are in back-to-front order. A mode mask lets a compositor reject
   fast paths when a row contains windows or translucent objects. */
typedef struct {
    uint8_t count[LEAF_H], modes[LEAF_H], item[LEAF_H][128];
} LeafSprites;
void leaf_index_sprites(LeafSprites *, const void *sprites);
/* Keep the index of each visible pixel during fades. Supply 240 valid indices
   and a palette containing every referenced entry, in the output color format. */
void leaf_recolor_row(uint32_t *dst, const uint16_t *indices, const uint32_t *palette);
/* Blend two 5:5:5 colors with complementary weights. Clamp to 16. */
uint16_t leaf_mix555(uint16_t foreground, uint16_t background, unsigned weight);
#endif
