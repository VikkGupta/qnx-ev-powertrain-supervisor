# QNX EV Powertrain Supervisor

**QNX-based electric-vehicle powertrain and integrity-monitoring research prototype**  
**Member B workstream:** Python, telemetry data engineering, diagnostic ML and experimental analysis

> Educational engineering prototype. This repository is not a production BMS, motor controller, vehicle ECU or safety-certified system. Nothing in this project should be used to control a real vehicle.

---

## 1. Project overview

The project explores a QNX-based electric-vehicle powertrain supervision architecture and a companion host-side Python workflow for analysing simulation telemetry and developing diagnostic models.

The work is divided into two collaborating workstreams:

| Workstream | Primary responsibility | Main outputs |
|---|---|---|
| **Member A — QNX / C** | QNX processes, vehicle and powertrain models, deterministic integrity monitoring, C inference integration and QNX target verification | C implementation, shared interfaces, simulator telemetry, QNX build/runtime evidence |
| **Member B — Python / data / AI** | Telemetry ingestion and validation, feature engineering, synthetic scenario generation, model training/evaluation, model export and experimental analysis | Python tools, validated datasets, feature pipeline, model artifacts, metrics and plots |

Python runs on the development host for offline data preparation, training and analysis. It is **not part of the current QNX real-time control path**. The intended AI output is an advisory diagnostic class and confidence/validity indication. It must not issue motor torque commands, relax powertrain limits, clear a SAFE state or replace deterministic protection logic.

## 2. Important baseline and branch context

The repository has evolved through several increments. The following baselines must not be treated as interchangeable:

1. **Legacy v0.2 vertical slice:** the three-process QNX C application described in the original repository baseline (`vehicle_plant`, `powertrain_limits` and `vehicle_supervisor`). The Member B feature branch was initially created from this older baseline.
2. **v0.4.4 integrated EV14 reference:** a newer integrated vehicle-motion application and its host-generated reference telemetry. The file currently used by Member B, `data/reference/v044_host_reference.csv`, was obtained from the newer workstream for offline Python analysis. Its existence on this branch does not mean that the legacy v0.2 QNX executables implement the v0.4.4 application.
3. **EVPS-SYS-IF-001 v0.1 design proposal:** a future 7-DOF / dual-motor / protocol-v4 architecture. It is a design document, not proof that those interfaces or functions are implemented in the current branch.

Always confirm the target application, telemetry schema and feature interface with both members before integrating code across branches. In particular, do not mix the legacy protocol-v3 services, the v0.4.4 EV14 telemetry model and the design-only protocol-v4 proposal.

### Collaboration branches

| Branch | Purpose |
|---|---|
| `main` | Stable project baseline |
| `feature/qnx-integrity-c` | Member A's QNX/C development |
| `feature/python-ai-pipeline` | Member B's Python, data and AI development |
| `integration/v04-ai` | Joint integration and release-candidate work |

Member B changes should be developed on `feature/python-ai-pipeline`, not directly on `main` or Member A's feature branch. Shared schema, feature-order and C/Python interface changes require review by both members.

---

## 3. Current implementation status

### Member B — completed host-side work

| Component | Current status | Description |
|---|---|---|
| `scripts/inspect_telemetry.py` | Implemented and run | Loads the reference CSV and reports dimensions, columns and sample records |
| `scripts/summarize_telemetry.py` | Implemented and run | Reports missing values, selected signal statistics, sampling interval, sequence continuity, motion modes and flag counts; includes an event-detail section for powertrain-limit records |
| `scripts/telemetry_io.py` | Implemented | Reusable CSV loading and initial schema, numeric, timestamp, sequence, flag-format and basic physical-range validation |
| `scripts/validate_telemetry.py` | Implemented and run | Runs the reusable validator against the reference dataset |
| `scripts/test_telemetry_io.py` | Implemented and run | Unit tests for valid data and malformed/invalid inputs |

