/* Reusable, integer-only stereo mixer. All buffers are caller-owned. */
#ifndef LEAF_PCM_H
#define LEAF_PCM_H
#include <stdint.h>

/* Upper bounds used by the reference adapter. Keep a bus and output buffer
   per stream. All state starts at zero except the input fields on a voice. */
#define LEAF_FRAMES 512
#define LEAF_VOICES 12
typedef struct {
    int32_t l, r;
} LeafPair;
typedef struct {
    /* Length, loop and pos are decoded sample indices. Step is unsigned Q9.23.
       A non-looping voice stops with pos == length, including reverse play. */
    const int8_t *source;
    uint32_t length, loop, pos, step, frac;
    uint8_t left, right, looping, reverse, compressed;
} LeafVoice;
typedef struct {
    const int8_t *base;
    uint32_t block;
    int8_t samples[64];
} LeafCache;
typedef struct {
    uint32_t phase; /* Reserved. Keep zero. */
    int prev_l, prev_r, dc_l, dc_r;
} LeafOutput;
typedef struct {
    uint32_t frames, active, peak, clips, voices, psg, errors;
} LeafStats;
typedef struct {
    uint32_t phase, noise;
} LeafChip;

/* Zero exactly n stereo pairs. All rendering calls add into this buffer. */
void leaf_clear(LeafPair *bus, unsigned n);

/* Return one while active, zero on invalid state or completion. mix=0 advances
   without writing the bus. Compressed voices require 33 readable bytes per 64
   samples, a zero-initialized cache per voice and a 16-entry signed delta table. */
int leaf_voice(LeafPair *bus, unsigned n, LeafVoice *voice, LeafCache *cache,
               const int8_t *delta, int mix);

/* kind 0/1 pulse, 2 packed 4-bit wave (16 bytes), 3 noise. Rate is Q8.24.
   Shape selects a duty cycle or bit 3 selects the short noise register. */
void leaf_chip(LeafPair *bus, unsigned n, LeafChip *chip, unsigned kind, unsigned rate,
               unsigned shape, int left, int right, const uint8_t *wave);

/* Return count on success, zero for unsupported sizes. Provide count words.
   Each word contains signed left in the low half and signed right in the high half. */
unsigned leaf_output(LeafOutput *out, const LeafPair *bus, unsigned n, uint32_t *words,
                     unsigned count, LeafStats *stats);
#endif
