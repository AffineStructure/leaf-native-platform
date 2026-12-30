# LEAF Native Platform

LEAF Native Platform is a C11 runtime for real-time interactive applications on
SH-4 systems. It provides frame pacing, input handling, RGB565 rendering, stereo
mixing, and save validation. The core runs on a desktop for development and
testing, and a Windows CE 5 adapter presents frames through GDI.

## Quick start

Run these commands with Make and a C11 compiler. The demo renders 120 frames
of a synthetic scene and prints the frame count, stereo sample count, and
display checksum.

```sh
make demo
make test
```

Run `make check` with Python 3 and a compiler that supports AddressSanitizer and
UndefinedBehaviorSanitizer. It adds sanitizer coverage, timing and playback
checks, and a repository file audit.

## Components

| Component | Responsibility |
| --- | --- |
| [Frame loop and input](platform/leaf.h) | Coordinates update, render, presentation, and vertical blank callbacks. |
| [Frame pacing](platform/leaf_pace.h) | Tracks fractional deadlines and checks audio queue readiness. |
| [Display and row reuse](platform/leaf_rows.h) | Tracks changed rows in tiled scenes. The display path scales 240 × 160 RGB565 input to a centered region on an 800 × 480 surface. |
| [Host input](host/input_sources.py) | Combines keyboard, pointer, and controller events into one logical button state. |
| [Audio mixer](docs/audio.md) | Mixes integer PCM with fractional sample timing, stereo gain, and clipping counters. |
| [Save validation](platform/leaf_save.h) | Validates both generations of a rotating 128 KiB save and selects the newest complete slot. |
| [Timing and continuity tools](tools/) | Measure input latency and frame cadence, and check frame and sample delivery. |

## SH-4 and Windows CE

On Linux, `make test-sh4` uses `sh4-linux-gnu-gcc` and `qemu-sh4` to run the C
tests under SH-4 Linux user-mode emulation. Set `SH4_CC` and `SH4_RUN` to use
different tool paths. Continuous integration runs the desktop checks with GCC
and Clang and runs the SH-4 tests in a separate job.

To build the Windows CE 5 probe, install an SH-4 GCC toolchain, binutils, and
Python 3 with `pyelftools`. Keep `mkpe.py`, `ce.h`, and `cecall.S` together
from the [LeafMod CE build tools](https://github.com/wbielak-stack/OSM2Leaf/tree/main/leafmod).

```sh
make ce LEAF_MKPE=/path/to/leafmod/zrodla/mkpe.py
```

The build produces `build/probe.exe` for little-endian SH-4. The probe opens a
GDI display context, presents 120 frames, and releases the context. Validate
graphics support in a simulator configured for the target image.

## Integration

Applications provide their own update logic, assets, and device integration.
The `LeafApp` callbacks connect the application to the frame loop. The sample
probe shows how to wire these callbacks.

- [Porting guide](docs/porting.md)
- [Example probe](examples/probe.c)
- [Audio integration guide](docs/audio.md)
- [Release and licensing status](RELEASE.md)
