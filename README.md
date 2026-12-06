# QNX EV Powertrain Supervisor --- JEV Energy Management

**Project:** AI-assisted predictive energy management for a dual-motor
electric vehicle\
**Active Python workstream:** JEV (Python advisory and
energy-optimisation pipeline)\
**Python development branch:** `feature/python-ai-pipeline`\
**Current reference package:** v0.8.3 JEV energy handover\
**Development plan:** EVG v0.9 V-model Implementation Project Report

> **Research and educational prototype only.** This project is not a
> production battery-management system, motor controller, vehicle ECU,
> or safety-certified system. It must not be used to control a real
> vehicle. The Python JEV component is advisory only. Deterministic C
> allocation and Guardian logic retain final authority over permitted
> vehicle behaviour and actuation.

------------------------------------------------------------------------

## 1. Project overview

The project explores how an electric vehicle with front and rear drive
motors can distribute requested wheel torque in a way that reduces
battery energy consumption while preserving the driver's requested
vehicle performance.

The **JEV (intelligent energy-management advisory)** workstream is the
Python component of the wider QNX EV Powertrain Supervisor project. It
will analyse vehicle and battery observations, estimate energy
implications, and recommend a front/rear torque split. The
recommendation is advisory: it does not directly command either motor.

The central objective is:

> Minimise battery energy consumption while delivering equivalent
> driver-requested vehicle performance and respecting motor, battery,
> axle, vehicle, thermal, electrical, and timing constraints.

Energy-saving claims must be supported by controlled comparisons that
preserve equivalent requested wheel torque and operating conditions. A
lower energy number is not meaningful if the vehicle also delivers less
requested performance.

### What we are building

The planned JEV development progresses through several layers:

1.  Read and validate approved vehicle and battery observations.
2.  Build causal features from the current observation and permitted
    history.
3.  Calculate motor/inverter electrical power and losses using an agreed
    model.
4.  Establish deterministic torque-split and energy-optimisation
    baselines.
5.  Develop predictive optimisation using future operating context.
6.  Evaluate an AI-assisted recommendation against deterministic
    baselines.
7.  Integrate the advisory interface with the C allocator and Guardian.
8.  Verify behaviour and compare energy use under matched-performance
    conditions.

The AI component is not assumed to be beneficial simply because it is
AI. It must demonstrate measurable value against simpler deterministic
approaches.

------------------------------------------------------------------------

## 2. System architecture

The intended architecture separates advisory intelligence from
deterministic authority.

``` text
 Vehicle and battery observations
                 |
                 v
       Python JEV advisory
       - input validation
       - causal feature extraction
       - energy/loss evaluation
       - deterministic optimisation
       - predictive optimisation
       - AI-assisted recommendation
                 |
                 v
       Advisory recommendation
                 |
                 v
     C allocator + Guardian
       - validate recommendation
       - enforce physical constraints
       - apply deterministic fallback
       - retain final authority
                 |
                 v
          Vehicle plant
       - front and rear motors
       - battery and vehicle model
                 |
                 v
       Measurements and traces
```

### Important torque-allocation concept

The v0.9 plan proposes one total wheel-torque request, `D`, and a front
torque share, `beta`:

-   Front wheel torque: `W_f = beta × D`
-   Rear wheel torque: `W_r = (1 - beta) × D`

The C allocator is responsible for converting wheel torque to
motor-shaft torque while accounting for gear ratio and drivetrain
efficiency, and for enforcing all final constraints.

This is a proposed architecture to be agreed and integrated. It must not
be confused with the older independent front/rear motor-demand
interface.

### Authority and safety boundary

-   Python JEV may recommend a torque split; it must not write actuator
    commands.
-   Python must not increase physical limits, disable deterministic
    checks, or override Guardian decisions.
-   The C allocator and Guardian independently validate recommendations
    and retain final authority.
-   Missing, stale, invalid, late, or crashed advisory output must not
    compromise deterministic supervision.
-   The deterministic fallback must remain available independently of
    Python/AI availability.

------------------------------------------------------------------------

## 3. Energy model and evaluation principles

The project uses the following basic relationship:

-   Mechanical power: `P_mech = T × omega`
-   DC electrical power: `P_dc = P_mech + P_loss`

