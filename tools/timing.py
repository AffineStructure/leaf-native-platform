"""Read sequence,present_us CSV from standard input. Refuse missing frames."""
import csv
import json
import math
import sys


def summarize(rows, window=60):
    if window < 1:
        raise ValueError("Positive window required")
    stamps = []
    prev = None
    for number, microseconds in rows:
        if prev is not None and number != prev + 1:
            raise ValueError(f"Expected frame {prev + 1}, got {number}")
        if stamps and microseconds <= stamps[-1]:
            raise ValueError("Non-monotonic presentation time")
        prev = number
        stamps.append(microseconds)
    if len(stamps) < 2:
        raise ValueError("At least two timestamps required")
    gaps = sorted(b-a for a, b in zip(stamps, stamps[1:]))
    rate = len(gaps)*1e6/(stamps[-1]-stamps[0])
    periods = [b-a for a, b in zip(stamps, stamps[window:])]
    return {
        "frames": len(stamps),
        "fps": round(rate, 3),
        "p95_ms": gaps[math.ceil(0.95*len(gaps))-1]/1000,
        "longest_ms": gaps[-1]/1000,
        "window_frames": window,
        "slowest_window_fps": round(window*1e6/max(periods), 3) if periods else None,
        "over_25_ms": sum(n > 25000 for n in gaps),
    }


if __name__ == "__main__":
    data = csv.DictReader(sys.stdin)
    try:
        print(json.dumps(summarize((int(row["sequence"]), int(row["present_us"]))
                                   for row in data), indent=2))
    except (KeyError, ValueError, TypeError) as exc:
        sys.exit(f"Invalid frame trace. {exc}")
