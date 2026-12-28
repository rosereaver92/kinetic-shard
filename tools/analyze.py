"""Audit Kinetic Shard graphics timestamps and optional process-scoped PresentMon CSVs."""
from __future__ import annotations

import argparse
import collections
import csv
import json
import math
import statistics
from pathlib import Path
from typing import Any

PASS_NAMES = (
    "static_ms", "actors_tlas_wait_ms", "particles_ms", "dxr_ms",
    "shade_bloom_ms", "upscale_ms", "hud_ms", "fg_prepare_ms", "final_ms",
)
CALLBACKS = ("interpolation_ms", "composite_real_ms", "composite_generated_ms")


def read(path: Path) -> list[dict[str, str]]:
    with path.open(encoding="utf-8-sig", newline="") as stream:
        return list(csv.DictReader(stream))


def stats(series: list[float]) -> dict[str, int | float]:
    if not series:
        return {"n": 0}
    samples = sorted(series)
    n = len(samples)
    if any(v < 0 or not math.isfinite(v) for v in samples):
        raise ValueError("Invalid duration")

    def pct(q: int) -> float:
        return round(samples[math.ceil(q * n / 100) - 1], 6)

    return {
        "n": n, "mean": round(statistics.fmean(samples), 6), "p50": pct(50),
        "p95": pct(95), "p99": pct(99), "max": round(samples[-1], 6),
    }


def values(rows: list[dict[str, str]], key: str) -> list[float]:
    return [float(r[key]) for r in rows if r[key] not in ("", "NA")]


def analyze(path: Path, warmup: int, limit: float) -> dict[str, Any]:
    rows = read(path)
    if len(rows) <= warmup:
        raise ValueError(f"{path.name} has no frames after warm-up")
    if any(int(r["frame"]) != i for i, r in enumerate(rows)):
        raise ValueError(f"Missing, duplicate or reordered frame in {path.name}")
    for r in rows:
        error = abs(sum(float(r[k]) for k in PASS_NAMES) - float(r["gpu_ms"]))
        if error > 0.00001:
            raise ValueError(f"Pass sum mismatch on {path.name} frame {r['frame']}")
    active = rows[warmup:]
    queue = "task" if "async_skin" in rows[0] else "async" if "skin_async_ms" in rows[0] else "inline"
    fields = (*PASS_NAMES, "gpu_ms", "host_interval_ms", f"skin_{queue}_ms", f"refit_{queue}_ms")
    data = {field: stats(values(active, field)) for field in fields}
    gpu = values(active, "gpu_ms")
    missed = sum(t > limit for t in gpu)
    report: dict[str, Any] = {
        "capture": path.name, "raw_frames": len(rows), "warmup": warmup,
        "gpu_limit_ms": limit, "over_limit": missed,
        "over_limit_percent": round(missed * 100 / len(active), 4),
        "base_p95_pass": data["gpu_ms"]["p95"] <= limit,
        "base_p99_pass": data["gpu_ms"]["p99"] <= limit,
        "all_base_frames_pass": missed == 0,
        "base_submit_hz": round(1000 / statistics.fmean(values(active, "host_interval_ms")), 3),
        "durations_ms": data,
    }
    # The simulated 120 Hz scripted duel visits actors at the recorded boundaries.
    # Derive boundaries from renderer state instead of approximate wall-clock bins.
    log = path.with_suffix(".log")
    if queue == "task":
        choices = [int(r["async_skin"]) for r in rows]
        if any(c not in (0, 1) for c in choices) or choices != sorted(choices, reverse=True):
            raise ValueError("Invalid adaptive queue transitions")
        report["async_frames_including_warmup"] = sum(choices)
        report["inline_frames_including_warmup"] = len(rows) - sum(choices)
    if log.exists():
        import re
        changes = re.findall(r"Active actor set (\d+), triangles (\d+), base frame (\d+)", log.read_text(encoding="utf-8"))
        if changes:
            by_actor: dict[str, list[float]] = collections.defaultdict(list)
            events = {int(i): actor for actor, _, i in changes}
            current = "unknown"
            for idx, row in enumerate(rows):
                current = events.get(idx, current)
                if idx >= warmup:
                    by_actor[current].append(float(row["dxr_ms"]))
            report["ray_dispatch_by_actor_ms"] = {k: stats(v) for k, v in by_actor.items()}
    callback_path = path.with_name(path.stem + "-callbacks.csv")
    if callback_path.exists():
        callbacks = read(callback_path)
        if len(callbacks) != len(rows) or any(row["frame"] != ref["frame"] for row, ref in zip(callbacks, rows, strict=True)):
            raise ValueError("Callback frame identifiers differ from the base capture")
        callbacks = callbacks[warmup:]
        report["callback_ms"] = {name: stats(values(callbacks, name)) for name in CALLBACKS}
        report["incomplete_callback_frame_ids"] = [
            int(r["frame"]) for r in callbacks if any(r[k] in ("", "NA") for k in CALLBACKS)
        ]
        # Work per source frame is a useful stress bound. This is not a timeline
        # of displayed frames, nor is it the sum of separate pass percentiles.
        report["graphics_work_sum_ms"] = stats([
            base + sum(float(cb[k]) for k in CALLBACKS)
            for base, cb in zip(gpu, callbacks, strict=True)
            if all(cb[k] not in ("", "NA") for k in CALLBACKS)
        ])
    pm = path.with_name(path.stem + "-presentmon.csv")
    if pm.exists():
        frames = read(pm)
        if not frames or any(r["Application"].lower() != "kineticshard.exe" for r in frames):
            raise ValueError("PresentMon input was empty or not scoped to the game")
        chains: dict[str, list[dict[str, str]]] = collections.defaultdict(list)
        for row in frames:
            chains[row["SwapChainAddress"]].append(row)
        display = []
        for chain in chains.values():
            # PresentMon can start part-way through a run. Include the whole
            # trace and discard only empty or zero-duration display intervals.
            displayed = [t for t in values(chain, "MsBetweenDisplayChange") if t > 0]
            display.append({
                "events": len(chain),
                "modes": dict(collections.Counter(r["PresentMode"] for r in chain)),
                "types_as_reported": dict(collections.Counter(r["FrameType"] for r in chain)),
                "display_period_ms": stats(displayed),
                "display_change_hz": round(1000 / statistics.fmean(displayed), 3) if displayed else None,
                "time_until_displayed_ms": stats(values(chain, "MsUntilDisplayed")),
                "present_interval_ms": stats(values(chain, "MsBetweenPresents")),
            })
        report["presentation"] = display
    return report


