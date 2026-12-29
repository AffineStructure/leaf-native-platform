#ifndef LEAF_ROWS_H
#define LEAF_ROWS_H
#include "leaf.h"

/* Conservatively invalidate retained RGB565 rows. The caller guarantees that
   tile, palette and object memory stay constant for the whole raster pass.
   Per-line register changes are allowed and are compared independently. */
typedef struct {
    uint32_t tiles[24576], palette[256], sprites[256], registers[LEAF_H][13];
    uint8_t dirty[LEAF_H];
    int valid;
    const void *image;
} LeafRows;
void leaf_rows_begin(LeafRows *, const void *image, const void *tiles, const void *palette,
                     const void *sprites, int stable);
int leaf_row_changed(LeafRows *, unsigned y, const uint16_t *io);
#endif
