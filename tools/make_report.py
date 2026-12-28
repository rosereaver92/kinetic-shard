"""Build the offline report data from this project's raw frame records."""
from __future__ import annotations

import csv
import json
from pathlib import Path

from analyze import analyze

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / "docs" / "captures"
CAPTURES = (("preview-base", "4K · Base", 120), ("preview-fg", "4K · FG", 120))


def build() -> None:
    data = []
    for stem, label, skipped in CAPTURES:
        path = OUT / f"{stem}.csv"
        report = analyze(path, skipped, 8.33)
        with path.open(encoding="utf-8-sig", newline="") as stream:
            frames = [
                [int(row["frame"]), *[round(float(row[name]), 4) for name in
                 ("gpu_ms", "dxr_ms", "upscale_ms", "actors_tlas_wait_ms")]]
                for row in csv.DictReader(stream) if int(row["frame"]) >= skipped
            ]
        data.append({"label": label, "stamp": report, "points": frames})
    output = "window.KineticRuns=" + json.dumps(data, ensure_ascii=False, allow_nan=False, separators=(",", ":")) + ";\n"
    (ROOT / "docs" / "runs.js").write_text(output, encoding="utf-8")


if __name__ == "__main__":
    build()
