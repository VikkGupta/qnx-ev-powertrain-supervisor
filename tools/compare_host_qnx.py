#!/usr/bin/env python3
"""Compare v0.4.3 host and QNX telemetry CSVs by sequence number.

Uses only the Python standard library. It does not impose arbitrary pass/fail
numeric tolerances; it reports per-signal errors for engineering review.
"""
from __future__ import annotations

import argparse
import csv
import json
import math
import sys
from pathlib import Path
from typing import Dict, List, Tuple


def load_csv(path: Path) -> Tuple[List[str], Dict[int, dict]]:
    with path.open("r", newline="", encoding="utf-8-sig") as handle:
        reader = csv.DictReader(handle)
        if not reader.fieldnames:
            raise ValueError(f"{path}: missing CSV header")
        headers = list(reader.fieldnames)
        if len(headers) != len(set(headers)):
            raise ValueError(f"{path}: duplicate CSV column names")
        rows: Dict[int, dict] = {}
        for line_no, row in enumerate(reader, start=2):
            try:
                seq_float = float(row["sequence"])
                seq = int(seq_float)
                if seq_float != seq:
                    raise ValueError("sequence is not an integer")
            except (KeyError, TypeError, ValueError) as exc:
                raise ValueError(f"{path}:{line_no}: invalid sequence: {exc}") from exc
            if seq in rows:
                raise ValueError(f"{path}:{line_no}: duplicate sequence {seq}")
            rows[seq] = row
    return headers, rows


def as_finite_float(value: str):
    try:
        number = float(value)
    except (TypeError, ValueError):
        return None
    return number if math.isfinite(number) else None


