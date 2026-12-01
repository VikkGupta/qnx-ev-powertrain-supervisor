#!/usr/bin/env python3
"""Strict schema-v1 validator for integrated EV14 vehicle-motion telemetry."""
from __future__ import annotations

import csv
import math
import re
import sys
from pathlib import Path

EXPECTED_COLUMNS = (
    "schema_version,time_s,sequence,x_m,y_m,u_mps,v_mps,w_mps,speed_mps,ax_mps2,ay_mps2,az_mps2,"
    "roll_deg,pitch_deg,yaw_deg,roll_rate_degps,pitch_rate_degps,yaw_rate_degps,"
    "FL_Fz_N,FR_Fz_N,RL_Fz_N,RR_Fz_N,FL_friction_util,FR_friction_util,RL_friction_util,RR_friction_util,"
    "steering_deg,accelerator_0_1,brake_0_1,road_mu,steering_target_deg,"
    "requested_front_motor_torque_Nm,requested_rear_motor_torque_Nm,"
    "applied_front_motor_torque_Nm,applied_rear_motor_torque_Nm,"
    "front_motor_speed_radps,rear_motor_speed_radps,"
    "front_motor_mechanical_power_W,rear_motor_mechanical_power_W,"
    "battery_soc_pct,battery_ocv_V,battery_voltage_V,battery_current_A,battery_terminal_power_W,"
    "battery_internal_loss_W,battery_temp_true_C,battery_temp_reported_C,observer_temp_C,"
    "thermal_residual_C,voltage_residual_V,terminal_power_residual_W,conversion_residual_W,soc_current_residual,"
    "discharge_limit_W,charge_limit_W,actual_regen_wheel_torque_Nm,"
    "FL_brake_torque_Nm,FR_brake_torque_Nm,RL_brake_torque_Nm,RR_brake_torque_Nm,"
    "powertrain_limit_flags,integrity_flags,persistent_integrity_flags,motion_flags,motion_verdict,motion_mode"
).split(",")
FLAG_FIELDS = {
    "powertrain_limit_flags": 0x1FF,
    "integrity_flags": 0xFF,
    "persistent_integrity_flags": 0xFF,
    "motion_flags": 0x0F,
}
HEX_RE = re.compile(r"^0x[0-9A-Fa-f]{8}$")
INTEGER_RE = re.compile(r"^[0-9]+$")
VALID_MODES = {"NORMAL", "DEGRADED", "SAFE"}
VALID_VERDICTS = {"0", "1", "2"}


def fail(message: str) -> int:
    print(f"FAIL: {message}")
    return 1


def main(path: str) -> int:
    file = Path(path)
    if not file.exists():
        print(f"Telemetry file not found: {file}")
        return 2

    try:
        with file.open(newline="", encoding="utf-8-sig") as handle:
            reader = csv.DictReader(handle, strict=True)
            if reader.fieldnames is None:
                return fail("CSV has no header")
            if len(reader.fieldnames) != len(set(reader.fieldnames)):
                return fail("duplicate column names in header")
            if reader.fieldnames != EXPECTED_COLUMNS:
                missing = sorted(set(EXPECTED_COLUMNS) - set(reader.fieldnames))
                extra = sorted(set(reader.fieldnames) - set(EXPECTED_COLUMNS))
                return fail(f"schema-v1 header mismatch (missing={missing}, extra={extra}, order_or_name_mismatch={not missing and not extra})")
            rows = list(reader)
    except (OSError, UnicodeError, csv.Error) as exc:
        return fail(f"cannot parse CSV: {exc}")

    if not rows:
        return fail("no telemetry records")

    excluded = set(FLAG_FIELDS) | {"motion_verdict", "motion_mode", "sequence", "schema_version"}
    prev_t: float | None = None
    prev_seq: int | None = None
    for idx, row in enumerate(rows, start=2):
        if None in row or any(value is None for value in row.values()):
            return fail(f"wrong field count at CSV row {idx}")
        if row["schema_version"] != "1":
            return fail(f"unsupported schema_version at row {idx}: {row['schema_version']!r}")
        if not INTEGER_RE.fullmatch(row["sequence"]):
            return fail(f"invalid integer sequence at row {idx}")
        seq = int(row["sequence"])
        if seq <= 0:
            return fail(f"sequence must be positive at row {idx}")
        if row["motion_mode"] not in VALID_MODES:
            return fail(f"invalid motion_mode at row {idx}: {row['motion_mode']!r}")
        if row["motion_verdict"] not in VALID_VERDICTS:
            return fail(f"invalid motion_verdict at row {idx}: {row['motion_verdict']!r}")

        for name, mask in FLAG_FIELDS.items():
            value = row[name]
            if not HEX_RE.fullmatch(value):
                return fail(f"invalid hexadecimal {name} at row {idx}")
            if int(value, 16) & ~mask:
                return fail(f"unknown {name} bits at row {idx}: {value}")

        try:
            numeric = {key: float(value) for key, value in row.items() if key not in excluded}
        except (ValueError, TypeError) as exc:
            return fail(f"non-numeric field at CSV row {idx}: {exc}")
        if not all(math.isfinite(value) for value in numeric.values()):
            return fail(f"non-finite numeric field at CSV row {idx}")

        t = numeric["time_s"]
        soc = numeric["battery_soc_pct"]
        voltage = numeric["battery_voltage_V"]
        speed = numeric["speed_mps"]
        road_mu = numeric["road_mu"]
        if t <= 0.0:
            return fail(f"time must be positive at row {idx}")
        if prev_t is not None and not (t > prev_t and seq == prev_seq + 1):
            return fail(f"non-monotonic time or sequence gap at row {idx}")
        if not (5.0 - 1e-6 <= soc <= 95.0 + 1e-6):
            return fail(f"SOC outside configured operating envelope at row {idx}")
        if not (400.0 < voltage < 900.0):
            return fail(f"pack voltage outside expected 800-V-class range at row {idx}")
        if not (0.0 <= speed <= 150.0):
            return fail(f"vehicle speed outside validation envelope at row {idx}")
        if not (0.05 <= road_mu <= 1.5):
            return fail(f"road friction outside supported range at row {idx}")
        prev_t, prev_seq = t, seq

    print(f"Telemetry validation PASSED: {len(rows)} records, {len(EXPECTED_COLUMNS)} columns, t={rows[0]['time_s']}–{rows[-1]['time_s']} s.")
    print(f"Final mode={rows[-1]['motion_mode']}; SOC={float(rows[-1]['battery_soc_pct']):.3f}%; pack voltage={float(rows[-1]['battery_voltage_V']):.2f} V.")
    return 0


if __name__ == "__main__":
    if len(sys.argv) != 2:
        print("Usage: python tools/validate_motion_telemetry.py <telemetry.csv>")
        raise SystemExit(2)
    raise SystemExit(main(sys.argv[1]))
