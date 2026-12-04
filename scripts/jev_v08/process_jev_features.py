
"""Process a JEV release trace and generate an engineered-feature CSV."""

import argparse
import csv
from pathlib import Path

try:
    from feature_extraction import extract_features
    from input_validation import validate_inputs
except ModuleNotFoundError:
    from scripts.jev_v08.feature_extraction import extract_features
    from scripts.jev_v08.input_validation import validate_inputs


# Find the repository root relative to this script.
PROJECT_ROOT = Path(__file__).resolve().parents[2]

# Default location of the reference scenarios.
DEFAULT_FIXTURE_DIR = (
    PROJECT_ROOT
    / "runtime"
    / "EVG_QNX_RT_Application_v0.8"
    / "docs"
    / "jev_fixtures"
)

# Default location for our generated feature files.
DEFAULT_OUTPUT_DIR = PROJECT_ROOT / "data" / "v08_reference" / "features"

# The four approved JEV inputs.
INPUT_FIELDS = ("request_f", "request_r", "soc", "temp")

# The six features produced by our feature extractor.
FEATURE_FIELDS = (
    "front_demand_abs",
    "rear_demand_abs",
    "total_demand_abs",
    "front_torque_share",
    "soc_lower_margin",
    "temperature_margin",
)


def process_release_csv(input_path, output_path):
    """Read a release CSV, calculate features and save a new CSV."""

    processed_rows = []

    # Open and read the original release CSV.
    with input_path.open("r", newline="", encoding="utf-8") as file:
        reader = csv.DictReader(file)

        # Check that all four approved inputs exist.
        if reader.fieldnames is None:
            raise ValueError("The input CSV has no header.")

        missing_fields = [
            field for field in INPUT_FIELDS
            if field not in reader.fieldnames
        ]

        if missing_fields:
            raise ValueError(
                f"Missing required input columns: {missing_fields}"
            )

        # Process each release record independently.
        for row_number, row in enumerate(reader, start=2):

            # Validate all four approved inputs before feature extraction.
            validation = validate_inputs(
                *(row.get(field) for field in INPUT_FIELDS)
            )

            # Reject the record if any input fails validation.
            if not validation["advisory_usable"]:
                raise ValueError(
                    f"Row {row_number}: "
                    + "; ".join(validation["errors"])
                )

            # Use the validated numerical values.
            input_values = validation["values"]

            # Calculate the six derived features.
            features = extract_features(**input_values)

            # Preserve the release slot as the record identifier.
            output_row = {
                "slot": row["slot"],
                **input_values,
                **{
                    field: features[field]
                    for field in FEATURE_FIELDS
                },
            }

            processed_rows.append(output_row)

    # Define the output CSV column order.
    output_fields = ["slot", *INPUT_FIELDS, *FEATURE_FIELDS]

    # Create the output directory if it does not exist.
    output_path.parent.mkdir(parents=True, exist_ok=True)

    # Write the processed records into a separate CSV file.
    with output_path.open("w", newline="", encoding="utf-8") as file:
        writer = csv.DictWriter(file, fieldnames=output_fields)
        writer.writeheader()
        writer.writerows(processed_rows)

    return len(processed_rows)


def main():
    parser = argparse.ArgumentParser(
        description="Generate engineered JEV features from a release CSV."
    )

    parser.add_argument(
        "--scenario",
        default="nominal_r01",
        choices=[
            "nominal_r01",
            "advice_valid_r01",
            "advice_expire_dispatch_r01",
            "partial_fault_r01",
        ],
        help="Reference scenario to process.",
    )

    parser.add_argument(
        "--fixture-dir",
        type=Path,
        default=DEFAULT_FIXTURE_DIR,
        help="Directory containing the reference release CSV files.",
    )

    parser.add_argument(
        "--output-dir",
        type=Path,
        default=DEFAULT_OUTPUT_DIR,
        help="Directory for generated feature CSV files.",
    )

    args = parser.parse_args()

    input_path = (
        args.fixture_dir / f"{args.scenario}_release.csv"
    )

    output_path = (
        args.output_dir / f"{args.scenario}_features.csv"
    )

    if not input_path.exists():
        raise FileNotFoundError(
            f"Input release CSV not found: {input_path}"
        )

    record_count = process_release_csv(input_path, output_path)

    print("=" * 60)
    print("JEV FEATURE PIPELINE")
    print("=" * 60)
    print(f"Scenario:         {args.scenario}")
    print(f"Records processed: {record_count}")
    print(f"Output file:       {output_path}")
    print("Processing complete.")


if __name__ == "__main__":
    main()
