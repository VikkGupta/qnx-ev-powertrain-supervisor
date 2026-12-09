# EVG–JEV v0.9.2 — live advisory integration candidate

Person A C/QNX control + Person B Python advisor. **Host functional/live loopback verified; QNX v0.9.2 cross-build/target acceptance pending.** v0.9.1 nominal target console retained as historical evidence. Synthetic straight-line forward model only. No predictive AI or production safety claim.

## Quick start
1. `python scripts/verify_package.py` before build.
2. `python integration/check_model_parity.py` (standard-library Python).
3. For Windows/QNX: `docs/QNX_RUNBOOK_v092.md` gives build, deployment, host IP/session setup and target test commands.
4. For Linux host: `python scripts/build.py`; run `build/host/test_link`, `python integration/test_protocol.py`, `python integration/run_host_campaign.py build/live_recheck1`, `python integration/run_fault_campaign.py build/fault_recheck1`. POSIX GCC host only; use QNX cross-build on Windows. The scheduled runs can fail due to host scheduling; keep evidence.
5. `docs/PROTOCOL_SPEC_v092.md`, `docs/VERIFICATION_REPORT_v092.md`, `docs/REQUIREMENTS_TRACE_v092.csv` describe interfaces, claims and limitations. Older v091 docs/reports are retained as historical baseline, not v092 instructions.

## What changed
- Bidirectional 148-byte observation and 80-byte advisory UDP messages; source/session/model identity, bounded nonblocking receive and local monotonic source+receipt expiry. JEV supplies beta only.
- Existing allocator, Guardian, dispatch and plant unchanged. Runtime adds observation publishing, validated immutable batch lease, restrictive per-invocation lease gate and post-run batch log.
- Unmodified Person B scripts/tests preserved under integration/person_b; original archive retained. Person A wrapper maps exact shared parameters and battery derating and calls actual B optimizer. No dependency on Python execution for C control.
- Missing/invalid/stale advice -> fallback, midbatch expiry -> zero remaining commands, original deadline/clock stop rules retained. No cryptographic authentication; isolated simulation lab only.

## Evidence snapshot
401 native assertions (363 inherited + 38 link); 6 Python protocol tests; 210 B tests passed/4 skipped; 144 comparisons/10 C points passed; seven link mutants detected. Final actual B optimizer loopback 4000 steps, 3960 live-advised, 80 replies, 0 deadline misses; 0.21014% synthetic energy reduction vs successful separate fixed retry, matched speed/distance/wheel work. Earlier host timing failures retained. No-peer and bounded replay/malformed/burst tests completed; midbatch expiry tested at component level, not observed in normal runtime. See report. No files pushed to GitHub.
