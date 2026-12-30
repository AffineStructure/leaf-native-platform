"""Validate counters from a continuous playback test with an active signal."""
import csv
import json
import sys

COLUMNS = (
    "frames", "drawn", "presented", "mixed_pairs", "received_pairs",
    "monitor_blocks", "peak", "silent_blocks", "lost_frames", "transport_errors",
)


def summarize(rows):
    """Use deltas from one run per row, excluding intentional pauses."""
    totals = dict.fromkeys(COLUMNS, 0)
    runs = 0
    for runs, row in enumerate(rows, 1):
        for key in COLUMNS:
            if type(row[key]) is not int or row[key] < 0:
                raise ValueError(f"Run {runs} has an invalid {key} counter")
        if not row["frames"] or row["frames"] != row["drawn"] or row["frames"] != row["presented"]:
            raise ValueError(f"Run {runs} has missing or extra frames")
        if not row["mixed_pairs"] or row["mixed_pairs"] != row["received_pairs"]:
            raise ValueError(f"Run {runs} has missing or extra audio samples")
        if not row["monitor_blocks"] or not row["peak"]:
            raise ValueError(f"Run {runs} has no monitored signal")
        for key in ("silent_blocks", "lost_frames", "transport_errors"):
            if row[key]:
                raise ValueError(f"Run {runs} has {key} = {row[key]}")
        for key in COLUMNS:
            if key == "peak":
                totals[key] = max(totals[key], row[key])
            else:
                totals[key] += row[key]
    if not runs:
        raise ValueError("No playback runs")
    return dict(runs=runs, **totals)


def read_csv(source):
    data = csv.DictReader(source)
    if not data.fieldnames or len(data.fieldnames) != len(set(data.fieldnames)):
        raise ValueError("Missing or duplicate column names")
    for row in data:
        if None in row:
            raise ValueError("Unexpected extra column")
        yield {k: int(row[k]) for k in COLUMNS}


if __name__ == "__main__":
    try:
        print(json.dumps(summarize(read_csv(sys.stdin)), indent=2))
    except (ValueError, KeyError, TypeError, csv.Error) as exc:
        sys.exit(f"Invalid playback trace {exc}")
