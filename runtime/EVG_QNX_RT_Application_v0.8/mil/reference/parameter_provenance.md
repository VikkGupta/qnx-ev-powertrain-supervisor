# Parameter provenance and reuse decisions

## Primary reference

The starting parameter source is the project's existing QNX repository file:

`reference/high_voltage_baseline/Nominal_AWD_EV_14DOF_Parameters_v0.1.json`

and its companion:

`reference/high_voltage_baseline/Nominal_AWD_EV_14DOF_Parameter_Baseline_v0.1.md`

These were copied from the supplied `qnx-ev-powertrain-supervisor-feature-qnx-integrity-c.zip` archive. The source documents explicitly state that the complete parameter set is an initial research/simulation baseline, not an OEM-calibrated data set.

## Reused high-voltage and powertrain values

| Parameter | Value in review model | Source classification / caveat |
|---|---:|---|
| Nominal pack voltage | 700 V | Engineering assumption for an 800-V-class architecture |
| Capacity | 120 Ah | Engineering assumption |
| Nominal energy | ~84 kWh | Reference-class anchor / 700 V x 120 Ah arithmetic |
| OCV at 0/50/100% SOC | 620/713/806 V | Engineering assumptions; not measured OCV curve |
| Pack resistance at 25 degC | 0.035 ohm | Engineering assumption |
| Resistance temperature coefficient | 0.006 1/K | Engineering assumption |
| Max discharge/charge current | 360/200 A | Engineering assumptions |
| Max discharge/charge power | 250/140 kW | Engineering assumptions |
| Pack thermal capacity | 450 kJ/K | Engineering assumption |
| Pack cooling UA | 100 W/K | Engineering assumption |
| Thermal derate/safe thresholds | 50/60 degC | Engineering assumptions; not safety limits |
| Initial SOC / temperature | 80% / 25 degC | Simulation initial conditions |
| Front motor peak torque / power | 200 Nm / 90 kW | Engineering assumptions |
| Rear motor peak torque / power | 280 Nm / 135 kW | Engineering assumptions |
| Front/rear regen torque magnitude | 160/220 Nm | Engineering assumptions |
| Gear reduction / efficiency | 9.0 / 0.97 | Engineering assumptions |
| Motor/inverter efficiency | 0.94 motoring / 0.90 regen | Constant-efficiency approximations |

## Vehicle parameters reused

| Parameter | Value | Source classification / caveat |
|---|---:|---|
| Total simulation mass | 2000 kg | Derived from 1925 kg curb anchor + 75 kg payload |
| Wheelbase | 2.95 m | Public reference anchor from IONIQ 6 technical data |
| CG to front / rear axle | 1.46025 / 1.48975 m | Derived from assumed 50.5/49.5% static load distribution |
| Yaw inertia | 3315 kg m^2 | Scaled research-based assumption from original parameter register |
| Effective rolling radius | 0.338 m | Engineering assumption from tire-size geometry reference |
| Cd / frontal area | 0.23 / 2.35 m^2 | Engineering assumptions; CdA computed as 0.5405 m^2 |
| Air density | 1.225 kg/m^3 | Standard-atmosphere assumption |
| Tire friction dry/wet/snow/ice | 0.95/0.65/0.30/0.10 | Scenario assumptions, not guaranteed road values |
| Cornering stiffness | 70 kN/rad per tyre, interpreted | The register gives `C_alpha=70 kN/rad`; this draft assumes per-tyre and multiplies by two per axle. Owner review required. |

## Carried-forward or newly explicit assumptions

- Rolling resistance `Crr=0.012` is carried forward from the earlier 330–380 V model assumptions preserved as `reference/high_voltage_baseline/legacy_330V_model_assumptions_v0.3.md`; it is not present in the active high-voltage parameter register. It is explicitly provisional. The legacy file is reference provenance only; its 330–380 V battery, motor and drivetrain assumptions are not active in this model.
- Static axle loads are used; suspension, roll, pitch and load transfer are not included.
- The model uses a single-track axle representation, so it cannot represent left/right torque vectoring or split-friction left/right behaviour.
- Motor speed is approximated from longitudinal speed and fixed gear ratio. Motor shaft inertia and rotor acceleration are not simulated.
- The tyre model is linear cornering stiffness plus axle-level friction saturation, not a calibrated tyre model.
- Battery OCV is piecewise linear and temperature is a single lumped state.

## Do not mix parameter sets

The 700-V nominal / 120-Ah pack is the high-voltage reference used here. Do not mix it with the older 330–380 V / 180 Ah / 65 kW v0.3 illustrative battery set. The included v0.3 assumptions file is retained only to provenance the carried-forward rolling-resistance assumption.

## v0.3 operating-domain parameters (new assumptions)

The forward-speed floor (0.50 m/s), maximum forward speed (80 m/s), lateral-speed/yaw-rate bounds, steering bound, friction range, grade range and pack-temperature range are model-validity limits selected for numerical and scenario control. They are **not** OEM component ratings, tyre limits or vehicle safety thresholds. Their values must be reviewed by the model owner before code generation.
