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

This section distinguishes completed host-side work from planned or
unverified integration.

### Completed and tested --- Person B Python work

  -----------------------------------------------------------------------
  Component                           Current status
  ----------------------------------- -----------------------------------
  Initial JEV v0.8 Python pipeline    Implemented

  Input validation                    Implemented and unit-tested

  Initial feature extraction          Implemented and unit-tested

  Feature-processing script           Implemented for the earlier
                                      reference workflow

  v0.8 trace parser                   Implemented

  v0.8.3 trace schema support         Implemented and tested for 40/71
                                      and 44/73 schemas

  Real fixture parsing                All 38 supplied release/step trace
                                      files across 19 scenario runs
                                      parsed without reported issues or
                                      malformed rows

  Decision-point filter               Implemented and unit-tested

  Observation eligibility vs batch    Validated against all 19 release
  outcome classification              scenario files
  -----------------------------------------------------------------------

The decision-point filter separates two questions:

1.  **Observation eligibility:** did the release reach a decision point,
    and are the four approved inputs advisory-usable?
2.  **Batch outcome:** did the associated plant operation complete, stop
    strictly, encounter a plant error, or remain incomplete?

A usable observation can be associated with an interrupted batch. Such
an observation may be suitable for current-observation feature
extraction, while its incomplete batch must not be treated as a
complete-batch energy result.

### Decision-point filter validation summary

The filter was run across the two supplied campaigns:

  Metric                  `v082_qnx`   `v083_host`   Combined
  --------------------- ------------ ------------- ----------
  Scenario files                   6            13         19
  Release records                417           932      1,349
  Usable observations            416           931      1,347
  Completed batches              415           928      1,343
  Incomplete batches               1             1          2
  Plant errors                     1             2          3
  Strict stops                     0             1          1

These are classification counts from the supplied regression traces.
They are not energy-performance results or proof of vehicle-level
correctness.

### Automated test evidence

At the latest recorded run: - New decision-point filter tests: **11
passed**. - Filter + input-validation + feature-extraction tests: **35
passed**. - The full project test suite was subsequently reported by the
developer as okay.

Run the suite again before relying on this result after further code
changes. A previously observed Windows-specific issue in an external
handover test involved the Unix `cksum` utility being unavailable on
Windows; do not alter the supplied handover package merely to suppress
that environment limitation.

### Planned / not yet demonstrated

The following are planned development items, not completed capabilities:

-   Integration of the decision-point filter into the end-to-end
    feature-processing pipeline.
-   Agreed and reviewed motor/inverter loss model.
-   Instantaneous energy optimiser.
-   Deterministic predictive optimiser.
-   AI-assisted predictive optimiser and benchmark.
-   Versioned observation/advisory interface and SIL integration.
-   Asynchronous QNX integration.
-   Integrated fault and timing regression.
-   Matched-performance energy validation and measured energy-saving
    claims.

No verified energy-saving percentage is claimed at this stage.

------------------------------------------------------------------------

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

1.  Integrate the decision-point filter into the feature-processing
    pipeline.
2.  Define and test how eligible decision observations are transformed
    into features.
3.  Specify causal history handling and release continuity rules before
    using history as model input.
4.  Agree the energy/loss model interface and parameter contract with
    Person A.
5.  Implement and evaluate the instantaneous optimiser after the loss
    model is available.
6.  Develop predictive and AI-assisted approaches only after a
    deterministic baseline exists.

------------------------------------------------------------------------

## 9. Repository structure

The repository contains both current work and historical/reference
material. The following is a high-level guide; exact contents may
evolve.

``` text
.
├── common/                 # Shared project definitions and interfaces
├── docs/                   # Project documentation and design references
├── data/                   # Local/reference datasets and fixtures
├── results/                # Generated analysis outputs
├── runtime/                # Runtime references and supplied handover material
├── scripts/
│   └── jev_v08/             # Python JEV v0.8 trace and feature pipeline
├── src/                    # C/QNX source code
├── tests/
│   └── jev_v08/             # Python JEV automated tests
├── build.cmd               # Existing build helper
└── README.md               # Main project overview
```

Important Python files include:

``` text
scripts/jev_v08/
├── input_validation.py
├── feature_extraction.py
├── process_jev_features.py
├── parse_v08_traces.py
└── decision_point_filter.py
```

The `data/`, `runtime/`, and `results/` folders may contain local
reference data, supplied fixtures, or generated outputs. Do not stage
them indiscriminately. Check `.gitignore` and the team's data-sharing
policy before adding any dataset or generated file to Git.

------------------------------------------------------------------------

## 10. Running the Python tests

Run commands from the repository root in PowerShell.

### Run all tests

``` powershell
python -m pytest -v
```

### Run JEV v0.8 tests

``` powershell
python -m pytest tests/jev_v08 -v
```

### Run the decision-point filter tests

``` powershell
python -m pytest tests/jev_v08/test_decision_point_filter.py -v
```

The Python tests are host-side software tests. They do not establish QNX
target verification, real-time performance, physical vehicle validity,
or functional safety.

------------------------------------------------------------------------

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