The motor/inverter loss model is a key dependency. The existing v0.8.3
reference traces do not, by themselves, establish a calibrated motor
efficiency map or prove that one torque split is more efficient than
another.

The earlier v0.8.3 reference configuration uses identical constant
front/rear motor efficiencies and identical 9:1 gear reductions. Under
equal speed and equal total same-direction torque, that simplified
configuration does not inherently establish a torque-split energy
advantage.

A representative loss model may be used for mathematical development and
testing, but any synthetic parameters or data must be clearly labelled
as synthetic---not as measured or calibrated vehicle behaviour. Person A
and Person B must agree on the loss-model and torque conventions before
the optimiser is treated as meaningful.

### Required comparison strategies

The v0.9 plan calls for comparison of:

1.  **Fixed deterministic split** --- a simple baseline.
2.  **Instantaneous energy optimiser** --- selects a split based on
    current conditions.
3.  **Deterministic predictive optimiser** --- uses causal future
    context or constraints.
4.  **AI-assisted predictive optimiser** --- evaluated against the
    deterministic approaches.

Predictive optimisation must demonstrate a benefit that is not already
achieved by the instantaneous optimiser. All energy comparisons must
preserve equivalent requested performance and report the operating
conditions and constraints.

------------------------------------------------------------------------

## 4. Development methodology: V-model

The project follows a V-model development and verification approach.
Requirements and design decisions on the left side are paired with tests
and validation on the right side.

  -----------------------------------------------------------------------
  Gate                    Focus                   Intended evidence
  ----------------------- ----------------------- -----------------------
  G0                      Baseline, scope and     Agreed requirements,
                          operating conditions    conventions and
                                                  reference setup

  G1                      Motor-loss model and    Reviewed loss model and
                          energy calculations     energy calculation
                                                  tests

  G2                      Deterministic torque    Constraint and fallback
                          allocator               tests

  G3                      Offline Python          Unit tests and
                          algorithms              reproducible offline
                                                  evaluation

  G4                      Interface and           Versioned interface and
                          software-in-the-loop    closed-loop SIL tests
                          (SIL) integration       

  G5                      QNX integrated          Target integration,
                          implementation          timing and
                                                  fault-handling evidence

  G6                      Matched-performance     Reproducible energy
                          energy validation       comparison at
                                                  equivalent performance
  -----------------------------------------------------------------------

These are development gates, not claims that the work has already passed
them. Each gate must be supported by evidence before being marked
complete.

------------------------------------------------------------------------

## 5. Team responsibilities

The work is split between two contributors, with shared decisions at the
interface.

  -----------------------------------------------------------------------
  Workstream                          Main responsibilities
  ----------------------------------- -----------------------------------
  **Person A --- C / QNX / vehicle    Motor and inverter loss model;
  system**                            battery energy feasibility and
                                      limiting; total wheel-torque
                                      allocator; deterministic fallback
                                      and final authority checks;
                                      observation/advisory interface;
                                      asynchronous QNX integration; fault
                                      and timing tests

  **Person B --- Python / JEV**       Trace parser and input validation;
                                      causal features and history
                                      handling; energy/loss calculation
                                      interface; instantaneous optimiser;
                                      predictive optimiser; AI-assisted
                                      approach; offline evaluation and
                                      comparison

  **Joint work**                      Torque and energy conventions;
                                      shared parameters; interface
                                      contract; SIL integration;
                                      matched-performance energy
                                      validation; review of evidence and
                                      release readiness
  -----------------------------------------------------------------------

Cross-boundary changes---especially torque conventions, shared
parameters, and interface schemas---must be agreed before implementation
is treated as integrated.

------------------------------------------------------------------------

## 6. Reference data and trace handling

The current Python work uses the supplied **v0.8.3 JEV energy handover**
as a reference and regression-test package.

It contains two test campaigns:

  Campaign      Software version   Environment
  ------------- ------------------ ---------------------------------------
  `v082_qnx`    v0.8.2             QNX virtual-machine integration tests
  `v083_host`   v0.8.3             Linux host tests

The host campaign is not a QNX target measurement. The QNX campaign is a
VM integration test, not physical hardware-in-the-loop vehicle
validation.