**Latest reported test result:** 15 unit tests passed. The reference dataset also passed all validation checks currently implemented in `telemetry_io.py`.

The current validator is an initial validation layer, not a complete specification of every one of the 66 telemetry fields or every physical operating envelope. Its ranges are basic sanity constraints and must be refined against the authoritative simulator/interface specification.

### Reference telemetry checkpoint

Dataset: `data/reference/v044_host_reference.csv`  
Schema version: `1`  
Records: `300`  
Columns: `66`  
Time span: `0.01 s` to `3.00 s`  
Sampling interval: `0.01 s` (100 Hz supervisory telemetry)

Initial inspection found:

- No empty cells in the inspected CSV.
- Strictly increasing timestamps at a constant 10 ms interval.
- 300 unique, continuous sequence numbers.
- All 300 records report `motion_mode = NORMAL`.
- `integrity_flags`, `persistent_integrity_flags` and `motion_flags` are zero for all records.
- Six records (sequences 295–300; 2.95–3.00 s) contain `powertrain_limit_flags = 0x00000002`.
- In those six records, requested and applied front/rear torque values were equal in the current event-detail report.

**Flag interpretation is pending confirmation from Member A.** The non-zero value must not be described as a fault, derating event or a particular limit until its authoritative bit definition is confirmed. The present three-second nominal reference file does not, by itself, provide a representative fault-training dataset.

### Current work not yet completed

- Full validation of all fields and physically meaningful ranges.
- Confirmation of powertrain flag bit definitions and residual equations/units.
- Feature engineering and leakage review.
- Reproducible synthetic scenario/data generator and labelled fault runs.
- Train/validation/test datasets split by complete run or scenario seed.
- Rule-based diagnostic baseline and ML model training/evaluation.
- Model export to a generated C header/manifest and Python-to-C parity vectors.
- AI inference integration and target-side QNX verification.

---

## 4. Repository layout

The Member B workstream is being organised as follows:

```text
qnx-ev-powertrain-supervisor/
├── common/                         # Shared C message definitions (legacy baseline)
├── src/                            # QNX C application sources (legacy baseline)
├── scripts/
│   ├── inspect_telemetry.py         # CSV structure inspection
│   ├── summarize_telemetry.py       # Exploratory statistics and event summary
│   ├── telemetry_io.py              # Reusable loading and validation functions
│   ├── validate_telemetry.py        # Run the telemetry validator
│   └── test_telemetry_io.py         # Unit tests for telemetry validation
├── data/
│   └── reference/
│       └── v044_host_reference.csv  # Reference telemetry used for offline analysis
├── docs/                            # Architecture, interface and project notes
├── results/                         # Generated reports/plots (ignored by Git)
├── build/                           # Generated QNX binaries (ignored by Git)
├── build.cmd                        # Legacy QNX build script
└── README.md
```

The exact contents may evolve as the Python pipeline grows. Do not commit generated binaries, SDK files, VMware images, credentials, private keys or local IDE settings. The `.gitignore` currently excludes build outputs, results, logs, Python cache files and `.vscode/` settings.

**Reference-data tracking:** the reference CSV is currently present in the Member B working tree. Before committing it, confirm that its provenance, sharing permission, file size and the team's repository policy permit tracking it in Git. If it should remain external, document how teammates obtain it and keep it out of commits.

---

## 5. Host-side Python workflow

### Environment

The current scripts use Python's standard library (`csv`, `pathlib`, `statistics`, `collections`, `math` and `unittest`). No third-party Python packages are required for the implemented ingestion and validation tools at this stage. A dependency file can be introduced when plotting or ML libraries are selected.

Run commands from the repository root in PowerShell.

### Inspect the dataset

```powershell
python scripts/inspect_telemetry.py
```

Prints the dataset dimensions, column names and a preview of the first records.

### Generate an exploratory summary

```powershell
python scripts/summarize_telemetry.py
```

