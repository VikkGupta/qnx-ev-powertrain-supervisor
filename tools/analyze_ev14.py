#!/usr/bin/env python3
"""Summarise CSV-like output from vehicle_dynamics_14dof."""
from __future__ import annotations

import argparse
import csv
import math
from pathlib import Path


def load_rows(path: Path) -> list[dict[str, float]]:
    raw_lines = path.read_text(encoding="utf-8").splitlines()
    header = next((line.lstrip("# ") for line in raw_lines if line.startswith("# t_s,")), None)
    data = [line for line in raw_lines if line.strip() and not line.startswith("#")]
    if header is None or not data:
        raise ValueError("No EV14 CSV header/data found. Check the input log.")
    lines = [header] + data
    rows: list[dict[str, float]] = []
    reader = csv.DictReader(lines)
    required = {"t_s", "vx_mps", "vy_mps", "roll_deg", "pitch_deg", "yaw_rate_degps",
                "FL_Fz_N", "FR_Fz_N", "RL_Fz_N", "RR_Fz_N"}
    if reader.fieldnames is None or not required.issubset(set(reader.fieldnames)):
        raise ValueError(f"Missing expected columns. Required: {', '.join(sorted(required))}")
    for raw in reader:
        row = {key: float(value) for key, value in raw.items() if value is not None}
        if not all(math.isfinite(value) for value in row.values()):
            raise ValueError("Non-finite value encountered in simulation log.")
        rows.append(row)
    if not rows:
        raise ValueError("No numeric data rows found.")
    return rows


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("log", type=Path, help="CSV-like output from vehicle_dynamics_14dof")
    args = parser.parse_args()
    rows = load_rows(args.log)
    final = rows[-1]
    speeds = [math.hypot(row["vx_mps"], row["vy_mps"]) for row in rows]
    yaw_rates = [row["yaw_rate_degps"] for row in rows]
    rolls = [row["roll_deg"] for row in rows]
    pitches = [row["pitch_deg"] for row in rows]
    loads = [row[key] for row in rows for key in ("FL_Fz_N", "FR_Fz_N", "RL_Fz_N", "RR_Fz_N")]
    print(f"Log: {args.log}")
    print(f"Samples: {len(rows)} | duration: {final['t_s']:.3f} s")
    print(f"Final speed: {speeds[-1]:.3f} m/s ({speeds[-1] * 3.6:.1f} km/h)")
    print(f"Peak |yaw rate|: {max(abs(value) for value in yaw_rates):.3f} deg/s")
    print(f"Peak |roll|: {max(abs(value) for value in rolls):.3f} deg")
    print(f"Peak |pitch|: {max(abs(value) for value in pitches):.3f} deg")
    print(f"Observed tire normal-load range: {min(loads):.1f} to {max(loads):.1f} N")
    print("Note: these are simulation outputs, not validated vehicle measurements.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
