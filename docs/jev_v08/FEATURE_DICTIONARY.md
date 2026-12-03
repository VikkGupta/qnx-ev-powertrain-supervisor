# JEV v0.8 initial feature dictionary

## Initial approved input whitelist

The current initial whitelist contains four signals:

| Signal | Meaning | Unit / representation | Notes |
|---|---|---|---|
| `request_f` | Requested front motor-shaft torque | Nm, signed | Positive propulsion; negative regenerative request. |
| `request_r` | Requested rear motor-shaft torque | Nm, signed | Positive propulsion; negative regenerative request. |
| `soc` | Battery state of charge | Fraction | Expected representation is 0–1, not percent. |
| `temp` | Battery temperature | °C | Validate finite/plausible values and the exact source semantics before modelling. |

These are the initial signals available to the deterministic Guardian before arbitration and approved for the first JEV reference-advisor stage. Injected invalid values may occur in fault scenarios, so input validation is required.

## Causality and leakage rules

Only use values available by the observation/decision cutoff. Do not use:

- current-batch approved torque or Guardian decisions;
- authorization results or advice-acceptance outcomes;
- current-batch post-step states or diagnostics;
- fault-injection labels as predictor features;
- future outcomes or values from after the decision cutoff.

Historical diagnostics may be considered only when they come from successfully completed steps, precede the observation cutoff, and belong to the same run.

## Candidate extensions

Possible future observations include longitudinal speed, steering, yaw rate, lateral acceleration, motor speeds, battery voltage/current, previously dispatched/delivered torque, estimated road friction and road grade. Do not add these to the model until their acquisition, timestamp, validity and decision-time availability semantics are agreed.

Some plant fields are simulation truth rather than realistic sensor measurements. Mark them as simulation-only or estimated until the measurement interface and provenance are established.
