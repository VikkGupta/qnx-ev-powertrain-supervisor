#!/usr/bin/env python3
"""Summarise and plot a captured EVPS v0.4 QNX plant console log."""

from __future__ import annotations

import argparse
import csv
import math
from pathlib import Path
from typing import Any

NUMERIC_FIELDS = (
    "time_s", "seq", "speed_mps", "soc", "temp_true_c", "temp_reported_c",
    "ocv_v", "terminal_v", "current_a", "battery_terminal_power_w",
    "motor_mechanical_power_w", "battery_i2r_loss_w", "motor_inverter_loss_w",
    "requested_nm", "supervisor_permitted_nm", "local_accepted_nm", "local_limit_nm",
    "observer_temp_c", "r_thermal_c", "r_voltage_v", "r_terminal_power_w",
    "r_power_conversion_w", "r_soc_fraction",
)


def load_telemetry(path: Path) -> list[dict[str, Any]]:
    lines = path.read_text(encoding="utf-8", errors="replace").splitlines()
    header_index = next(
        (i for i, line in enumerate(lines) if line.startswith("time_s,seq,")), None
    )
    if header_index is None:
        raise ValueError("Could not find the v0.4 plant CSV header (time_s,seq,...).")

    records: list[dict[str, Any]] = []
    for row in csv.DictReader(lines[header_index:]):
        if not row.get("seq"):
            break
        try:
            parsed: dict[str, Any] = {key: float(row[key]) for key in NUMERIC_FIELDS}
            parsed["limit_flags"] = row["limit_flags"]
            parsed["integrity_now"] = int(row["integrity_now"], 16)
            parsed["integrity_persistent"] = int(row["integrity_persistent"], 16)
            parsed["power_status"] = row["power_status"]
            parsed["mode"] = row["mode"]
        except (KeyError, TypeError, ValueError):
            break
        if all(math.isfinite(parsed[key]) for key in NUMERIC_FIELDS):
            records.append(parsed)

    if not records:
        raise ValueError("The log contains the header but no valid telemetry rows.")
    return records


def print_summary(rows: list[dict[str, Any]]) -> None:
    last = rows[-1]
    print(f"Samples captured:                         {len(rows)}")
    print(f"Last logical simulation time:             {last['time_s']:.2f} s")
    print(f"Maximum vehicle speed:                    {max(r['speed_mps'] for r in rows):.3f} m/s")
    print(f"Final SOC:                                {last['soc'] * 100.0:.3f} %")
    print(f"Final true / reported battery temperature: {last['temp_true_c']:.3f} / {last['temp_reported_c']:.3f} C")
    print(f"Final observer temperature:               {last['observer_temp_c']:.3f} C")
    print(f"Maximum terminal power:                   {max(r['battery_terminal_power_w'] for r in rows):.2f} W")
    print(f"Maximum |thermal residual|:                {max(abs(r['r_thermal_c']) for r in rows):.4f} C")
    print(f"Maximum |voltage residual|:                {max(abs(r['r_voltage_v']) for r in rows):.4f} V")
    print(f"Maximum |terminal-power residual|:         {max(abs(r['r_terminal_power_w']) for r in rows):.2f} W")
    print(f"Maximum |power-conversion residual|:       {max(abs(r['r_power_conversion_w']) for r in rows):.2f} W")
    print(f"Maximum |SOC/current residual|:            {max(abs(r['r_soc_fraction']) for r in rows):.8f}")
    print(f"Samples with immediate integrity flags:   {sum(r['integrity_now'] != 0 for r in rows)}")
    print(f"Samples with persistent integrity flags:  {sum(r['integrity_persistent'] != 0 for r in rows)}")
    print(f"Final mode:                               {last['mode']}")
    print("Note: true temperature is evaluator-only; it is not supplied to the supervisor observer.")


def make_plots(rows: list[dict[str, Any]], output_dir: Path) -> None:
    try:
        import matplotlib.pyplot as plt
    except ImportError as exc:
        raise RuntimeError("Matplotlib is not installed. Run: py -m pip install matplotlib") from exc

    output_dir.mkdir(parents=True, exist_ok=True)
    t = [r["time_s"] for r in rows]

    def save(filename: str, title: str, ylabel: str,
             series: list[tuple[str, str]]) -> None:
        fig, ax = plt.subplots()
        for field, label in series:
            ax.plot(t, [r[field] for r in rows], label=label)
        ax.set_title(title)
        ax.set_xlabel("Logical simulation time (s)")
        ax.set_ylabel(ylabel)
        ax.grid(True, alpha=0.3)
        ax.legend()
        fig.tight_layout()
        fig.savefig(output_dir / filename, dpi=160)
        plt.close(fig)

    save("v04_temperature_observer.png", "Battery temperature: plant, sensor and observer",
         "Temperature (C)", [("temp_true_c", "Plant truth (evaluator only)"),
                              ("temp_reported_c", "Reported sensor"),
                              ("observer_temp_c", "Supervisor observer")])
    save("v04_thermal_residual.png", "Thermal residual", "Residual (C)",
         [("r_thermal_c", "Reported - observer")])
    save("v04_voltage_residual.png", "Battery voltage-model residual", "Residual (V)",
         [("r_voltage_v", "Measured - observer model")])
    save("v04_power_residuals.png", "Power-domain residuals", "Residual (W)",
         [("r_terminal_power_w", "Terminal power - V*I"),
          ("r_power_conversion_w", "Motor power - eta*terminal power")])
    save("v04_soc_residual.png", "SOC/current consistency residual", "SOC fraction",
         [("r_soc_fraction", "Measured delta - coulomb-counted delta")])
    save("v04_torque_arbitration.png", "Torque arbitration", "Torque (Nm)",
         [("requested_nm", "Requested"),
          ("supervisor_permitted_nm", "Supervisor permitted"),
          ("local_accepted_nm", "Locally accepted")])
    save("v04_power_flow.png", "Power flow", "Power (W)",
         [("battery_terminal_power_w", "Battery terminal power"),
          ("motor_mechanical_power_w", "Motor mechanical power")])
    print(f"Plots written to: {output_dir.resolve()}")


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("log", type=Path, help="Captured plant stdout log")
    parser.add_argument("--no-plots", action="store_true", help="Print metrics without plotting")
    parser.add_argument("--output-dir", type=Path, default=Path("results/plots"))
    args = parser.parse_args()

    rows = load_telemetry(args.log)
    print_summary(rows)
    if not args.no_plots:
        make_plots(rows, args.output_dir)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
