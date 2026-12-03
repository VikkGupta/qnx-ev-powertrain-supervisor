# Legacy EV14 Python work archive

This folder is reserved for historical EV14 telemetry-analysis work from the earlier project direction. That work is retained for traceability and learning, but it is **not the current v0.8 JEV runtime data contract**.

The earlier EV14 work included a 66-column telemetry format, engineered features, synthetic scenarios and an experiment report for temperature-underreporting. Do not use its feature definitions, CSV schema or experiment assumptions as the current JEV v0.8 contract without an explicit design decision.

## Archiving policy

- Preserve legacy scripts, tests, reports and reference data; do not delete them as part of the v0.8 cleanup.
- Move files only after inspecting the repository inventory and checking imports, command paths and tests.
- Keep current JEV code under `scripts/jev_v08/`, current JEV tests under `tests/jev_v08/`, and current JEV documentation under `docs/jev_v08/`.
- Keep large generated outputs out of Git unless they are agreed, small, reproducible reference fixtures.

The actual legacy file moves are intentionally not prescribed in this README; confirm the current filenames and dependencies first.
