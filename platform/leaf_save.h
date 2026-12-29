#ifndef LEAF_SAVE_H
#define LEAF_SAVE_H
#include <stddef.h>
#include <stdint.h>
enum { LEAF_FLASH_SIZE = 131072, LEAF_SECTORS = 14, LEAF_SECTOR_BYTES = 4096 };
typedef struct {
    uint32_t signature;
    uint16_t payload[LEAF_SECTORS];
} LeafLayout;
typedef struct {
    uint32_t generation;
    unsigned valid_mask, slot;
    uint16_t sector[LEAF_SECTORS];
} LeafSlot;
/* Check both complete generations within a caller-specified layout. */
int leaf_select_slot(const uint8_t *data, size_t bytes, const LeafLayout *, LeafSlot *);
#endif
