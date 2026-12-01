# Nominal Mid-size AWD EV — 14-DOF Parameter Baseline v0.1

**Purpose:** initial research/simulation baseline for a full-vehicle 14-DOF model with dual-motor AWD. This is not OEM calibration.

## Coordinate convention

- Body-frame origin: sprung-mass CG. `x` forward, `y` left, `z` up.
- Vehicle geometry datum: front axle centreline; longitudinal CG location is reported rearward from the front axle.
- Positive roll/pitch/yaw follow right-hand rule about +x/+y/+z. Freeze the implementation sign convention before coding.

## Key geometry and CG

| Parameter | Value | Unit | Notes |
|---|---:|---|---|
| Wheelbase | 2.95 | m | IONIQ 6 class anchor |
| Front track | 1.62 | m | Assumed |
| Rear track | 1.61 | m | Assumed |
| Total CG to front axle a | 1.46025 | m | Derived from 50.5% front static load |
| Total CG to rear axle b | 1.48975 | m | Derived |
| Total CG x from front axle | 1.46025 | m | Datum x=0 at front axle; positive rearward |
| Total CG y | 0.0 | m | Centreline |
| Total CG height | 0.53 | m | Assumed |
| Sprung CG height | 0.554 | m | Derived |
| Sprung CG to front axle | 1.455 | m | Derived including unsprung mass locations |
| Sprung CG to rear axle | 1.495 | m | Derived |

## Mass and sprung-body inertia

| Parameter | Value | Unit |
|---|---:|---|
| Total test mass | 2000 | kg |
| Sprung mass | 1812 | kg |
| Unsprung FL/FR/RL/RR | 46 / 46 / 48 / 48 | kg |
| Sprung roll inertia Ixx | 680 | kg m² |
| Sprung pitch inertia Iyy | 3000 | kg m² |
| Sprung yaw inertia Izz | 3315 | kg m² |
| Wheel rotational inertia each | 1.6 | kg m² |

## Full parameter list

The accompanying CSV is the complete flat register and the JSON is the grouped machine-readable configuration. It includes suspension, tire, steering, drivetrain, battery, brake, aero, road, integration and sensor assumptions.

## Derived static checks

- Static front axle load: 9908.1 N (50.5%).
- Static rear axle load: 9711.9 N (49.5%).
- Front static corner load: 4954.1 N per wheel.
- Rear static corner load: 4855.9 N per wheel.
- Mass closure: 2000 kg.
- Nominal pack energy: 84.0 kWh from nominal voltage × capacity.

## References

1. Hyundai Motor Europe, IONIQ 6 technical data: https://oneweb-www.hyundai.com/eu/en/models/ioniq-6/technical-data-downloads.html
2. Schramm & Prokop (2025), realistic German vehicle parameter space: https://doi.org/10.1177/16878132251390686
3. Kopylov et al., vehicle pitch dynamics and full vehicle parameter example: https://doi.org/10.1177/09544070231221600
4. Estimation of Tire Normal Forces including Suspension Dynamics (2021): https://www.mdpi.com/1996-1073/14/9/2378
5. Hsu & Chen (2012), vehicle parameter identification: https://pmc.ncbi.nlm.nih.gov/articles/PMC3522984/

## Critical caveats

- This is a nominal simulation baseline, not an OEM data set or validated digital twin.
- Assumed CG, inertia, motor, battery, suspension, damper and tire coefficients require calibration/sensitivity studies.
- The 800-V/84-kWh battery baseline replaces the legacy v0.4 illustrative pack for the expanded vehicle model; do not mix parameter sets.
- Dual motors with open differentials support front/rear torque distribution, not left/right independent electric torque vectoring.
- Controller gains are intentionally TBD until the plant and sign conventions are validated.
