# JEV v0.8 trace parser

## Input files

Each scenario is represented by two CSV files:

- `<scenario>_release.csv`: one record per observed 100 Hz control-cycle wake/release.
- `<scenario>_steps.csv`: one record per attempted vehicle-plant step. A normal release can attempt up to ten 1 ms plant steps.

A release row and its plant-step rows are joined by `slot`. Plant-step rows are further identified by `(slot, sub)`. Do not join by CSV row number.

## Parser behaviour

`parse_v08_traces.py`:

- checks that all required column names exist;
- allows additional columns, so a newer schema can extend the old one without changing the parser;
- rejects blank or duplicate header names;
- records rows with the wrong number of values as malformed rows;
- counts completely blank rows;
- retains cell values as strings;
- validates designated integer fields without converting timestamps through floating point;
- detects duplicate release keys (`slot`) and duplicate step keys (`slot`, `sub`);
- checks basic identifier bounds (`slot >= 1`, `0 <= sub <= 9`).

Nanosecond timestamps must remain integer text/integers. Converting large monotonic timestamps to floating point can lose precision. NaN/Inf values in numeric signal columns are preserved at this parsing stage so later validation can classify them in context.

## Required schema in the locally inspected fixture set

The parser currently requires the original named release fields (40 columns) and step fields (71 columns). Step fields comprise the core step fields, eight pre-state values, eight post-state values, eight sampled-state values and 32 diagnostics. Additional named fields are accepted and reported separately.

This is a compatibility strategy, not a declaration that 40/71 is the final v0.8.3 schema. The local fixtures inspected on 3 December 2026 were 40/71. The newer 44/73 update mentioned by the runtime developer had not yet appeared on the fetched `origin/feature/qnx-integrity-c` ref at that time. The authoritative updated contract and fixtures must be used when supplied.

## Limits

A structural PASS means the files can be interpreted according to the parser's structural rules. It does not prove physical validity, correct Guardian behaviour, timestamp freshness, causal feature availability, or that a run's injected fault produced its intended effect.
