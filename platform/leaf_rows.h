#ifndef LEAF_ROWS_H
#define LEAF_ROWS_H
#include "leaf.h"

/* Conservatively invalidate retained RGB565 rows. The caller guarantees that
   tile, palette and object memory stay constant for the whole raster pass.
   Per-line register changes are allowed and are compared independently. */
typedef struct {
    uint32_t tiles[24576], palette[256], sprites[256], registers[LEAF_H][13];
    uint8_t dirty[LEAF_H], geometry[LEAF_H];
    uint8_t backgrounds_changed, sprite_tiles_changed, palette_changed;
    int valid;
    const void *image;
} LeafRows;
void leaf_rows_begin(LeafRows *, const void *image, const void *tiles, const void *palette,
                     const void *sprites, int stable);
int leaf_row_changed(LeafRows *, unsigned y, const uint16_t *io);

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