The two campaigns contain 19 scenario runs in total: six scenarios in
the QNX campaign and thirteen in the host campaign, with six scenario
names appearing in both. Scenarios exercise nominal operation and
selected advisory, timing, data, and fault conditions.

### Trace schemas

The parser supports both legacy and v0.8.3 trace schemas:

  Trace type      Legacy v0.8       v0.8.3
  ------------- ------------- ------------
  Release CSV      40 columns   44 columns
  Step CSV         71 columns   73 columns

The v0.8.3 release additions are `gate_stop_ns`, `gate_stop_flags`,
`history_f`, and `history_r`. The step additions are `auth_flags` and
`auth_check_ns`.

Trace interpretation must preserve the difference between: - a
release/decision observation; - a candidate advisory or approval; - an
actual authorised plant dispatch; - a completed or interrupted plant
batch.

A release reaching its decision point does not mean its associated plant
batch completed. Similarly, an accepted candidate does not prove that
the entire batch was dispatched.

### Data-use rules

-   Use `(campaign, prefix, slot)` as release identity; include `sub`
    for a step identity.
-   Preserve integer nanosecond timestamps and original identifiers.
-   Retain non-finite values in fault traces so validation can detect
    them.
-   Do not treat selected regression fixtures as independent ML training
    and test datasets.
-   Do not train on fault-injection scenario identity or treat injected
    cap values as optimal torque targets.
-   Treat `history_f` and `history_r` as end-of-release history, not
    current-decision inputs.
-   Treat `auth_flags`, `auth_check_ns`, `gate_stop_*`, approval fields
    and plant outcome fields as diagnostics/outcomes---not current
    observation features.
-   Historical features require an explicit causal cutoff. Information
    recorded after a decision must not leak into that decision's model
    inputs.

The four currently approved observation inputs for the initial JEV
pipeline are:

  Field         Meaning
  ------------- ------------------------------------
  `request_f`   Front motor-shaft torque request
  `request_r`   Rear motor-shaft torque request
  `soc`         Battery state of charge (fraction)
  `temp`        Battery temperature (°C)

The final runtime observation contract remains subject to joint review.

------------------------------------------------------------------------

## 7. Current implementation progress

This section distinguishes completed host-side Python work from planned or unverified integration. Status below reflects the Person B Python workstream as of **6 December 2026**.

### Completed and tested --- Person B Python work

| Component | Current status |
|---|---|
| v0.8 trace parser and schema support | Implemented and tested for legacy and v0.8.3 schemas |
| Input validation and feature extraction | Implemented and unit-tested |
| Guardian-call eligibility filter | Implemented; distinguishes a Guardian call from plant execution |
| v0.8 feature-processing pipeline | Implemented; existing feature behaviour retained for usable partial releases |
| v0.9 causal history buffer | Implemented; bounded history, stream identity, chronological ordering and late-backfill protection |
| v0.9 history-aware processing pipeline | Implemented; snapshots use the current decision cutoff and only eligible completed prior releases enter history |
| v0.9 motor-loss interface | Implemented and unit-tested; signed mechanical/DC power, non-negative synthetic losses and parameter provenance |
| v0.9 deterministic torque-split optimiser | Implemented as a bounded beta grid search with motor torque, speed and optional mechanical-power checks |
| Independent optimiser verification | Implemented; analytical and separate equation-based dense-grid reference cases |
| Host benchmark | Implemented; reports grid-size execution-time measurements on the development host |

### Current optimiser scope

The Python optimiser divides one signed total wheel-torque demand, `D`, using a front share, `beta`:

- Front wheel torque: `W_f = beta Ã— D`
- Rear wheel torque: `W_r = (1 - beta) Ã— D`

It evaluates `N + 1` candidates for `N` grid intervals and selects the feasible candidate with the lowest combined motor/inverter DC-terminal power plus auxiliary load. The initial implementation is limited to straight-line operation, non-negative forward motor speeds, and the same demand sign on both axles. Gear efficiency is included in wheel-to-shaft torque conversion; separately reported gear-loss diagnostics must not be added a second time.

