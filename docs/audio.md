# Mixer and sample clock

A small stereo mixer in C for applications with a 32-bit CPU, a fixed update
rate and a tight memory budget. It runs without heap allocation, file access,
floating point or an audio device. One application can host several independent
streams by giving each its own state.

The audio module contains the sample mixer and a fractional block clock. The
application supplies decoded voice commands, source buffers and a playback
device. A private Windows CE experiment on an emulated SH-4 used this same
mixer object in two separate applications. The tests here run entirely on
synthetic data.

## Run the tests

With a C11 compiler and Make, run `make test`. The tests check gain and stereo
placement, fractional stepping, loop wrap, one-shot reverse playback, muted
advancement, two packed blocks, cache changes, pulse/wave/noise state, output
packing, DC response, clipping and the cumulative sample count over 600 ticks.

- `make check` adds address and undefined-behavior sanitizers plus a Python 3
  file audit. In a Git checkout the audit examines the index. Stage intended
  additions first. In an exported source tree it checks files outside build/.
- `make test-sh4` runs the same arithmetic tests with sh4-linux-gnu-gcc and
  qemu-sh4 on Linux. Set SH4_CC and SH4_RUN to change those tool names. The
  freestanding test uses only the Linux exit system call.
- `make clean` deletes the generated build directory.

## Integrate a stream

Build [leaf_pcm.c](../lib/leaf_pcm.c) with the headers in lib/. Start each stream
with zeroed filter state and counters. This example mixes one uncompressed
voice. The caller owns all buffers and keeps the voice cursor between ticks.

```c
#include "leaf_pcm.h"
#include "leaf_clock.h"

typedef struct {
    LeafPair bus[224];
    uint32_t pcm[370];
    uint32_t fraction;
    LeafOutput output;
    LeafStats stats;
} Stream;

unsigned render_tick(Stream *s, LeafVoice *v) {
    leaf_clear(s->bus, 224);
    if (v->pos < v->length)
        leaf_voice(s->bus, 224, v, 0, 0, 1);
    unsigned count = leaf_next_block(&s->fraction);
    return leaf_output(&s->output, s->bus, 224, s->pcm, count, &s->stats);
}
```

Set `source` to a valid signed 8-bit sample buffer, `length` to its sample
count, `step` to `1u << 23` for normal rate, and both gains to values from 0
through 255. A forward loop starts at `loop`. For reverse one-shots, start at
`length - 1`. Add more voices or chip channels before calling leaf_output.
Passing zero for mix advances a voice using the same cursor arithmetic.

Each input tick lasts 4389/262144 seconds. At 22,050 Hz the block clock
alternates between 369 and 370 stereo frames as needed. Submit exactly the
returned frame count. The low 16 bits hold signed left and the high 16 bits
hold signed right. On a little-endian host this is interleaved S16_LE. Output
uses linear interpolation within each block and holds the final input sample
at the boundary. Keep the DC filter state across calls. Stats report frames,
active frames, peak magnitude and limited channel samples. The embedding
application owns voice, chip and error counters.

## Input contract and limits

- Use a two's-complement target with 32-bit int and arithmetic signed right
  shift. The caller validates pointers, extents, lifetimes and stream state.
  This library has no file parser. Treat buffers as immutable during playback.
- Keep the bus length between 1 and 512 and provide up to 2,048 output words.
  The reference budget is 12 sample voices and four chip channels. Limit
  chip gains to 0–1024 and the phase step to at most 0xff000000. Keep each
  bus component within ±1,000,000 to leave headroom for interpolation.
- Compressed data uses a signed initial byte per 64 samples, then 63 indices
  packed low nibble first in 32 bytes. Provide a complete final block and
  a 16-entry signed delta table. Reset the per-voice cache if that table or
  the contents at an existing source address change.
- Chip channels are approximations. Reverb, sequencing, resource loading,
  device buffering and scheduling belong to the application. Tests validate
  computation and portability. They do not measure listening quality.

See [the release checklist](../RELEASE.md) for the scope and review status.
