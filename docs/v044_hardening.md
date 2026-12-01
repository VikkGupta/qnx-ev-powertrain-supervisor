# v0.4.4 — EV14 robustness hardening

**Release:** QNX Integrated Vehicle Dynamics & Motion Supervisor v0.4.4
**Scope:** Input validation, state bounds, atomic integrated updates, strict command-line parsing and strict telemetry parsing.
**Vehicle parameters:** unchanged from `Nominal_AWD_EV_14DOF_Parameters_v0.1.json`.

## Why this increment exists

The v0.4.3 adversarial baseline was run on both Windows host and QNX x86_64. The same eight C API findings reproduced on both platforms. Host-only probes additionally found malformed CLI tokens being silently replaced by defaults and invalid CSV enums, flag strings and schema versions being accepted. v0.4.4 addresses those behaviours without changing the registered vehicle or powertrain calibration values.

## Implemented changes

### 1. Complete numerical screening of parameter sets

- Vehicle parameter validation checks finiteness of every scalar and four-corner array before physical range checks.
- CG height must be finite, positive and no greater than 2.5 m.
- Suspension friction must be finite and within 0–5,000 N per corner.
- The default road-friction coefficient must be in 0.05–1.5.
- Broad physical/numerical envelopes are applied to mass, inertias, geometry, suspension, tires, motors, brakes and numerical integration settings.
- EV14 powertrain validation checks every battery, motor, gearing, efficiency and brake parameter for finiteness and broad physical ranges, including initial battery temperature and initial SOC consistency.

### 2. Vehicle state and motion-limit validation

- Finite-only state acceptance is replaced with broad passenger-vehicle envelopes for translational velocity, angular rates, suspension coordinates and wheel speed.
- All motion-limit fields are explicitly checked for finiteness and positive/configured ranges.
- Trajectory road friction is constrained to 0.05–1.5 and speed to 0–150 m/s.
- Prior trajectory sample values required by continuity checks must be finite.

### 3. Transactional integrated control update

`vehicle_motion_system_step()` now executes against a candidate copy of the complete system state and a temporary telemetry record. The candidate is copied back to the caller only when the motion gate, powertrain update, vehicle integration and integrity observer all complete successfully.

On an invalid or failed step:

- vehicle state is unchanged;
- battery SOC and temperature are unchanged;
- previous brake actuator state is unchanged;
- supervisor observer and sequence state are unchanged;
- simulation time and sequence are unchanged;
- caller telemetry is unchanged.

The integrated API also checks road-height inputs, steering target/range, road-friction range, grade/bank range, state validity and supervisor/actuator state before processing.

### 4. Strict command-line parsing

The integrated scenario runner now:

- rejects non-numeric and partially numeric tokens;
- rejects NaN, infinity and `strtod()` range errors;
- rejects extra arguments;
- does not silently substitute defaults for malformed supplied arguments;
- enforces the documented bounds: duration 0.01–120 s, initial speed 0–250 km/h, road-wheel steering ±35°, accelerator/brake 0–1 and road friction 0.05–1.5.

Missing optional arguments continue to use documented defaults.

### 5. Strict schema-v1 telemetry validation

The CSV validator now requires the exact schema-v1 header, exact column order and row width; verifies schema version 1; checks finite numeric values, positive monotonic timestamps and consecutive positive sequences; validates SOC, voltage, speed and road-friction envelopes; whitelists supervisor modes and motion verdicts; parses hexadecimal flags and rejects unknown flag bits.

## Explicit scope limits

- Vehicle and powertrain nominal parameter values are unchanged.
- The 14-DOF model equations, 700 V battery calibration and dual-motor ratings are not recalibrated in this increment.
- CSV telemetry remains file-based, schema version 1; this is not live streaming.
- This hardening increment is not an ASIL argument, ISO 26262 work product or production safety certification.
- QNX v0.4.4 build/runtime evidence must be generated on the user's QNX SDP 8.0 target; host test results do not substitute for it.
