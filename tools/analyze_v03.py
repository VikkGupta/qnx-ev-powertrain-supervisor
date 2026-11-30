#!/usr/bin/env python3
"""Summarise and optionally plot a captured EVPS v0.3 plant console log."""

from __future__ import annotations

import argparse
import csv
import math
from pathlib import Path
from typing import Any


def load_telemetry(path: Path) -> list[dict[str, Any]]:
    lines = path.read_text(encoding="utf-8", errors="replace").splitlines()
    header_index = next(
        (i for i, line in enumerate(lines) if line.startswith("time_s,seq,")),
        None,
    )
    if header_index is None:
        raise ValueError("Could not find the plant CSV header (time_s,seq,...).")

    records: list[dict[str, Any]] = []
    reader = csv.DictReader(lines[header_index:])
    numeric_fields = (
        "time_s", "seq", "speed_mps", "soc", "temp_true_c",
        "temp_reported_c", "ocv_v", "terminal_v", "current_a",
        "battery_terminal_power_w", "motor_mechanical_power_w",
        "battery_i2r_loss_w", "motor_inverter_loss_w", "requested_nm",
        "supervisor_permitted_nm", "local_accepted_nm", "local_limit_nm",
    )

    for row in reader:
        if not row.get("seq"):
            break
        try:
            parsed: dict[str, Any] = {key: float(row[key]) for key in numeric_fields}
            parsed["limit_flags"] = row["limit_flags"]
            parsed["power_status"] = row["power_status"]
            parsed["mode"] = row["mode"]
        except (KeyError, TypeError, ValueError):
            break
        if all(math.isfinite(parsed[key]) for key in numeric_fields):
            records.append(parsed)

    if not records:
        raise ValueError("The log contains the header but no valid telemetry rows.")
    return records


def print_summary(rows: list[dict[str, Any]]) -> None:
    last = rows[-1]
    max_power = max(row["battery_terminal_power_w"] for row in rows)
    max_current = max(row["current_a"] for row in rows)
    max_speed = max(row["speed_mps"] for row in rows)
    max_power_over = max(0.0, max_power - 65000.0)
    print(f"Samples captured:                  {len(rows)}")
    print(f"Last logical time:                  {last['time_s']:.2f} s")
    print(f"Maximum vehicle speed:              {max_speed:.3f} m/s ({max_speed * 3.6:.1f} km/h)")
    print(f"Final SOC:                          {last['soc'] * 100.0:.3f} %")
    print(f"Final true battery temperature:     {last['temp_true_c']:.3f} C")
    print(f"Final reported battery temperature: {last['temp_reported_c']:.3f} C")
    print(f"Maximum logged battery terminal power: {max_power:.2f} W")
    print(f"Maximum current:                    {max_current:.2f} A")
    print(f"Max logged power above 65 kW cap:   {max_power_over:.2f} W")
    print(f"Final motor mechanical power:       {last['motor_mechanical_power_w']:.2f} W")
    print(f"Final battery I2R loss:             {last['battery_i2r_loss_w']:.2f} W")
    print(f"Final mode:                         {last['mode']}")


def make_plots(rows: list[dict[str, Any]], output_dir: Path) -> None:
    try:
        import matplotlib.pyplot as plt
    except ImportError as exc:
        raise RuntimeError(
            "Matplotlib is not installed. Run: py -m pip install matplotlib"
        ) from exc

    output_dir.mkdir(parents=True, exist_ok=True)
    time_s = [row["time_s"] for row in rows]

    def save_plot(filename: str, title: str, ylabel: str, series: list[tuple[str, str]]) -> None:
        fig, ax = plt.subplots()
        for field, label in series:
            ax.plot(time_s, [row[field] for row in rows], label=label)
        ax.set_title(title)
        ax.set_xlabel("Logical simulation time (s)")
        ax.set_ylabel(ylabel)
        ax.grid(True, alpha=0.3)
        ax.legend()
        fig.tight_layout()
        fig.savefig(output_dir / filename, dpi=160)
        plt.close(fig)

    save_plot("speed.png", "Vehicle speed", "Speed (m/s)",
              [("speed_mps", "Vehicle speed")])
    save_plot("soc.png", "Battery state of charge", "SOC (%)",
              [("soc", "SOC fraction")])
    save_plot("battery_temperature.png", "Battery temperature", "Temperature (C)",
              [("temp_true_c", "Plant ground truth"),
               ("temp_reported_c", "Reported sensor")])
    save_plot("power_flow.png", "Power flow", "Power (W)",
              [("battery_terminal_power_w", "Battery terminal power"),
               ("motor_mechanical_power_w", "Motor mechanical power")])
    save_plot("torque.png", "Torque arbitration", "Torque (Nm)",
              [("requested_nm", "Requested"),
               ("supervisor_permitted_nm", "Supervisor permitted"),
               ("local_accepted_nm", "Locally accepted")])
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
