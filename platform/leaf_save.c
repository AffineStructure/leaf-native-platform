#include "leaf_save.h"
static uint32_t u16le(const uint8_t *b) { return b[0] | (uint32_t)b[1] << 8; }
static uint32_t u32le(const uint8_t *b) { return u16le(b) | (u16le(b + 2) << 16); }
static int scan(const uint8_t *file, unsigned slot, const LeafLayout *layout, LeafSlot *out) {
    unsigned mask = 0;
    for (unsigned i = 0; i < LEAF_SECTORS; i++) {
        unsigned physical = slot * LEAF_SECTORS + i;
        const uint8_t *s = file + LEAF_SECTOR_BYTES * physical;
        unsigned id = u16le(s + 4084);
        if (id >= LEAF_SECTORS || (mask & (1u << id)) || u32le(s + 4088) != layout->signature)
            return 0;
        uint32_t tag = u32le(s + 4092);
        if (i == 0)
            out->generation = tag;
        if (tag != out->generation)
            return 0;
        unsigned n = layout->payload[id];
        if (n == 0 || n > 4084 || n % 4 != 0)
            return 0;
        uint32_t sum = 0;
        for (unsigned k = 0; k < n; k += 4)
            sum += u32le(s + k);
        if (((sum + (sum >> 16)) & 65535u) != u16le(s + 4086))
            return 0;
        mask |= 1u << id;
        out->sector[id] = (uint16_t)physical;
    }
    out->slot = slot;
    return mask == (1u << LEAF_SECTORS) - 1;
}
int leaf_select_slot(const uint8_t *data, size_t bytes, const LeafLayout *layout,
                     LeafSlot *out) {
    if (!data || !layout || !out || bytes != LEAF_FLASH_SIZE)
        return 0;
    LeafSlot candidate;
    unsigned valid = 0;
    for (unsigned i = 0; i < 2; i++) {
        if (!scan(data, i, layout, &candidate))
            continue;
        uint32_t delta = valid ? candidate.generation - out->generation : 0;
        if (!valid || (delta && delta < 0x80000000u)) {
            out->slot = i;
            out->generation = candidate.generation;
            for (unsigned j = 0; j < LEAF_SECTORS; j++)
                out->sector[j] = candidate.sector[j];
        }
        valid |= 1u << i;
    }
    out->valid_mask = valid;
    return valid != 0;
}
