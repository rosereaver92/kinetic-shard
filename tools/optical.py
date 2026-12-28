"""Match switch and optical edges on one acquisition clock. Never estimates missing trials."""
from __future__ import annotations

import argparse
import csv
import json
import math
from collections.abc import Iterable
from pathlib import Path


def measure(samples: Iterable[tuple[float, float, float]], switch: float, light: float,
            max_period_us: float = 100.0) -> dict[str, object]:
    """Active-high channels. First rising threshold crossing, with 4 ms contact debounce."""
    last_t: float | None = None
    last_press = -math.inf
    pending: float | None = None
    prev_switch = prev_light = False
    latencies = []
    missed = orphan = samples_read = 0
    worst_gap = 0.0
    for t, s, p in samples:
        samples_read += 1
        if not all(math.isfinite(v) for v in (t, s, p)):
            raise ValueError(f"Nonfinite sample {samples_read}")
        button, bright = s >= switch, p >= light
        if last_t is None:
            if button or bright:
                raise ValueError("Start with both channels below threshold")
        else:
            if t <= last_t or t - last_t > max_period_us + 1e-6:
                raise ValueError(f"Clock discontinuity or sample rate too low at {samples_read}")
            worst_gap = max(worst_gap, t - last_t)
        if pending is not None and t - pending > 200000:
            missed += 1
            pending = None
        if button and not prev_switch and t - last_press > 4000:
            if pending is not None:
                missed += 1
            if t - last_press < 300000:
                raise ValueError("Space guard attempts by at least 300 ms")
            last_press = pending = t
        if bright and not prev_light:
            if pending is None:
                orphan += 1
            else:
                latencies.append((t - pending) / 1000)
                pending = None
        last_t = t
        prev_switch, prev_light = button, bright
    if pending is not None:
        missed += 1
    if not latencies:
        raise ValueError("No matching electrical and optical edges")
    ordered = sorted(latencies)
    n = len(ordered)
    return {
        "sample_count": samples_read, "paired_trials": n, "unanswered": missed,
        "unmatched_light_pulses": orphan, "max_sample_gap_us": worst_gap,
        "p50_ms": ordered[math.ceil(0.5 * n) - 1], "p95_ms": ordered[math.ceil(0.95 * n) - 1],
        "p99_ms": ordered[math.ceil(0.99 * n) - 1], "max_ms": ordered[-1],
        "observed_under_28_ms": n >= 100 and not (missed or orphan) and ordered[-1] + worst_gap / 1000 < 28,
        "latencies_ms": latencies,
    }


def main() -> int:
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("csv", type=Path)
    p.add_argument("--switch", type=float, required=True, help="Electrical rising threshold in capture units")
    p.add_argument("--light", type=float, required=True, help="Optical rising threshold in capture units")
    args = p.parse_args()
    with args.csv.open(newline="", encoding="utf-8-sig") as source:
        rows = csv.DictReader(source)
        if rows.fieldnames != ["t_us", "switch", "photodiode"]:
            p.error("Expected t_us,switch,photodiode on a common timebase")
        report = measure(((float(r["t_us"]), float(r["switch"]), float(r["photodiode"])) for r in rows),
                         args.switch, args.light)
    print(json.dumps(report, indent=2, allow_nan=False))
    return 0 if report["observed_under_28_ms"] else 1


if __name__ == "__main__":
    raise SystemExit(main())
