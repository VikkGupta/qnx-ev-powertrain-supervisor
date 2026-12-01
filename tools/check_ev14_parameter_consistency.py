#!/usr/bin/env python3
"""Check selected C defaults against the authoritative EV14 JSON register."""
from __future__ import annotations

import json
import math
import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
REGISTER = ROOT / "parameters" / "Nominal_AWD_EV_14DOF_Parameters_v0.1.json"
PT_SOURCE = ROOT / "src" / "ev14_powertrain.c"
VEH_SOURCE = ROOT / "src" / "ev14_model.c"
SYSTEM_SOURCE = ROOT / "src" / "vehicle_motion_system.c"


def symbol_values(doc: dict) -> dict[str, float | str]:
    out: dict[str, float | str] = {}
    for items in doc["groups"].values():
        for item in items:
            out[item["symbol"]] = item["value"]
    return out


def assignment(source: str, field: str) -> float:
    match = re.search(rf"p->{re.escape(field)}\s*=\s*([0-9]+(?:\.[0-9]+)?);", source)
    if not match:
        raise AssertionError(f"C default assignment not found for {field}")
    return float(match.group(1))


def main() -> int:
    doc = json.loads(REGISTER.read_text(encoding="utf-8"))
    values = symbol_values(doc)
    pt = PT_SOURCE.read_text(encoding="utf-8")
    veh = VEH_SOURCE.read_text(encoding="utf-8")
    system = SYSTEM_SOURCE.read_text(encoding="utf-8")
    checks = {
        "pack_nominal_voltage_v": "V_pack_nom",
        "ocv_0_v": "OCV_0",
        "ocv_50_v": "OCV_50",
        "ocv_100_v": "OCV_100",
        "capacity_ah": "Q_pack",
        "resistance_25c_ohm": "R0_25",
        "resistance_temp_coeff_per_k": "alpha_R",
        "max_discharge_current_a": "I_discharge_max",
        "max_charge_current_a": "I_charge_max",
        "max_discharge_power_w": "P_discharge_max",
        "max_charge_power_w": "P_charge_max",
        "thermal_capacity_j_per_k": "C_th_pack",
        "cooling_ua_w_per_k": "UA_pack",
        "initial_soc_0_1": "SOC_init",
        "min_soc_0_1": "SOC_min",
        "max_soc_0_1": "SOC_max",
        "thermal_derate_start_c": "T_derate_start",
        "thermal_safe_c": "T_safe",
        "auxiliary_power_w": "P_aux",
        "front_peak_power_w": "P_motor_front_peak",
        "front_continuous_power_w": "P_motor_front_cont",
        "front_peak_torque_nm": "T_motor_front_peak",
        "front_regen_torque_nm": "T_motor_front_regen",
        "front_gear_ratio": "i_gear_front",
        "front_gear_efficiency": "eta_gear_front",
        "front_motor_efficiency": "eta_mot_front",
        "front_regen_efficiency": "eta_regen_front",
        "rear_peak_power_w": "P_motor_rear_peak",
        "rear_continuous_power_w": "P_motor_rear_cont",
        "rear_peak_torque_nm": "T_motor_rear_peak",
        "rear_regen_torque_nm": "T_motor_rear_regen",
        "rear_gear_ratio": "i_gear_rear",
        "rear_gear_efficiency": "eta_gear_rear",
        "rear_motor_efficiency": "eta_mot_rear",
        "rear_regen_efficiency": "eta_regen_rear",
        "front_brake_max_nm": "T_brake_f_max",
        "rear_brake_max_nm": "T_brake_r_max",
        "front_brake_bias": "beta_brake_f",
        "brake_actuator_tau_s": "tau_brake",
        "brake_torque_slew_nmps": "dT_brake_max",
    }
    failed = []
    for field, symbol in checks.items():
        expected = float(values[symbol])
        actual = assignment(pt, field)
        if not math.isclose(actual, expected, rel_tol=0.0, abs_tol=1e-10):
            failed.append(f"{field}: C={actual} JSON[{symbol}]={expected}")
    # Steering actuator defaults are defined in the integrated system coordinator.
    for field, symbol in {
        "steering_actuator_tau_s": "tau_steer",
        "steering_rate_limit_radps": "delta_dot_max",
    }.items():
        match = re.search(rf"sys->{re.escape(field)}\s*=\s*([0-9]+(?:\.[0-9]+)?);", system)
        if not match:
            failed.append(f"system default assignment not found for {field}")
            continue
        actual = float(match.group(1))
        expected = float(values[symbol])
        if not math.isclose(actual, expected, rel_tol=0.0, abs_tol=1e-10):
            failed.append(f"{field}: C={actual} JSON[{symbol}]={expected}")
    # The motor max-speed defaults are derived from the same 16,000 rpm register entry.
    if "16000.0 * EV14_PT_RPM_TO_RADPS" not in pt:
        failed.append("motor max speed is not derived from the 16,000 rpm register anchor")
    # Check key mechanical defaults in the EV14 plant implementation as well.
    for field, expected in {
        "mass_total_kg": float(values["m_total"]),
        "mass_sprung_kg": float(values["m_s"]),
        "wheelbase_m": float(values["L"]),
        "front_motor_torque_max_Nm": float(values["T_motor_front_peak"]),
        "rear_motor_torque_max_Nm": float(values["T_motor_rear_peak"]),
        "front_gear_ratio": float(values["i_gear_front"]),
        "rear_gear_ratio": float(values["i_gear_rear"]),
    }.items():
        try:
            actual = assignment(veh, field)
        except AssertionError as exc:
            failed.append(str(exc))
            continue
        if not math.isclose(actual, expected, rel_tol=0.0, abs_tol=1e-9):
            failed.append(f"EV14 {field}: C={actual} JSON={expected}")
    if failed:
        print("Parameter consistency FAILED:")
        print("\n".join(f" - {x}" for x in failed))
        return 1
    print(f"Parameter consistency PASSED: {len(checks) + 7 + 2} C defaults match the v0.1 JSON register.")
    print("The original EVPS 330-380 V legacy parameter set is kept separate.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
