#ifndef LEAF_WINCE_H
#define LEAF_WINCE_H
#include "leaf.h"
/* SH-4 / Windows CE 5. The caller owns the DC and its event loop. */
typedef struct {
    LeafDisplay display;
    uint32_t target, memory_dc, bitmap, previous;
} LeafCE;
int leaf_ce_open(LeafCE *, uint32_t dc, uint32_t shadow[LEAF_SHADOW]);
int leaf_ce_present(LeafCE *, const uint32_t pixels[LEAF_PIXELS]);
void leaf_ce_close(LeafCE *);
int leaf_ce_clock(uint8_t bcd[7]);
#endif
