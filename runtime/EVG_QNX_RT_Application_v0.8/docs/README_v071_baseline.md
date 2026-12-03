# EVG v0.7.1 corrective candidate + SIL v2

**Status: host verification PASS within tested scope; QNX target acceptance pending.** Do not call this a safety-qualified release. Original v0.7 archive is preserved in `baseline/`. Vehicle dynamics equations, 56 parameter defaults, state ordering, 700 V architecture, two motor channels and 100 Hz/1 ms scheduling remain unchanged. `docs/archive_v07/` and earlier documents are historical, not current entrypoints.

## Windows CMD quick start

Extract the release ZIP into `C:\QNX` (one folder `EVG_QNX_RT_Application_v0.7.1`). Native SIL requires Python 3 and a native Windows GCC (e.g. MSYS2 UCRT64), **not qcc**. No third-party Python packages required. Use separate terminal for QNX cross compilation.

```bat
cd /d C:\QNX\EVG_QNX_RT_Application_v0.7.1
set "PATH=C:\msys64\ucrt64\bin;%PATH%"
where gcc
python scripts\host_verify.py
echo HOST_EXIT=%ERRORLEVEL%
python sil\run_campaign.py --reps 2 --cycles 400 --out evidence\my_sil_v2
echo SIL_EXIT=%ERRORLEVEL%
```

All scenario summaries appear in CMD. The optional extended run below produces **up to 420,000 rows**, with fewer if planned terminal events occur. The Python per-substep checks and wide CSV can be slow and disk intensive; choose a fresh output directory for each run. A stopped/incomplete run is not passing evidence. `--scenario` can be repeated to select a subset; `--seed` controls randomized inputs. Default 3 reps/400 cycles. Tests require at least 12 cycles for scheduled corruption events; use 400+ to exercise sustained regeneration. No need to rerun already-included data before trying the QNX target.

```bat
python sil\run_campaign.py --reps 10 --cycles 1000 --out evidence\my_sil_extended
echo SIL_EXIT=%ERRORLEVEL%
```

QNX target (VM running, SSH available, current IP/user fixed in script):

```bat
cd /d C:\QNX\EVG_QNX_RT_Application_v0.7.1
call "%USERPROFILE%\qnx800\qnxsdp-env.bat"
scripts\v071_qnx.cmd
echo V071_EXIT=%ERRORLEVEL%
```

Builds runtime and five test executables, deploys to a **new** v0.7.1 remote directory, runs target tests and three 30 s RR diagnostic windows, downloads and displays all three reports, checks accounting and strict timing gate. Save copies of `evidence\v071` before rerunning, because the target runner overwrites the same log names. Nonzero is not a pass. Existing VMware release timing failures remain open; extra parameter validation may change execution time. QNX scripts have not been executed in this environment.

## Included evidence
- `evidence/host/`: baseline failing regression + corrected suites (62 schedule, 18 timebase, 39 guardian, 23 plant, 13 new regression = 155 assertions).
- `evidence/host_recheck/`: repeated five suites, baseline red tests and five mutation results.
- `evidence/sil_complete/`: completed 42-scenario, 2-repeat, 400-cycle campaign report, summary and manifest. Full 96-column trace is distributed separately in `EVG_v071_SIL_v2_evidence.zip`. No partial/incomplete extended data included.
- `docs/V071_VERIFICATION.md`: requirements, design decisions, limitations, and acceptance criteria.

## Interface changes
`EVG_PLANT_DOMAIN_EXIT = 7` is an additive status: a finite candidate state outside the validity domain is rejected before commit. No clamping, extrapolation or automatic low-speed reset. Caller stops the trajectory. The preceding state and tick remain unchanged. A successful step alone increments the 1 ms tick. Existing model/version string refers to the same numerical RHS; consumers must recognize new status 7. Mandatory signal failures now return BAD_BASE without BAD_TIME. Invalid time/context failures still return both bits. The guardian still uses availability-first bounded driver fallback for invalid/absent advice; this is NOT a vehicle safety policy.
