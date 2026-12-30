# LEAF Native Platform

A small C platform for porting games to Windows CE on SH-4. It grew out of
experiments running two native game builds in a stationary Nissan LEAF head
unit emulator. The application brings its own game logic. This project handles
the frame loop, buttons, display, sound timing, mixer and save validation.

**Start with `make demo`.** The example runs a moving square through 120 frames
of input, rasterization, presentation and silent audio. It needs a C11 compiler
and Make. No game data, firmware, network access or sound device is needed.

```sh
make demo
make test
make check
```

On the test machines the demo printed `120 frames, 44301 stereo frames, LCD
f2037ec5`. The last value is a diagnostic checksum over the little-endian
800 × 480 surface. `make check` also runs the address and undefined-behavior
sanitizers, timing and latency tests and a Python 3 file audit. The audit uses the
index in a Git checkout. Stage intended file additions before running it.

## What runs where

| Component | Interface |
| --- | --- |
| [Frame loop and controls](platform/leaf.h) | Supply step, render, present, VBlank and additional sound callbacks |
| [Display](platform/leaf.c) | Scale 240 × 160 RGB565 pixels by 3 and center them with 40-pixel margins |
| [Retained rows](platform/leaf_rows.h) | Reuse pixels only when the inputs for that row are unchanged |
| [Input sources](host/input_sources.py) | Keep a button held while any keyboard, pointer or controller binding remains down |
| [Frame pacing](platform/leaf_pace.h) | Fractional deadlines, audio queue readiness and wrap-safe microsecond timing |
| [Latency audit](tools/latency.py) | Check input-to-picture and input-to-sound timestamps against a strict threshold |
| [Windows CE](platform/wince.c) | A GDI surface and a local clock through the external SH-4 ABI bridge |
| [Stereo mixer](docs/audio.md) | Integer PCM, chip channels, sample-rate conversion and output counters |
| [Save slots](platform/leaf_save.h) | Validate both generations of a rotating 128 KiB flash save using a supplied layout |
| [Frame analysis](tools/timing.py) | Detect sequence gaps and report presentation times and the slowest rolling window |

The private port uses the core display, input, retained-row and mixer code.
It has its own head-unit display transport. The standalone CE example uses
GDI, which lets a new application supply a normal device context. The private
game adapters, rendering dependencies, emulator, linked applications, original
games, firmware, recordings and test saves are outside this repository.

## SH-4 and Windows CE

On Linux, `make test-sh4` needs sh4-linux-gnu-gcc and qemu-sh4. Override SH4_CC
and SH4_RUN to select other tool paths. It runs the same C tests with a
freestanding Linux entry point. It does not boot Windows CE.

For a CE executable, provide an external SH-4 GCC toolchain, binutils,
Python 3 with pyelftools, and a local copy of the
[LeafMod CE build tools](https://github.com/wbielak-stack/OSM2Leaf/tree/main/leafmod).
Keep mkpe.py, ce.h and cecall.S together. From the repository root run

```sh
make ce LEAF_MKPE=/path/to/leafmod/zrodla/mkpe.py
```

This compiles [the example](examples/probe.c) to `build/probe.exe` for CE 5
on little-endian SH-4. Its CE entry point opens a screen DC, presents 120
frames and releases the DC. The cross-build and PE format have been checked.
GDI support depends on the target image. Use a disposable simulator session.
No flashing or on-car installation tools are provided.

## Bring your own application

Read the [porting guide](docs/porting.md) and [audio notes](docs/audio.md).
For an example of the host callbacks, see [probe.c](examples/probe.c).
The platform is experimental. A game integration still needs its own source,
resource loader, graphics logic and tested save layout. Check the
[release checklist](RELEASE.md) before redistributing code.