Reports missing cells, selected signal statistics, time-step information, sequence continuity, mode distribution and system flag counts. The powertrain-event section lists the records with non-zero powertrain-limit flags and compares requested with applied front/rear torque.

### Validate a telemetry file

```powershell
python scripts/validate_telemetry.py
```

Loads `data/reference/v044_host_reference.csv` through `telemetry_io.py` and reports validation issues, if any.

### Run automated unit tests

```powershell
python -m unittest discover -s scripts -p "test_*.py" -v
```

The current test suite has **15 reported passing tests**. Tests use controlled sample records to exercise valid data and invalid conditions. The suite should be rerun after changes to the loader or validator.

---

## 6. Member B data-engineering and AI roadmap

The planned pipeline is:

```text
Simulation / reference logs + run metadata
                  │
                  ▼
        Telemetry ingestion
                  │
                  ▼
       Schema and quality checks
                  │
                  ▼
     Dataset preparation / run splits
                  │
                  ▼
          Feature engineering
                  │
                  ▼
   Rule baseline + ML training/evaluation
                  │
                  ▼
       Model export and parity vectors
                  │
                  ▼
       Joint C/QNX integration checks
                  │
                  ▼
        Matched experiments and report
```

### 6.1 Telemetry ingestion and validation

- Load versioned CSV telemetry and its run/scenario metadata.
- Validate required fields, schema version, missing values, numeric finiteness, timestamps, sequence values and flag formatting.
- Extend checks to all relevant columns and approved physical operating ranges.
- Produce a clear quality report and reject or quarantine unsuitable runs rather than silently repairing them.

### 6.2 Feature engineering

The initial proposed cross-domain residual features are:

| Proposed feature | Current CSV field | Meaning / status |
|---|---|---|
| `r_temp` | `thermal_residual_C` | Thermal observer/sensor residual; equation, sign and filtering to be confirmed |
| `r_voltage` | `voltage_residual_V` | Voltage consistency residual; definition to be confirmed |
| `r_terminal_power` | `terminal_power_residual_W` | Terminal-power consistency residual; definition to be confirmed |
| `r_conversion_power` | `conversion_residual_W` | Power-conversion consistency residual; definition to be confirmed |
| `r_soc` | `soc_current_residual` | SOC/current consistency residual; definition to be confirmed |

These are candidate features, not a frozen deployment interface. Member A must confirm that each feature can be calculated from signals available to the QNX inference function, with agreed equations, units, sign conventions, validity rules and update timing. Member B will document feature order and preprocessing; both members must approve the interface before export/integration.

### 6.3 Synthetic scenario generation

Python may generate controlled, reproducible datasets to develop and test the pipeline independently of new simulator runs. Planned experiments include nominal sensor noise, temperature sensor under-reporting/bias, gradual drift, voltage/current measurement bias, spikes and missing/stale samples.

Synthetic data must be marked as synthetic and carry scenario configuration, random seed, fault type, injection start/stop and run identity in a separate manifest. Generated labels and evaluator-only truth must never be included in the model input features. Synthetic results are not a substitute for validating against simulator-generated runs.

### 6.4 Initial diagnostic model

The proposed first ML baseline is standardised multiclass logistic regression because it is compact, interpretable and suitable for bounded C inference. It will be compared against deterministic/rule-based diagnostic logic before any more complex model is considered.

Candidate classes from the project charter include:

- `NORMAL` — no supported fault signature detected.
- `TEMP_SENSOR_UNDERREPORT` — residual pattern consistent with under-reported battery temperature.
- `VOLTAGE_SENSOR_BIAS` — voltage residual pattern consistent with measurement bias.
- `CURRENT_SENSOR_BIAS` — current residual pattern consistent with measurement bias.
- `UNKNOWN` / low confidence — no supported class should be asserted.

