#ifndef LEAF_CLOCK_H
#define LEAF_CLOCK_H
#include <stdint.h>

/* Return the number of 22,050 Hz stereo frames for one 262144/4389 Hz tick.
   Carry the remainder between calls. The caller starts it at zero. */
static inline unsigned leaf_next_block(uint32_t *fraction) {
    uint32_t sum = *fraction + 22050u * 4389u;
    *fraction = sum & 262143u;
    return sum >> 18;
}
#endif
