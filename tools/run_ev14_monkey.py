#!/usr/bin/env python3
"""Deterministic CLI and CSV-parser adversarial probes for EV14 v0.4.4.

This is an offline host-side test. It does not connect to QNX or hardware.
Known weaknesses are reported as FINDINGS and cause exit code 2 so they cannot
be mistaken for a clean acceptance result.
"""
from __future__ import annotations

import argparse
import csv
import json
import math
import os
import subprocess
import sys
import tempfile
from pathlib import Path
from typing import Any


def run_cli_case(exe: Path, args: list[str], should_reject: bool, label: str) -> dict[str, Any]:
    with open(os.devnull, "wb") as sink:
        proc = subprocess.run([str(exe), *args], stdout=sink, stderr=subprocess.PIPE,
                              cwd=exe.resolve().parents[1], check=False)
    rejected = proc.returncode != 0
    ok = rejected if should_reject else not rejected
    state = "PASS" if ok else "FINDING"
    print(f"[{state}] CLI {label}: exit={proc.returncode}; expected_reject={should_reject}")
    return {"category": "cli", "name": label, "exit_code": proc.returncode,
            "expected_reject": should_reject, "passed": ok,
            "stderr": proc.stderr.decode(errors="replace")[-500:]}


def make_mutated_csv(source: Path, dest: Path, mutation: str) -> None:
    with source.open("r", newline="", encoding="utf-8") as f:
        reader = csv.DictReader(f)
        fields = list(reader.fieldnames or [])
        rows = list(reader)
    if not fields or not rows:
        raise RuntimeError(f"Reference telemetry is empty: {source}")

    if mutation == "missing_column":
        fields.remove("battery_voltage_V")
        for row in rows:
            row.pop("battery_voltage_V", None)
    elif mutation == "nan_signal":
        rows[min(5, len(rows) - 1)]["ay_mps2"] = "nan"
    elif mutation == "sequence_gap":
        if len(rows) < 3:
            raise RuntimeError("Need at least three reference rows for sequence test")
        rows[2]["sequence"] = str(int(rows[2]["sequence"]) + 3)
    elif mutation == "soc_out_of_range":
        rows[-1]["battery_soc_pct"] = "120.0"
    elif mutation == "voltage_out_of_range":
        rows[-1]["battery_voltage_V"] = "0.0"
    elif mutation == "bad_motion_mode":
        rows[-1]["motion_mode"] = "FLYING"
    elif mutation == "bad_motion_verdict":
        rows[-1]["motion_verdict"] = "99"
    elif mutation == "bad_hex_flags":
        rows[-1]["integrity_flags"] = "NOT_HEX"
    elif mutation == "unknown_schema_version":
        rows[0]["schema_version"] = "999"
    elif mutation == "unknown_flag_bit":
        rows[-1]["motion_flags"] = "0x80000000"
    else:
        raise ValueError(mutation)

    with dest.open("w", newline="", encoding="utf-8") as f:
        writer = csv.DictWriter(f, fieldnames=fields, extrasaction="ignore")
        writer.writeheader()
        writer.writerows(rows)


