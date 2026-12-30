#ifndef LEAF_PACE_H
#define LEAF_PACE_H
#include <stdint.h>

/* Monotonic microseconds, modulo 2^32. Compare times less than 2^31 us
   apart. Each stream owns one clock, including its fractional remainder. */
typedef struct {
    uint32_t due_us, fraction;
} LeafPacer;

static inline void leaf_pacer_reset(LeafPacer *p, uint32_t now, uint32_t lead_us) {
    p->due_us = now + lead_us;
    p->fraction = 0;
}

/* Only consume a deadline when the next consecutive frame is available. */
static inline int leaf_present_due(LeafPacer *p, uint32_t now, int ready) {
    if (!ready || now - p->due_us >= 0x80000000u)
        return 0;
    const uint32_t mask = (1u << 18) - 1;
    p->fraction += (uint32_t)((4389ull * 1000000ull) & mask);
    p->due_us += (uint32_t)((4389ull * 1000000ull) >> 18) + (p->fraction >> 18);
    p->fraction &= mask;
    return 1;
}

/* Use both criteria when a real-time sink starts or recovers from an underrun.
   A burst of packets can satisfy a sample threshold before rendering is stable.
   An explicit end-of-stream may drain the final partial batch. */
static inline int leaf_audio_ready(uint32_t queued_pairs, uint32_t min_pairs,
                                   uint32_t elapsed_us, uint32_t min_us, int ended) {
    return queued_pairs != 0 && (ended || (queued_pairs >= min_pairs && elapsed_us >= min_us));
}
#endif
