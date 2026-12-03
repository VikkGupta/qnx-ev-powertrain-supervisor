# JEV v0.8 — Python advisory pipeline

## Purpose

This folder documents the Python-side work for the JEV (Junction/EV advisory) pipeline. The current task is an **offline, asynchronous advisory** that proposes restrictive front and rear motor-shaft torque magnitude caps. The QNX Guardian remains the sole authority that validates advice and controls what reaches the plant.

The Python pipeline must not write directly to plant inputs, become a prerequisite for the 100 Hz Guardian loop, or assume that a live IPC receiver is already deployed. Live integration remains a later activity after the current runtime and dispatch-freshness work has been verified and agreed.

## Current implementation

- `scripts/jev_v08/parse_v08_traces.py` reads release and plant-step CSV traces, checks required headers, preserves raw cell values, and reports malformed rows, duplicate keys and invalid integer fields.
- `scripts/jev_v08/validate_v08_trace_quality.py` checks relationships between release records and plant-step attempts.
- Parser tests: `tests/jev_v08/test_v08_trace_parser.py`.
- Cross-file quality tests: `tests/jev_v08/test_v08_trace_quality.py`.

## Reproduce the checks

Run commands from the repository root:

```powershell
python -m pytest -v tests/jev_v08/test_v08_trace_parser.py
python -m pytest -v tests/jev_v08/test_v08_trace_quality.py
python scripts/jev_v08/parse_v08_traces.py --scenario nominal_r01
python scripts/jev_v08/validate_v08_trace_quality.py --scenario nominal_r01
python scripts/jev_v08/validate_v08_trace_quality.py --scenario advice_valid_r01
python scripts/jev_v08/validate_v08_trace_quality.py --scenario advice_expire_dispatch_r01
python scripts/jev_v08/validate_v08_trace_quality.py --scenario partial_fault_r01
python -m pytest -q scripts tests
```

The parser and validator default to the fixture directory under `runtime/EVG_QNX_RT_Application_v0.8/docs/jev_fixtures`. Both tools accept `--fixture-dir` to use another directory.

## Current status (3 December 2026)

- Initial parser tests: 11 passed.
- Cross-file validator tests: 6 passed.
- Full suite: 54 passed.
- All four locally available scenarios passed the structural parser and cross-file checks: `nominal_r01`, `advice_valid_r01`, `advice_expire_dispatch_r01`, and `partial_fault_r01`.

These results describe the local v0.8 fixture set inspected on 3 December 2026. They are not a claim that the newer v0.8.3 fixture/schema update has been received or validated. The local fixture set inspected at that time had 40 release fields and 71 step fields. The parser is designed to accept additional columns while requiring the original named fields. Refresh the fixtures and confirm the authoritative contract when the updated files are available.

## Development boundaries

- Keep Python/JEV work on `feature/python-ai-pipeline`.
- Do not modify Guardian/runtime/calibration code on this branch without coordination.
- Do not treat post-decision Guardian outputs, authorization results, current-batch post-step values, fault labels, or future outcomes as predictive inputs.
- Do not infer closed-loop energy savings from offline replay alone.
- Keep large generated traces, model weights, secrets and credentials out of Git unless the team explicitly agrees to version a small controlled reference fixture.
