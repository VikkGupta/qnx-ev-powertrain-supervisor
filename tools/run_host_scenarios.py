#!/usr/bin/env python3
"""Run repeatable v0.4.4 integrated manoeuvres and record a compact summary."""
from __future__ import annotations

import csv
import json
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
EXE = ROOT / "build" / ("vehicle_motion_system_host.exe" if sys.platform == "win32" else "vehicle_motion_system_host")
VALIDATOR = ROOT / "tools" / "validate_motion_telemetry.py"
OUTPUT = ROOT / "results" / "reports" / "v044_host_scenario_matrix.json"
SCENARIO_DIR = ROOT / "results" / "scenarios"

CASES = [
    {"name": "nominal_steering_acceleration", "args": [5, 40, 2, 0.35, 0, 0.95], "expected_mode": "NORMAL"},
    {"name": "straight_line_acceleration", "args": [5, 40, 0, 0.40, 0, 0.95], "expected_mode": "NORMAL"},
    {"name": "straight_line_braking_regeneration", "args": [5, 80, 0, 0, 0.50, 0.95], "expected_mode": "NORMAL"},
    {"name": "low_friction_turn", "args": [5, 30, 8, 0.20, 0, 0.30], "expected_mode": "DEGRADED"},
]


def main() -> int:
    if not EXE.exists():
        print(f"Integrated host executable not found: {EXE}")
        return 2

    results = []
    SCENARIO_DIR.mkdir(parents=True, exist_ok=True)
    for case in CASES:
        csv_path = SCENARIO_DIR / f"v044_{case['name']}.csv"
        with csv_path.open("w", encoding="utf-8", newline="") as handle:
            run = subprocess.run(
                [str(EXE), *map(str, case["args"])],
                stdout=handle,
                stderr=subprocess.PIPE,
                text=True,
                cwd=ROOT,
                check=False,
            )
        if run.returncode != 0:
            print(f"FAIL {case['name']}: {run.stderr.strip()}")
            return run.returncode or 1

        validation = subprocess.run(
            [sys.executable, str(VALIDATOR), str(csv_path)],
            capture_output=True,
            text=True,
            cwd=ROOT,
            check=False,
        )
        if validation.returncode != 0:
            print(f"FAIL {case['name']} telemetry validation: {validation.stdout}{validation.stderr}")
            return validation.returncode

        with csv_path.open("r", encoding="utf-8", newline="") as handle:
            reader = csv.DictReader(handle)
            rows = list(reader)
        if not rows:
            print(f"FAIL {case['name']}: no records")
            return 1
        first, last = rows[0], rows[-1]
        modes = {mode: sum(1 for row in rows if row["motion_mode"] == mode)
                 for mode in ("NORMAL", "DEGRADED", "SAFE")}
        verdicts = {label: sum(1 for row in rows if row["motion_verdict"] == str(code))
                    for label, code in (("ACCEPT", 0), ("LIMIT", 1), ("REJECT", 2))}
        integrity_rows = sum(
            1 for row in rows
            if int(row["integrity_flags"], 16) != 0 or int(row["persistent_integrity_flags"], 16) != 0
        )
        record = {
            "name": case["name"],
            "csv_file": str(csv_path.relative_to(ROOT)).replace("\\", "/"),
            "arguments": case["args"],
            "control_records": len(rows),
            "duration_s": float(last["time_s"]),
            "final_speed_kph": round(float(last["speed_mps"]) * 3.6, 4),
            "initial_soc_pct": round(float(first["battery_soc_pct"]), 5),
            "final_soc_pct": round(float(last["battery_soc_pct"]), 5),
            "final_battery_temperature_c": round(float(last["battery_temp_true_C"]), 5),
            "final_mode": last["motion_mode"],
            "mode_records": modes,
            "motion_verdict_records": verdicts,
            "integrity_flag_records": integrity_rows,
            "run_summary": run.stderr.strip(),
            "telemetry_validation": validation.stdout.strip(),
        }
        if record["final_mode"] != case["expected_mode"]:
            print(f"FAIL {case['name']}: expected mode {case['expected_mode']}, got {record['final_mode']}")
            return 1
        if integrity_rows != 0:
            print(f"FAIL {case['name']}: unexpected integrity flags in {integrity_rows} records")
            return 1
        if case["name"] == "straight_line_braking_regeneration":
            if record["final_soc_pct"] <= record["initial_soc_pct"]:
                print("FAIL braking case: SOC did not increase under regenerative braking")
                return 1
            if record["final_speed_kph"] >= 80.0:
                print("FAIL braking case: vehicle did not decelerate")
                return 1
        if case["name"] == "low_friction_turn" and verdicts["LIMIT"] == 0:
            print("FAIL low-friction case: expected a LIMIT verdict")
            return 1
        results.append(record)
        print(f"PASS {case['name']}: mode={record['final_mode']}, "
              f"speed={record['final_speed_kph']:.2f} km/h, "
              f"SOC={record['final_soc_pct']:.3f}%, integrity rows={integrity_rows}")

    report = {
        "release": "0.4.4",
        "test_type": "host integrated scenario matrix",
        "evidence_boundary": "Host simulation only; not QNX target or physical-vehicle validation.",
        "case_count": len(results),
        "cases": results,
    }
    OUTPUT.parent.mkdir(parents=True, exist_ok=True)
    OUTPUT.write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
    print(f"Scenario matrix PASSED: {len(results)} cases. Report: {OUTPUT.relative_to(ROOT)}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