def compare_pair(host_path: Path, qnx_path: Path, label: str) -> dict:
    host_headers, host_rows = load_csv(host_path)
    qnx_headers, qnx_rows = load_csv(qnx_path)

    if host_headers != qnx_headers:
        missing_qnx = [c for c in host_headers if c not in qnx_headers]
        missing_host = [c for c in qnx_headers if c not in host_headers]
        raise ValueError(
            f"{label}: schema/header mismatch; missing on QNX={missing_qnx}, "
            f"missing on host={missing_host}; ordering may also differ"
        )

    host_seq, qnx_seq = set(host_rows), set(qnx_rows)
    if host_seq != qnx_seq:
        raise ValueError(
            f"{label}: sequence mismatch; host-only={sorted(host_seq-qnx_seq)[:10]}, "
            f"QNX-only={sorted(qnx_seq-host_seq)[:10]}"
        )

    sequences = sorted(host_seq)
    numerical = []
    categorical = []
    for column in host_headers:
        diffs: List[float] = []
        nonnumeric_mismatches = []
        nonnumeric_mismatch_count = 0
        for seq in sequences:
            hv = host_rows[seq].get(column, "")
            qv = qnx_rows[seq].get(column, "")
            hn = as_finite_float(hv)
            qn = as_finite_float(qv)
            if hn is not None and qn is not None:
                diffs.append(abs(hn - qn))
            else:
                # Non-numeric tokens (e.g. 0x flags and NORMAL/DEGRADED) are
                # compared literally after whitespace trimming.
                if (hv or "").strip() != (qv or "").strip():
                    nonnumeric_mismatch_count += 1
                    if len(nonnumeric_mismatches) < 5:
                        nonnumeric_mismatches.append({
                            "sequence": seq, "host": hv, "qnx": qv
                        })
        if diffs:
            max_abs = max(diffs)
            rmse = math.sqrt(sum(d*d for d in diffs) / len(diffs))
            numerical.append({
                "column": column,
                "samples_compared": len(diffs),
                "max_absolute_error": max_abs,
                "rmse": rmse,
                "exact_matches": sum(1 for d in diffs if d == 0.0),
            })
        elif nonnumeric_mismatches:
            categorical.append({
                "column": column,
                "mismatch_count": nonnumeric_mismatch_count,
                "first_mismatches": nonnumeric_mismatches,
            })
        else:
            # Non-numeric columns that match exactly are listed for traceability.
            if column in ("motion_mode", "motion_verdict", "powertrain_limit_flags",
                          "integrity_flags", "persistent_integrity_flags", "motion_flags"):
                categorical.append({
                    "column": column,
                    "mismatch_count": 0,
                    "exact_match": True,
                })

    numerical.sort(key=lambda x: x["max_absolute_error"], reverse=True)
    end_seq = sequences[-1] if sequences else None
    final_host = host_rows[end_seq] if end_seq is not None else {}
    final_qnx = qnx_rows[end_seq] if end_seq is not None else {}

    return {
        "scenario": label,
        "host_file": str(host_path),
        "qnx_file": str(qnx_path),
        "host_records": len(host_rows),
        "qnx_records": len(qnx_rows),
        "columns": len(host_headers),
        "sequence_start": sequences[0] if sequences else None,
        "sequence_end": end_seq,
        "numeric_columns_ranked_by_max_error": numerical,
        "categorical_checks": categorical,
        "final_row_summary": {
            key: {"host": final_host.get(key), "qnx": final_qnx.get(key)}
            for key in ("time_s", "speed_mps", "battery_soc_pct", "battery_voltage_V",
                        "battery_temp_true_C", "motion_flags", "motion_verdict",
                        "motion_mode", "integrity_flags", "persistent_integrity_flags")
            if key in host_headers
        },
    }


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--root", type=Path, default=Path.cwd(),
                        help="project root (default: current directory)")
    args = parser.parse_args()
    root = args.root.resolve()
    raw = root / "results" / "raw"
    report_dir = root / "results" / "reports"
    report_dir.mkdir(parents=True, exist_ok=True)

    pairs = [
        ("straight_acceleration", raw / "host_v043_straight.csv",
         raw / "qnx_v043_straight.csv"),
        ("steering_acceleration", raw / "host_v043_turn.csv",
         raw / "qnx_v043_turn.csv"),
    ]

    reports = []
    try:
        for label, host_path, qnx_path in pairs:
            if not host_path.is_file() or not qnx_path.is_file():
                missing = [str(p) for p in (host_path, qnx_path) if not p.is_file()]
                raise FileNotFoundError(f"{label}: missing input file(s): {', '.join(missing)}")
            reports.append(compare_pair(host_path, qnx_path, label))
    except Exception as exc:
        print(f"CORRELATION FAILED: {exc}", file=sys.stderr)
        return 2

    output = report_dir / "v043_host_qnx_correlation.json"
    output.write_text(json.dumps({
        "release": "v0.4.3",
        "comparison_method": "Rows aligned by integer sequence; per-column max absolute error and RMSE; categorical tokens compared literally.",
        "tolerance_policy": "No pass/fail numeric tolerance is imposed. Review errors against signal scales and intended engineering tolerances.",
        "scenarios": reports,
    }, indent=2), encoding="utf-8")

    for report in reports:
        print(f"\n{report['scenario']}: {report['host_records']} records, "
              f"{report['columns']} columns, sequence {report['sequence_start']}–{report['sequence_end']}")
        print("Largest numeric deviations:")
        for item in report["numeric_columns_ranked_by_max_error"][:10]:
            print(f"  {item['column']:<34} max_abs={item['max_absolute_error']:.9g} "
                  f"RMSE={item['rmse']:.9g}")
        mismatches = [x for x in report["categorical_checks"] if x.get("mismatch_count", 0) > 0 or "mismatch_count_at_least" in x]
        if mismatches:
            print("Categorical mismatches:")
            for item in mismatches:
                print(f"  {item['column']}: {item}")
        else:
            print("Categorical status/flag checks: exact match")
        print("Final row:")
        for key, values in report["final_row_summary"].items():
            print(f"  {key}: host={values['host']} | qnx={values['qnx']}")

    print(f"\nCorrelation report written to: {output}")
    print("NOTE: Numerical differences are reported, not automatically certified as acceptable.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
