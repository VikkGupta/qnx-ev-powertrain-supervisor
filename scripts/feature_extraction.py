
import json
import math
from pathlib import Path

# Support both direct script execution and package-style imports.
try:
    from .telemetry_io import load_telemetry
except ImportError:
    from telemetry_io import load_telemetry


# Locate the project and reference dataset.
PROJECT_ROOT = Path(__file__).resolve().parent.parent
INPUT_FILE = PROJECT_ROOT / "data" / "reference" / "v044_host_reference.csv"

# Save the generated features separately from the original telemetry.
OUTPUT_FILE = (
    PROJECT_ROOT
    / "results"
    / "features"
    / "v044_host_reference_features.json"
)

FEATURE_VERSION = "feature-contract-v0.1"


def get_number(row, column):
    """Read a CSV value and return a finite float, or None if invalid."""

    raw_value = row.get(column)

    # Check whether the required field is missing or empty.
    if raw_value is None or str(raw_value).strip() == "":
        return None

    try:
        value = float(raw_value)
    except (TypeError, ValueError):
        return None

    # Reject NaN and infinity.
    if not math.isfinite(value):
        return None

    return value


def create_feature(name, value, unit, source_signals, evidence_id):
    """Create one feature using our initial feature-contract structure."""

    valid = value is not None

    return {
        "feature_name": name,
        "value": value,
        "unit": unit,
        "valid": valid,
        "quality": "VALID" if valid else "INVALID",
        "source_signals": source_signals,
        "definition_version": FEATURE_VERSION,
        "evidence_id": evidence_id,
    }


def extract_features(rows, source_name):
    """Calculate derived features for every telemetry record."""

    feature_records = []

    for row_index, row in enumerate(rows, start=1):

        # Retain the original sequence number for traceability.
        sequence = row.get("sequence") or str(row_index)

        evidence_id = f"{source_name}/sequence-{sequence}"

        # Read the required source signals.
        speed = get_number(row, "speed_mps")
        thermal_residual = get_number(row, "thermal_residual_C")
        voltage_residual = get_number(row, "voltage_residual_V")
        terminal_power_residual = get_number(
            row, "terminal_power_residual_W"
        )
        conversion_residual = get_number(
            row, "conversion_residual_W"
        )
        soc_current_residual = get_number(
            row, "soc_current_residual"
        )
        battery_voltage = get_number(row, "battery_voltage_V")
        battery_current = get_number(row, "battery_current_A")

        # Feature 1: Convert vehicle speed from m/s to km/h.
        speed_kph = speed * 3.6 if speed is not None else None

        # Features 2-6: Calculate the magnitudes of residuals.
        abs_thermal = (
            abs(thermal_residual)
            if thermal_residual is not None else None
        )

        abs_voltage = (
            abs(voltage_residual)
            if voltage_residual is not None else None
        )

        abs_terminal_power = (
            abs(terminal_power_residual)
            if terminal_power_residual is not None else None
        )

        abs_conversion = (
            abs(conversion_residual)
            if conversion_residual is not None else None
        )

        abs_soc_current = (
            abs(soc_current_residual)
            if soc_current_residual is not None else None
        )

        # Feature 7: Calculate electrical power using voltage and current.
        voltage_current_power = (
            battery_voltage * battery_current
            if battery_voltage is not None
            and battery_current is not None
            else None
        )

        # Store all features for this telemetry record.
        features = {
            "speed_kph": create_feature(
                "speed_kph",
                speed_kph,
                "km/h",
                ["speed_mps"],
                evidence_id,
            ),
            "absolute_thermal_residual_C": create_feature(
                "absolute_thermal_residual_C",
                abs_thermal,
                "°C",
                ["thermal_residual_C"],
                evidence_id,
            ),
            "absolute_voltage_residual_V": create_feature(
                "absolute_voltage_residual_V",
                abs_voltage,
                "V",
                ["voltage_residual_V"],
                evidence_id,
            ),
            "absolute_terminal_power_residual_W": create_feature(
                "absolute_terminal_power_residual_W",
                abs_terminal_power,
                "W",
                ["terminal_power_residual_W"],
                evidence_id,
            ),
            "absolute_conversion_residual_W": create_feature(
                "absolute_conversion_residual_W",
                abs_conversion,
                "W",
                ["conversion_residual_W"],
                evidence_id,
            ),
            "absolute_soc_current_residual": create_feature(
                "absolute_soc_current_residual",
                abs_soc_current,
                "SOC fraction",
                ["soc_current_residual"],
                evidence_id,
            ),
            "voltage_current_power_W": create_feature(
                "voltage_current_power_W",
                voltage_current_power,
                "W",
                ["battery_voltage_V", "battery_current_A"],
                evidence_id,
            ),
        }

        # Keep the original time and sequence with the calculated features.
        record = {
            "sequence": sequence,
            "time_s": get_number(row, "time_s"),
            "features": features,
        }

        feature_records.append(record)

    return feature_records


def main():
    """Load, process and save the reference telemetry features."""

    # Load the CSV using our existing reusable loader.
    fieldnames, rows = load_telemetry(INPUT_FILE)

    print("DETERMINISTIC FEATURE EXTRACTION")
    print(f"Input dataset: {INPUT_FILE.name}")
    print(f"Telemetry records: {len(rows)}")
    print(f"Telemetry columns: {len(fieldnames)}")

    # Extract the seven features from every record.
    feature_records = extract_features(rows, INPUT_FILE.name)

    # Create the output folder if it does not exist.
    OUTPUT_FILE.parent.mkdir(parents=True, exist_ok=True)

    # Store the results as structured JSON.
    output_data = {
        "feature_contract_version": FEATURE_VERSION,
        "source_file": INPUT_FILE.name,
        "record_count": len(feature_records),
        "feature_names": list(feature_records[0]["features"].keys())
        if feature_records else [],
        "records": feature_records,
    }

    with OUTPUT_FILE.open("w", encoding="utf-8") as file:
        json.dump(output_data, file, indent=2, allow_nan=False)

    # Count valid and invalid values for every feature.
    print("\nFEATURE VALIDITY")

    if feature_records:
        for feature_name in feature_records[0]["features"]:
            valid_count = sum(
                record["features"][feature_name]["valid"]
                for record in feature_records
            )

            print(
                f"{feature_name}: "
                f"{valid_count}/{len(feature_records)} valid"
            )

    print(f"\nFeature output saved to: {OUTPUT_FILE}")


if __name__ == "__main__":
    main()
