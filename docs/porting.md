# Porting guide

## One draw per game update

Allocate a zero-initialized LeafLoop, a LeafApp and 38,400 uint32_t pixels.
Use a single thread for updates, input and clock delivery. Queue external
events on that thread if an audio or window callback runs elsewhere.

1. Call leaf_input with the current loop frame and a byte for each edge.
   A through J correspond to A, B, Select, Start, Right, Left, Up, Down, R and L.
   Lowercase releases the key. A quick tap lasts at least two game updates.
   An exclamation mark releases all keys immediately.
2. Call leaf_tick once per elapsed tick. The reference rate is 262144/4389 Hz,
   about 59.73. Use a monotonic clock and preserve its fractional remainder.
3. Call leaf_frame with the application and persistent pixel array. One pending
   tick causes one step, render, present and VBlank. The VBlank callback performs
   the ordinary sound update. Extra ticks invoke audio_tick only. The pending
   queue is bounded at 24. Observe dropped_ticks under load.
4. On pause or focus loss, call leaf_pause with a nonzero argument. Reset
   the external time origin on resume. Calling leaf_pause with zero clears
   stale inputs and starts with an empty clock queue.

At 40 presented frames a second this policy advances roughly two thirds as
many game steps as a 59.73 Hz target. The audio clock can keep a steady tempo.
Full game speed with one presentation per step requires the entire update
and presentation path to fit about 16.74 ms per step.

## Surfaces and row reuse

The low 16 bits of each pixel contain RGB565. Use an aligned little-endian
array of LEAF_SCREEN_WORDS for the destination and LEAF_SHADOW uint32_t words
for the previous pixel pairs. Clear the side margins before first use. Set
display.valid to zero after replacing or externally modifying the destination.
On CE, zero-initialize LeafCE and keep its DC valid through leaf_ce_close.

The optional LeafRows cache is for a 240 × 160 regular tiled display. Call
leaf_rows_begin at the start of every frame. Supply a persistent image, 96 KiB
of tile memory, a 1 KiB palette and a 1 KiB array of 128 eight-byte object
entries. All buffers must be aligned to four bytes. Compile the row code with
-fno-strict-aliasing. Use one zeroed cache per image and renderer configuration.
Set stable to zero when a callback or DMA can modify those memories mid-frame,
when using wider tile banks, or when other state can affect the picture.

For each scanline y, call leaf_row_changed with at least 88 bytes of aligned
display registers after any register changes. Draw every flagged row into the
same image. Run scanline callbacks even when a row can be reused. Invalidate
the cache after any interrupted render. Tile or palette changes conservatively
invalidate the whole image. Object movement invalidates both old and new
footprints. Affine matrix changes invalidate all rows. Present every completed
frame, including an unchanged one.

## Storage

Pass the correct title-specific signature and 14 payload lengths to
leaf_select_slot. It checks all sectors, duplicate IDs, generation numbers
and additive checksums, then selects the newer complete slot with wraparound.
A valid_mask of 1 or 2 means only one generation survived. A mask of 3 means
both passed. Use sector[id] to locate a section in the original buffer.
Reject a zero return before using any output fields.

This is a read-only validator. Some titles or editions share layouts. Keep
a separate directory per title and revision. Validate a full temporary copy
and retain the prior good save before replacing it. Test both directions
against an independent implementation. A valid sector checksum alone says
nothing about whether gameplay fields have the right layout.

## Timing a port

Count actual presentations. For one run, pipe a CSV with columns sequence and
present_us into `python3 tools/timing.py`. Timestamps are monotonic microseconds.
The script rejects missing, repeated or reordered frames and measures the
intervals between presentations. The slowest 60-frame window needs 61 samples.
A target of 40 FPS permits 25 ms per frame. Split entrance effects, active
gameplay and menus into separate runs, with the same input and audio settings.
Use an independent screenshot or checksum to verify the pixels as well as the
frame count. Avoid including game images or recorded audio in public fixtures.
