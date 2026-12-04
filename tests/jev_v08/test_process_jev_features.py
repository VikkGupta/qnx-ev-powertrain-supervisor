
import csv

import pytest

from scripts.jev_v08.process_jev_features import process_release_csv


def test_process_release_csv(tmp_path):
    # Create a small temporary input CSV.
    input_path = tmp_path / "input.csv"
    output_path = tmp_path / "output" / "features.csv"

    with input_path.open("w", newline="", encoding="utf-8") as file:
        writer = csv.DictWriter(
            file,
            fieldnames=["slot", "request_f", "request_r", "soc", "temp"],
        )
        writer.writeheader()
        writer.writerow({
            "slot": "1",
            "request_f": "50",
            "request_r": "75",
            "soc": "0.8",
            "temp": "25",
        })

    # Process the input and check the number of records.
    count = process_release_csv(input_path, output_path)

    assert count == 1
    assert output_path.exists()

    # Read the generated feature CSV.
    with output_path.open("r", newline="", encoding="utf-8") as file:
        rows = list(csv.DictReader(file))

    assert len(rows) == 1
    assert rows[0]["slot"] == "1"
    assert float(rows[0]["request_f"]) == 50
    assert float(rows[0]["request_r"]) == 75
    assert float(rows[0]["front_demand_abs"]) == 50
    assert float(rows[0]["rear_demand_abs"]) == 75
    assert float(rows[0]["total_demand_abs"]) == 125
    assert float(rows[0]["front_torque_share"]) == pytest.approx(0.4)


def test_rejects_missing_input_column(tmp_path):
    input_path = tmp_path / "missing.csv"
    output_path = tmp_path / "output.csv"

    input_path.write_text(
        "slot,request_f,request_r,soc\n"
        "1,50,75,0.8\n",
        encoding="utf-8",
    )

    with pytest.raises(ValueError, match="Missing required input columns"):
        process_release_csv(input_path, output_path)


def test_rejects_invalid_input_value(tmp_path):
    input_path = tmp_path / "invalid.csv"
    output_path = tmp_path / "output.csv"

    input_path.write_text(
        "slot,request_f,request_r,soc,temp\n"
        "1,not_a_number,75,0.8,25\n",
        encoding="utf-8",
    )

    with pytest.raises(ValueError, match="request_f is not numeric"):
        process_release_csv(input_path, output_path)


def test_rejects_non_finite_input(tmp_path):
    input_path = tmp_path / "non_finite.csv"
    output_path = tmp_path / "output.csv"

    input_path.write_text(
        "slot,request_f,request_r,soc,temp\n"
        "1,50,75,nan,25\n",
        encoding="utf-8",
    )

    with pytest.raises(ValueError, match="soc must be finite"):
        process_release_csv(input_path, output_path)

def test_pipeline_rejects_invalid_soc(tmp_path):
    input_path = tmp_path / "invalid_soc.csv"
    output_path = tmp_path / "output.csv"

    input_path.write_text(
        "slot,request_f,request_r,soc,temp\n"
        "1,50,75,1.2,25\n",
        encoding="utf-8",
    )

    with pytest.raises(ValueError, match="soc must be between"):
        process_release_csv(input_path, output_path)

    # Invalid data must not produce a feature CSV.
    assert not output_path.exists()