def run_validator_case(validator: Path, csv_file: Path, should_reject: bool,
                       label: str) -> dict[str, Any]:
    proc = subprocess.run([sys.executable, str(validator), str(csv_file)],
                          capture_output=True, text=True, check=False)
    rejected = proc.returncode != 0
    ok = rejected if should_reject else not rejected
    state = "PASS" if ok else "FINDING"
    print(f"[{state}] CSV {label}: exit={proc.returncode}; expected_reject={should_reject}")
    if not ok:
        detail = (proc.stdout + proc.stderr).strip().replace("\n", " ")[-500:]
        print(f"         validator response: {detail}")
    return {"category": "csv_validator", "name": label, "exit_code": proc.returncode,
            "expected_reject": should_reject, "passed": ok,
            "stdout": proc.stdout[-500:], "stderr": proc.stderr[-500:]}


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--root", type=Path, default=Path.cwd())
    parser.add_argument("--c-harness", type=Path, default=Path("build/test_ev14_monkey.exe"))
    parser.add_argument("--host-exe", type=Path, default=Path("build/vehicle_motion_system_host.exe"))
    args = parser.parse_args()
    root = args.root.resolve()
    harness = (root / args.c_harness).resolve() if not args.c_harness.is_absolute() else args.c_harness
    exe = (root / args.host_exe).resolve() if not args.host_exe.is_absolute() else args.host_exe
    validator = root / "tools" / "validate_motion_telemetry.py"
    reference = root / "results" / "raw" / "v044_host_reference.csv"

    if not harness.exists() or not exe.exists() or not validator.exists() or not reference.exists():
        print("ERROR: monkey test prerequisites missing.")
        print(f"C harness: {harness} (exists={harness.exists()})")
        print(f"Host runner: {exe} (exists={exe.exists()})")
        print(f"Validator: {validator} (exists={validator.exists()})")
        print(f"Reference CSV: {reference} (exists={reference.exists()})")
        return 2

    results: list[dict[str, Any]] = []
    findings: list[dict[str, Any]] = []

    print("\n=== C API monkey harness ===")
    cp = subprocess.run([str(harness)], capture_output=True, text=True, check=False, cwd=root)
    print(cp.stdout, end="")
    if cp.stderr:
        print(cp.stderr, file=sys.stderr, end="")
    results.append({"category": "c_api", "name": "test_ev14_monkey", "exit_code": cp.returncode,
                    "passed": cp.returncode == 0, "output": cp.stdout[-12000:]})
    if cp.returncode != 0:
        findings.append({"name": "C API harness terminated abnormally", "detail": cp.returncode})
    for line in cp.stdout.splitlines():
        if line.startswith("[FINDING]"):
            findings.append({"name": line.removeprefix("[FINDING]").strip(), "category": "c_api"})

    print("\n=== CLI invalid-argument monkey tests ===")
    cli_cases = [
        ( ["0.01", "not-a-number", "0", "0.35", "0", "0.95"], True, "non-numeric initial speed" ),
        ( ["0.01", "40", "NaN", "0.35", "0", "0.95"], True, "NaN steering" ),
        ( ["0.01", "40", "0", "Infinity", "0", "0.95"], True, "infinite accelerator" ),
        ( ["0.01", "40", "0", "0.35", "-Infinity", "0.95"], True, "negative-infinite brake" ),
        ( ["0.01", "40", "0", "0.35", "0", "NaN"], True, "NaN road friction" ),
        ( ["0.01", "-1", "0", "0.35", "0", "0.95"], True, "negative speed" ),
        ( ["121", "40", "0", "0.35", "0", "0.95"], True, "duration above 120 s" ),
        ( ["0.01", "40", "36", "0.35", "0", "0.95"], True, "steering above 35 deg" ),
        ( ["0.01", "40", "0", "1.01", "0", "0.95"], True, "accelerator above one" ),
        ( ["0.01", "40", "0", "0", "0", "1.51"], True, "friction above CLI limit" ),
        ( ["0.01", "40", "0", "0.35", "0", "0.95", "extra"], True, "unexpected extra argument" ),
    ]
    for av, reject, label in cli_cases:
        result = run_cli_case(exe, av, reject, label)
        results.append(result)
        if not result["passed"]:
            findings.append({"name": f"CLI failed to reject {label}", "category": "cli"})

    print("\n=== CSV corruption / parser monkey tests ===")
    csv_cases = [
        ("baseline_valid", False),
        ("missing_column", True),
        ("nan_signal", True),
        ("sequence_gap", True),
        ("soc_out_of_range", True),
        ("voltage_out_of_range", True),
        ("bad_motion_mode", True),
        ("bad_motion_verdict", True),
        ("bad_hex_flags", True),
        ("unknown_schema_version", True),
        ("unknown_flag_bit", True),
    ]
    with tempfile.TemporaryDirectory(prefix="ev14_monkey_") as td:
        temp = Path(td)
        for name, reject in csv_cases:
            mutated = temp / f"{name}.csv"
            if name == "baseline_valid":
                mutated.write_bytes(reference.read_bytes())
            else:
                make_mutated_csv(reference, mutated, name)
            result = run_validator_case(validator, mutated, reject, name)
            results.append(result)
            if not result["passed"]:
                findings.append({"name": f"CSV validator did not meet expectation for {name}",
                                 "category": "csv_validator"})

    report = {
        "release_under_test": "0.4.4",
        "test_name": "EV14 deterministic monkey / adversarial input test",
        "seed": "0x4d4f4e4b45593331",
        "scope": "offline host/API tests only; no QNX connection and no physical actuators",
        "case_count": len(results),
        "passed_expectations": sum(1 for x in results if x.get("passed")),
        "failed_expectations": sum(1 for x in results if not x.get("passed")),
        "finding_count": len(findings),
        "findings": findings,
        "results": results,
    }
    report_path = root / "results" / "reports" / "v044_monkey_test.json"
    report_path.parent.mkdir(parents=True, exist_ok=True)
    report_path.write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
    print(f"\nMonkey report: {report_path}")
    print(f"MONKEY SUMMARY: cases={report['case_count']} expectations_passed={report['passed_expectations']} "
          f"expectations_failed={report['failed_expectations']} findings={report['finding_count']}")
    if findings:
        print("MONKEY GATE: FINDINGS DETECTED — review and fix before v0.5 acceptance.")
        return 2
    print("MONKEY GATE: CLEAN")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
