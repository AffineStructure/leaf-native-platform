"""Audit input_us,visible_us,audible_us events measured on one monotonic clock."""
import csv
import json
import math
import statistics
import sys


def summarize(rows, limit_us=150000):
    pairs = []
    for press, video, audio in rows:
        if video < press or audio < press:
            raise ValueError("Response predates input")
        if pairs and press <= pairs[-1][0]:
            raise ValueError("Duplicate or unordered input")
        pairs.append((press, video-press, audio-press))
    if not pairs or limit_us <= 0:
        raise ValueError("Supply valid samples and a positive threshold")
    result = {"events": len(pairs), "strict_limit_ms": limit_us/1000}
    for i, name in [(1, "visible"), (2, "audible")]:
        delay = sorted(p[i] for p in pairs)
        result[name] = {
            "median_ms": statistics.median(delay)/1000,
            "p95_ms": delay[math.ceil(0.95*len(delay))-1]/1000,
            "max_ms": max(delay)/1000,
            "misses": sum(t >= limit_us for t in delay),
        }
    return result


if __name__ == "__main__":
    try:
        data = csv.DictReader(sys.stdin)
        stats = summarize((int(row["input_us"]), int(row["visible_us"]), int(row["audible_us"]))
                          for row in data)
    except (KeyError, ValueError, TypeError) as exc:
        sys.exit(f"Invalid input trace. {exc}")
    print(json.dumps(stats, indent=2))
    if stats["visible"]["misses"] or stats["audible"]["misses"]:
        sys.exit(1)
