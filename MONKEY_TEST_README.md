# EV14 v0.4.4 deterministic monkey test

This add-on exercises the v0.4.4 integrated C APIs and host CLI/CSV boundaries using adversarial inputs. It is an **offline software test**: it does not connect to QNX services, a CAN bus, a VCU, or physical actuators.

## What it stresses

- Null pointers and invalid initialisation values.
- NaN, +Inf and -Inf in vehicle-model signals and per-wheel arrays.
- Invalid and inconsistent vehicle/powertrain parameter values.
- Oversized finite torque/brake/steering commands and RK4 timestep boundaries.
- SOC, battery temperature and motor-speed boundaries.
- Invalid trajectory speed, continuity gaps and NaN motion limits.
- Integrated-system input rejection and state atomicity.
- 1,000 deterministic, seeded bounded-random integrated control inputs.
- CLI arguments containing malformed tokens, NaN/Inf, out-of-range fractions and extra arguments.
- CSV corruption: missing columns, NaN signals, sequence gaps, SOC/voltage bounds, invalid mode/verdict/flags and unknown schema version.

The random generator uses fixed seed `0x4d4f4e4b45593331`; reproduced failures should occur in the same order.

## Windows host run

Open Visual Studio Developer PowerShell in the canonical Git repository and run:

```powershell
.\build_monkey_tests.cmd
```

This compiles `tests/test_ev14_monkey.c`, the integrated host executable, runs the API probes, exercises the CLI and mutates temporary copies of the reference CSV. It writes:

```text
results\reports\v044_monkey_test.json
```

Exit code `0` means no findings were detected. Exit code `2` means the probes completed but found one or more robustness gaps; inspect the JSON report and console output. A finding is not silently treated as a passed regression.

## QNX x86_64 run

Open the QNX Local Terminal and run:

```cmd
build_qnx_monkey_test.cmd
```

Deploy the generated executable:

```powershell
scp -o MACs=hmac-sha2-256 .\build\vehicle_motion_monkey "qnxuser@192.168.12.128:/data/home/qnxuser/"
```

Then on the QNX shell:

```sh
cd /data/home/qnxuser
chmod 755 vehicle_motion_monkey
./vehicle_motion_monkey
```

The QNX executable performs in-memory API tests only. It does not start the vehicle plant, access physical actuators, or send messages to the legacy processes. Findings are printed to stdout; the C harness returns exit code 2 when one or more findings remain, and exit code 0 only when all 89 API probes pass. This makes the QNX target gate machine-checkable.

## Interpretation

The test intentionally distinguishes:

- **PASS** — the current API behaved as the test contract expected.
- **FINDING** — an adversarial value was accepted unexpectedly, a validator allowed malformed data, or rejection did not preserve state.

Some findings represent a policy mismatch that needs an explicit engineering decision (for example, whether an out-of-range finite steering request should be rejected or intentionally clamped). Others are concrete robustness defects (for example, partial state mutation after a malformed road-height signal).

This suite is not an ISO 26262 / ASIL verification, safety case, penetration test, physical-vehicle test, or certification activity.