Class definitions and thresholds remain subject to joint review. Model evaluation should include macro-F1, per-class precision/recall, confusion matrix, nominal false-positive rate and low-confidence behaviour. Splits must be performed by complete run or scenario seed, not by randomly distributing adjacent time samples across train and test sets.

### 6.5 Export and QNX integration support

After the feature contract and model are frozen, Member B will prepare:

- Model coefficients and intercepts.
- Feature means/scales and exact feature ordering.
- Class identifiers/order and model version.
- Generated C header and model manifest.
- Python-to-C parity vectors with expected scores and outputs.

Member A owns the C inference wrapper and QNX runtime integration. Invalid, stale, non-finite, wrong-version or low-confidence AI output must be rejected; deterministic diagnostics and fallback behaviour must continue unchanged. AI remains advisory and cannot command torque or override local powertrain limits.

---

## 7. Legacy QNX v0.2 vertical-slice build and run

This section preserves the original QNX v0.2 instructions for the legacy three-process baseline present in the older branch. It does **not** describe how to build or run the newer v0.4.4 integrated EV14 application.

### Build on Windows

1. Open VS Code.
2. In QNX Toolkit, select the installed SDP.
3. Select **QNX Commands → Open QNX Local Terminal**.
4. Change directory to this project folder.
5. Run:

```cmd
build.cmd
```

The script uses `qcc -Vgcc_ntox86_64` and produces:

- `build\vehicle_plant`
- `build\powertrain_limits`
- `build\vehicle_supervisor`

### Deploy to the QNX VMware target

Find the target IP address using `ifconfig -a` inside the QNX virtual machine. Set the address in Windows PowerShell:

```powershell
$QNX_TARGET_IP = "YOUR_QNX_TARGET_IP"
```

From the project directory, copy the three binaries:

```powershell
scp -o MACs=hmac-sha2-256 build\vehicle_plant build\powertrain_limits build\vehicle_supervisor qnxuser@${QNX_TARGET_IP}:/data/home/qnxuser/
```

If the installed OpenSSH SCP client requires legacy SCP mode, use `-O`:

```powershell
scp -O -o MACs=hmac-sha2-256 build\vehicle_plant build\powertrain_limits build\vehicle_supervisor qnxuser@${QNX_TARGET_IP}:/data/home/qnxuser/
```

### Run on QNX

Open three separate SSH sessions:

```powershell
ssh -m hmac-sha2-256 qnxuser@${QNX_TARGET_IP}
```

In each QNX session:

```sh
cd /data/home/qnxuser
chmod +x vehicle_plant powertrain_limits vehicle_supervisor
```

Start the servers first.

**Terminal 1 — powertrain limits:**

```sh
./powertrain_limits
```

Expected service registration:

```text
[limits] Ready. Service: /dev/name/local/evps_powertrain_limits
```

**Terminal 2 — supervisor:**

```sh
./vehicle_supervisor
```

Expected service registration:

```text
[supervisor] Ready. Service: /dev/name/local/evps_vehicle_supervisor
```

**Terminal 3 — vehicle plant/client:**

```sh
./vehicle_plant 100
```

The plant runs 100 logical cycles by default. A different count from 1 to 10000 can be requested, for example:

```sh
./vehicle_plant 500
```

The plant prints a compact CSV-like telemetry view every 10 cycles. The limits and supervisor processes remain running so another plant run can connect. Stop server sessions with Ctrl+C when finished.

### Protocol and IPC

The legacy common message contract lives in `common/evps_messages.h`. Messages include a type, protocol version, sequence number, `CLOCK_MONOTONIC` sample timestamp, message size and source ID.

The servers use `name_attach()` and `MsgReceive()`; the plant uses `name_open()` and `MsgSend()`; servers return fixed-size responses with `MsgReply()`. Receivers validate received and source message lengths using the `_msg_info` populated by `MsgReceive()`.

### Legacy v0.2 acceptance checks