def main() -> int:
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("captures", nargs="+", type=Path)
    p.add_argument("--warmup", type=int, default=120)
    p.add_argument("--limit", type=float, default=8.33)
    p.add_argument("--gate", choices=("p95", "p99", "all"))
    args = p.parse_args()
    if args.warmup < 0 or not math.isfinite(args.limit) or args.limit <= 0:
        p.error("Warm-up must be nonnegative and the limit must be finite and positive")
    failed = False
    for path in args.captures:
        report = analyze(path, args.warmup, args.limit)
        dest = path.with_name(path.stem + "-summary.json")
        dest.write_text(json.dumps(report, indent=2, allow_nan=False) + "\n", encoding="utf-8")
        gpu = report["durations_ms"]["gpu_ms"]
        print(path.stem, f"n={gpu['n']} p50={gpu['p50']:.3f} p95={gpu['p95']:.3f} p99={gpu['p99']:.3f} ms",
              f"missed={report['over_limit']} submits/s={report['base_submit_hz']}")
        if "presentation" in report:
            print("  Display change Hz by chain", [r["display_change_hz"] for r in report["presentation"]])
        if "callback_ms" in report:
            print("  Callback spans, graphics work sum", report["graphics_work_sum_ms"])
            if report["incomplete_callback_frame_ids"]:
                print("  Incomplete callback IDs", report["incomplete_callback_frame_ids"])
        if args.gate:
            key = "all_base_frames_pass" if args.gate == "all" else f"base_{args.gate}_pass"
            failed |= not report[key] or bool(report.get("incomplete_callback_frame_ids"))
    return int(failed)


if __name__ == "__main__":
    raise SystemExit(main())
