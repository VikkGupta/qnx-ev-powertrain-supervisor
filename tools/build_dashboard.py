#!/usr/bin/env python3
"""Embed the latest integrated host reference CSV into the offline dashboard."""
from __future__ import annotations

import json
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
TEMPLATE = ROOT / "dashboard" / "QNX_v0.4.3_Integrated_Dashboard.template.html"
OUTPUT = ROOT / "dashboard" / "QNX_v0.4.3_Integrated_Dashboard.html"
CSV = ROOT / "results" / "raw" / "v043_host_reference.csv"
TOKEN = "__DEMO_CSV_JSON__"


def main() -> int:
    template = TEMPLATE.read_text(encoding="utf-8")
    csv_text = CSV.read_text(encoding="utf-8")
    if template.count(TOKEN) != 1:
        raise SystemExit(f"Expected exactly one {TOKEN} placeholder in {TEMPLATE}")
    if not csv_text.startswith("schema_version,time_s,sequence,"):
        raise SystemExit("Reference CSV does not match the v0.4.3 telemetry contract")
    output = template.replace(TOKEN, json.dumps(csv_text, ensure_ascii=False))
    OUTPUT.write_text(output, encoding="utf-8")
    print(f"Dashboard generated: {OUTPUT.relative_to(ROOT)} ({OUTPUT.stat().st_size:,} bytes)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
