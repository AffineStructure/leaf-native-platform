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

## Reducing the output backlog

Use `leaf_frame_keep(loop, app, pixels, LEAF_MAX_TICKS)` to consume exactly
one pending tick, one game update and one presentation per call. Call again
while work remains. The existing `leaf_frame` keeps its original behavior.
A small intermediate limit can help a scrolling field catch up on audio
while still presenting every game update. Do not count an audio-only tick
as an additional game frame.

[leaf_pace.h](../platform/leaf_pace.h) provides a fractional presentation
clock. Initialize a separate LeafPacer for each stream with leaf_pacer_reset.
Use monotonic microseconds, including for the startup lead. Pass a nonzero
ready flag to leaf_present_due only when the next consecutive frame is
available. On success, submit exactly one frame. Reset after pause or mode
changes. The fractional carry prevents accumulating a rounded tick error.
The wrap-safe comparison requires gaps below half the 32-bit time range.

leaf_audio_ready checks both elapsed time from the first packet and the
number of queued stereo pairs. This keeps a burst of packets from starting
an unstable stream too early. The caller owns the actual queue, pacing,
overflow and drain policy. Use the playback device clock, bound the queue
and count all underruns. Choose the smallest lead that passes repeated tests
on the target machine. A large lead directly increases input delay.

## Keeping less work on the display path

LeafRows now tracks background tiles, sprite tiles and palettes separately
for a regular tiled layout with a 64 KiB background and a 32 KiB sprite
region. Recompile code using LeafRows because the structure has grown.
Call leaf_row_changed for each row even if only one register changed.
After the pass, leaf_blit_rows accepts the dirty array. An invalid output
surface always gets a complete first paint. Retain the original leaf_blit
when the application cannot provide a trusted damage mask.

For palette fades, cache the visible color indices. If geometry[y] is clear
and only the palette changed, leaf_recolor_row maps the cached indices to
the current output palette. Keep a fallback for effects that combine multiple
layers. leaf_mix555 handles two colors whose weights sum to 16. It uses
integer arithmetic and truncates each channel independently.

leaf_index_sprites builds per-row lists from 128 aligned eight-byte object
records. Each list runs in descending object-index order. The modes field is
a bit mask of the modes present on that row. Use the index only while object
attributes remain stable. Bounds include wrapped coordinates and doubled
affine objects. Keep these buffers per renderer instance and avoid allocating
large arrays on small target stacks.

## Reuse background rows after small tile changes

Use `leaf_rows_begin_tracked` each frame to get a `LeafTilePages` mask of
changed 128-byte pages in the regular 64 KiB background region. A saved mask
costs 64 bytes per cached row or 10 KiB for 160 rows. On a rebuild, call
`leaf_tile_clear` on the row mask and `leaf_tile_mark` with the byte offset
of every page read. Include map entries, transparent tiles and both pages
of any read that crosses a boundary.

Invalidate every cached row whose mask overlaps the current changes using
`leaf_tile_overlap`, even on frames that do not display that row. Reset
all caches after skipping tracking or changing the layout. Keep separate
checks for changes in registers, scroll position, modes, and data outside
the tracked region. This only controls reuse of the background layer.
Continue calling `leaf_row_changed` and recomposing dirty rows as usual.

## Measure an input while playback is running

Use a test-only control whose handling changes a visible pixel and emits a
short diagnostic click through the regular mixer. Timestamp dispatch, the
first presentation containing that response and the first detected click on
the output monitor. Record all three on one monotonic clock. Run separate
unmodified playback checks for silence and dropped samples. Also check a
real menu because its own animations can introduce more delay.

Pipe a CSV with columns `input_us,visible_us,audible_us` into
`python3 tools/latency.py`. Include a row for every press, even a missed one.
Empty responses and non-monotonic inputs are rejected. A delay of 150 ms or
more on either path gives a nonzero exit status. The tool reports the
median, 95th percentile, maximum and miss count. It cannot measure a
physical speaker or display beyond the selected instrumentation points.

## Combining keyboard and pointer input

On the host, use one ButtonSources instance per player. The first physical
press sends a logical down edge. Releasing another binding for the same
button has no effect while the original press remains held.

```python
from host.input_sources import ButtonSources

edges = []
pad = ButtonSources(lambda button, down: edges.append((button, down)))
pad.press(("keyboard", 42), "A")
pad.press(("touch", 1), "A")
pad.release(("touch", 1))
assert edges == [("A", True)]
pad.release_all()
assert edges == [("A", True), ("A", False)]
```

Call release_all on focus loss or disconnect. For an X11 event loop, supply
a deferred callback such as Tk's after_idle, a physical keycode and the
original event timestamp. Adjacent up/down events with matching timestamps
are treated as auto-repeat. A new press with a different timestamp keeps
its own edge. Call release_all(notify=False) only if the guest also received
an explicit reset, such as a pause that releases every button.

## Verify delivery during continuous playback

Run `python3 tools/continuity.py < playback.csv` on one row of counters
per trial. Include this header.

```csv
frames,drawn,presented,mixed_pairs,received_pairs,monitor_blocks,peak,silent_blocks,lost_frames,transport_errors
```

Count actual updates, draws and presentations. Count stereo sample pairs
at both ends of the same transport before resampling. Use an independent
output monitor and record its block count, maximum absolute sample and
number of fully silent blocks between onset and end. Document the block
duration and use a signal expected to remain active. Split around
intentional pauses. The tool rejects an empty monitor, an all-zero signal,
unequal frame or sample counts, lost frames, errors or internal silence.

Verify sequence numbers and capture coverage separately. Matching totals
cannot detect a duplicated frame replacing a missing one or a dropout
shorter than a monitoring block.

## Limit redraws after a sprite edit

Use `leaf_rows_begin_objects` to track changes on the 240 × 160 surface.
It accepts the same inputs as `leaf_rows_begin_tracked` and an optional
background page mask. Rebuild all consumers after updating the header
because `LeafRows` now contains additional per-row state.

- Continue calling `leaf_row_changed` for each scanline. The final screen
  row can change even when its background remains reusable.
- `objects_dirty[y]` covers changes to object attributes, tiles and
  shared affine coefficients. Check the display and mosaic registers
  separately when retaining object geometry across frames.
- Invalidate cached colors for relevant palette edits. An object palette
  edit alone can reuse cached indices. Background colors can use
  `background_palette_changed`.
- Pass false for stability if any tile, palette or object memory may
  change during the scan. The next stable frame refreshes the snapshot.

With stable snapshots the tracker tests both tile strides, includes
wraparound, and treats affine or mosaic tile damage conservatively. It
checks old and new bounds when a sprite moves. The original entry points
still use conservative whole-surface invalidation for sprite tile edits.