- All three binaries compile using the QNX x86_64 compiler target.
- Both server services register successfully.
- The plant connects to both services.
- 100 measurement/limits/supervisor cycles complete.
- Responses have matching sequence and timestamp values.
- The supervisor's permitted propulsion torque is finite and non-negative.
- The powertrain-limits process independently accepts or clamps the proposed torque against its local envelope.
- The plant applies only the locally accepted torque.
- The nominal starting-condition run remains in NORMAL mode.

These checks describe the original v0.2 vertical-slice acceptance scope. They are not evidence of v0.4.4 runtime validation or of a measured wall-clock 100 Hz real-time loop.

---

## 8. Data integrity, leakage and authority boundaries

- The simulated plant owns physical ground truth. A field present in an offline CSV is not automatically suitable as a model input.
- True battery temperature (`battery_temp_true_C`), injected-fault labels, scenario IDs, random seeds and evaluator-only channels are references for labelling/evaluation, not classifier inputs.
- Only approved supervisor-visible measurements and residuals may enter the deployed inference feature vector.
- Dataset partitions must be separated by complete simulation run or scenario seed to avoid temporal leakage.
- Model outputs are diagnostic suggestions only. Deterministic observer logic, supervisor state/mode handling and independent powertrain-limit checks retain authority.
- If inference is invalid, unavailable, late, non-finite, wrong-version or low-confidence, the deterministic path continues without depending on AI.

## 9. Known limitations and open decisions

1. Obtain the authoritative definition of `powertrain_limit_flags` bit `0x00000002` from Member A before interpreting the six flagged reference records.
2. Confirm residual equations, sign conventions, units, validity rules, filtering and persistence semantics with Member A.
3. Confirm which QNX component and telemetry schema will host the eventual C inference interface. Keep version-specific adapters if the current v0.4.4 and future protocol-v4 paths differ.
4. Confirm whether the reference CSV may be committed to the shared repository.
5. Add broader physical-range and cross-field consistency checks based on documented simulator assumptions.
6. Generate additional nominal and faulted scenario runs. The current three-second reference file contains only NORMAL motion-mode records and is not sufficient for a robust multiclass ML evaluation by itself.
7. Complete QNX build, deployment, runtime, timing and host-target correlation evidence for whichever integrated application is selected. Host-side Python success does not establish QNX target acceptance.

## 10. Scope and safety statement

This project is an educational engineering simulation and research prototype. It is not a production BMS, motor controller, vehicle ECU or safety-certified system. Host-side tests, synthetic datasets and VMware simulation results do not establish production safety, ASIL compliance, hard-real-time performance or real-vehicle validity. Any model or controller change must be tested within the agreed simulation and QNX verification process, with deterministic protections remaining authoritative.

---

## 11. Immediate next steps

1. Confirm and document the meaning of powertrain-limit flag `0x00000002` with Member A.
2. Finish the full telemetry validation specification and tests for the relevant schema-v1 fields.
3. Review the five candidate residual features and freeze their equations, units, ordering and validity rules jointly.
4. Build a reusable feature-generation module and inspect nominal residual distributions.
5. Implement a seeded synthetic sensor-fault scenario generator and keep labels/truth separate from model inputs.
6. Create run-level train/validation/test partitions, establish a rule baseline, then train and evaluate logistic regression.
7. Export an agreed compact model package and support Member A's C/QNX integration with parity vectors.

## 12. Contribution and change policy

Keep Member B Python/data/AI changes on `feature/python-ai-pipeline`. Use focused commits with descriptive messages and rerun the unit tests before pushing. Coordinate changes to shared C headers, telemetry schemas, residual definitions, feature ordering, model classes and model interfaces with Member A. Do not merge or replace the stable baseline without review.

**Current Member B checkpoint:** telemetry inspection, first-pass summary, reusable CSV loader/validator and 15 reported unit tests are complete. Feature engineering, synthetic fault data generation, model training, export and QNX AI integration are planned next.