**Important limitations:** the current Python objective does not yet include battery internal-resistance losses or the nonlinear battery feasibility calculation. It does not enforce tyre/yaw constraints, implement Guardian policy, or perform final actuator allocation. Its `VALID` status means feasible against the motor limits supplied to this Python component, not fully feasible for the vehicle. The C allocator and Guardian retain final authority.

The initial motor-loss coefficients and benchmark parameters are **synthetic**. They are not measured, calibrated, or approved vehicle parameters. The Python interface still requires coordination with Person A's C model and the shared parameter contract.

### Automated test evidence

Latest combined host-side regression run on **6 December 2026**:

| Test group | Passed |
|---|---:|
| v0.8 regression tests | 76 |
| v0.9 causal-history and processing tests | 28 |
| v0.9 motor-loss tests | 30 |
| v0.9 torque-split optimiser tests | 20 |
| v0.9 independent optimiser verification tests | 6 |
| **Combined** | **160 / 160** |

The independent verification cases cover symmetric and asymmetric motors, front-only and rear-only optima, a motor-limit-constrained grid boundary, and regenerative operation. Reference powers are calculated directly from the equations rather than through the optimiser's private evaluation helpers.

### Host benchmark evidence

A benchmark run used Python 3.14.6 on Windows 11, one warm-up, three measured repetitions, synthetic coefficients, and a fixed operating point (`D = 300 Nm`; both motor speeds `= 100 rad/s`). Median host times were:

| Grid intervals | Candidates | Median host time |
|---:|---:|---:|
| 100 | 101 | 1.476 ms |
| 1,000 | 1,001 | 24.953 ms |
| 10,000 | 10,001 | 217.028 ms |
| 100,000 | 100,001 | 1,466.624 ms |

The search has `O(N)` candidate-evaluation time and `O(1)` candidate-storage memory. These measurements are illustrative host results only. They are **not QNX target timings, worst-case execution-time evidence, or a hard real-time guarantee**.

### Planned / not yet demonstrated

- Signed battery chemical-energy accounting and associated motoring/regen tests.
- Integration of nonlinear battery feasibility, current/power limits and internal-resistance effects into the energy evaluation, aligned with Person A's C implementation.
- Jointly reviewed C/Python motor-loss parameters, torque conventions and total-demand/`beta` interface.
- Versioned observation/advisory DTO and software-in-the-loop (SIL) integration.
- Predictive optimisation and an AI-assisted approach, evaluated against the deterministic baseline.
- QNX-target integration, timing evidence and fault-handling regression.
- Matched-performance energy validation. No verified energy-saving percentage is claimed at this stage.

All Python tests above are host-side software tests. They do not establish QNX target verification, physical vehicle validity, real-time guarantees, or functional safety.

## 8. Development roadmap

The v0.9 report proposes the following release sequence. These are
planned milestones; completion requires implementation and evidence.

  -----------------------------------------------------------------------
  Planned release                     Scope
  ----------------------------------- -----------------------------------
  `0.9.0`                             Motor-loss model, energy
                                      calculations and initial baselines

  `0.9.1`                             Deterministic allocator and
                                      instantaneous optimiser

  `0.9.2`                             Versioned observation/advisory
                                      interface and causal features

  `0.9.3`                             Predictive optimiser, AI benchmark
                                      and closed-loop SIL

  `0.9.4`                             Asynchronous QNX integration

  `0.9.5`                             Fault and timing regression

  `1.0`                               Jointly reviewed demonstrator
  -----------------------------------------------------------------------

### Immediate next steps --- Person B
1. Implement signed battery energy accounting and motoring/regen energy tests.
2. Align the Python energy objective with Person A's nonlinear battery-feasibility and motor-loss implementation; avoid double-counting gear or conversion losses.
3. Agree the total wheel-torque demand, `beta`, wheel/shaft torque and parameter conventions with Person A before cross-language integration.
4. Define and test the versioned observation/advisory contract, then connect it through software-in-the-loop (SIL).
5. Develop predictive and AI-assisted approaches only after the deterministic baseline and its constraints are independently verified.
6. Measure timing on the intended QNX target; do not infer target real-time behaviour from Windows host benchmarks.

## 9. Repository structure

