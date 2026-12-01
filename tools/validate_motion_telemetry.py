#!/usr/bin/env python3
"""Validate the schema and numeric integrity of v0.4.3 integrated CSV telemetry."""
from __future__ import annotations
import csv
import math
import sys
from pathlib import Path

REQUIRED = {
    "schema_version", "time_s", "sequence", "x_m", "y_m", "speed_mps",
    "roll_deg", "pitch_deg", "yaw_deg", "FL_Fz_N", "FR_Fz_N", "RL_Fz_N", "RR_Fz_N",
    "battery_soc_pct", "battery_voltage_V", "battery_current_A", "battery_terminal_power_W",
    "battery_temp_true_C", "observer_temp_C", "thermal_residual_C", "voltage_residual_V", "steering_target_deg",
    "powertrain_limit_flags", "integrity_flags", "persistent_integrity_flags", "motion_verdict", "motion_mode",
}

def main(path: str) -> int:
    file = Path(path)
    if not file.exists():
        print(f"Telemetry file not found: {file}")
        return 2
    with file.open(newline="", encoding="utf-8") as handle:
        reader = csv.DictReader(handle)
        if reader.fieldnames is None:
            print("FAIL: CSV has no header")
            return 1
        missing = REQUIRED - set(reader.fieldnames)
        if missing:
            print(f"FAIL: missing columns: {sorted(missing)}")
            return 1
        rows = list(reader)
    if not rows:
        print("FAIL: no telemetry records")
        return 1
    prev_t = None
    prev_seq = None
    for idx, row in enumerate(rows, start=2):
        try:
            t = float(row["time_s"])
            seq = int(row["sequence"])
            soc = float(row["battery_soc_pct"])
            voltage = float(row["battery_voltage_V"])
            numeric = [float(v) for k, v in row.items() if k not in {
                "powertrain_limit_flags", "integrity_flags", "persistent_integrity_flags",
                "motion_flags", "motion_verdict", "motion_mode", "sequence", "schema_version"
            }]
        except (ValueError, TypeError) as exc:
            print(f"FAIL: non-numeric field at CSV row {idx}: {exc}")
            return 1
        if not all(math.isfinite(x) for x in numeric):
            print(f"FAIL: non-finite numeric field at CSV row {idx}")
            return 1
        if prev_t is not None and not (t > prev_t and seq == prev_seq + 1):
            print(f"FAIL: non-monotonic time or sequence gap at row {idx}")
            return 1
        if not (5.0 - 1e-6 <= soc <= 95.0 + 1e-6):
            print(f"FAIL: SOC outside configured operating envelope at row {idx}")
            return 1
        if not (400.0 < voltage < 900.0):
            print(f"FAIL: pack voltage outside expected 800-V-class range at row {idx}")
            return 1
        prev_t, prev_seq = t, seq
    print(f"Telemetry validation PASSED: {len(rows)} records, {len(reader.fieldnames)} columns, t={rows[0]['time_s']}–{rows[-1]['time_s']} s.")
    print(f"Final mode={rows[-1]['motion_mode']}; SOC={float(rows[-1]['battery_soc_pct']):.3f}%; pack voltage={float(rows[-1]['battery_voltage_V']):.2f} V.")
    return 0

if __name__ == "__main__":
    if len(sys.argv) != 2:
        print("Usage: python tools/validate_motion_telemetry.py <telemetry.csv>")
        raise SystemExit(2)
    raise SystemExit(main(sys.argv[1]))