The repository contains current work and historical/reference material. The following is a high-level guide; exact contents may evolve.

```text
.
â”œâ”€â”€ common/                 # Shared project definitions and interfaces
â”œâ”€â”€ docs/                   # Project documentation and design references
â”œâ”€â”€ data/                   # Local/reference datasets and fixtures
â”œâ”€â”€ results/                # Generated analysis outputs
â”œâ”€â”€ runtime/                # Runtime references and supplied handover material
â”œâ”€â”€ scripts/
â”‚   â”œâ”€â”€ jev_v08/             # v0.8 trace parsing, validation and feature pipeline
â”‚   â””â”€â”€ jev_v09/             # v0.9 causal history, motor loss and optimiser
â”œâ”€â”€ src/                    # C/QNX source code
â”œâ”€â”€ tests/
â”‚   â”œâ”€â”€ jev_v08/             # v0.8 regression tests
â”‚   â””â”€â”€ jev_v09/             # v0.9 history, loss, optimiser and verification tests
â”œâ”€â”€ build.cmd               # Existing build helper
â””â”€â”€ README.md               # Main project overview
```

Important v0.9 Python files include:

```text
scripts/jev_v09/
â”œâ”€â”€ causal_history.py
â”œâ”€â”€ process_jev_features.py
â”œâ”€â”€ motor_loss.py
â”œâ”€â”€ torque_split_optimizer.py
â””â”€â”€ benchmark_torque_split_optimizer.py

tests/jev_v09/
â”œâ”€â”€ test_causal_history.py
â”œâ”€â”€ test_process_jev_features.py
â”œâ”€â”€ test_motor_loss.py
â”œâ”€â”€ test_torque_split_optimizer.py
â””â”€â”€ test_optimizer_verification.py
```

The `data/`, `runtime/`, and `results/` folders may contain local reference data, supplied fixtures, or generated outputs. Do not stage them indiscriminately. Check `.gitignore` and the team's data-sharing policy before adding any dataset or generated file to Git.

## 10. Running the Python tests

Run commands from the repository root in PowerShell.

### Run all JEV v0.8 and v0.9 tests

```powershell
python -m pytest tests/jev_v08/ tests/jev_v09/ -v
```

### Run the v0.9 optimiser verification tests

```powershell
python -m pytest tests/jev_v09/test_optimizer_verification.py -v
```

### Run the host-side optimiser benchmark

```powershell
python -m scripts.jev_v09.benchmark_torque_split_optimizer --repeats 5
```

The benchmark reports host execution-time measurements for several beta-grid sizes. It is not a QNX target benchmark or worst-case execution-time test. The Python tests are host-side software tests and do not establish QNX target verification, real-time performance, physical vehicle validity, or functional safety.

## 11. Git workflow and collaboration

Person B's Python/JEV changes should remain on:

``` text
feature/python-ai-pipeline
```

Person A's C/QNX work is maintained separately on:

``` text
feature/qnx-integrity-c
```

Use focused commits and stage only intended files.

``` powershell
git branch --show-current
git status --short
git add <specific-files>
git diff --cached --stat
git commit -m "Describe the change"
git push origin feature/python-ai-pipeline
```

Do not use `git add .` without checking the working tree. Avoid
accidentally committing local reference data, generated results, QNX
binaries, SDK files, VM images, credentials, private keys, or local IDE
settings. Coordinate shared interface and parameter changes with Person
A.

------------------------------------------------------------------------

## 12. Scope and limitations

This is an educational engineering simulation and research prototype. It
is not a production BMS, motor controller, vehicle ECU, or
safety-certified system.

In particular: - The supplied traces are selected regression fixtures,
not a representative real-world driving dataset. - The host campaign is
not QNX target evidence. - The QNX VM campaign is not physical HIL or
road-vehicle validation. - Synthetic motor-loss parameters must not be
presented as measured or calibrated values. - Host-side Python tests do
not establish hard-real-time performance, ASIL compliance, or production
safety. - No energy-saving result should be claimed without
matched-performance evaluation and reviewed evidence.

The project's success depends on clear interfaces, causal data handling,
deterministic fallback behaviour, reproducible tests, and fair energy
comparisons---not simply on adding an AI model.
