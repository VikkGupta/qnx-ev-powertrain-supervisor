#!/usr/bin/env bash
set -euo pipefail

mkdir -p build
CC="${CC:-cc}"
CFLAGS="-std=c11 -Wall -Wextra -Wpedantic -Werror"

$CC $CFLAGS -Icommon tests/test_evps_model.c src/evps_model.c -lm -o build/test_evps_model
$CC $CFLAGS -Icommon -Itests/qnx_mock tests/test_evps_integrity.c src/evps_integrity.c src/evps_model.c -lm -o build/test_evps_integrity
$CC $CFLAGS -Icommon tests/test_ev14_model.c src/ev14_model.c -lm -o build/test_ev14_model
$CC $CFLAGS -Icommon tests/test_ev14_powertrain.c src/ev14_powertrain.c -lm -o build/test_ev14_powertrain
$CC $CFLAGS -Icommon tests/test_ev14_supervisor.c src/ev14_powertrain.c src/ev14_supervisor.c -lm -o build/test_ev14_supervisor
$CC $CFLAGS -Icommon tests/test_vehicle_motion_system.c src/ev14_model.c src/ev14_powertrain.c src/ev14_supervisor.c src/vehicle_motion_system.c -lm -o build/test_vehicle_motion_system
$CC $CFLAGS -Icommon src/vehicle_motion_supervisor.c src/ev14_model.c src/ev14_powertrain.c src/ev14_supervisor.c src/vehicle_motion_system.c -lm -o build/vehicle_motion_system_host

./build/test_evps_model
./build/test_evps_integrity
./build/test_ev14_model
./build/test_ev14_powertrain
./build/test_ev14_supervisor
./build/test_vehicle_motion_system

python3 tools/check_ev14_parameter_consistency.py
./build/vehicle_motion_system_host 3 40 2 0.35 0 0.95 > results/raw/v044_host_reference.csv
python3 tools/validate_motion_telemetry.py results/raw/v044_host_reference.csv
python3 tools/run_host_scenarios.py
python3 tools/build_dashboard.py
$CC $CFLAGS -Icommon tests/test_ev14_monkey.c src/ev14_model.c src/ev14_powertrain.c src/ev14_supervisor.c src/vehicle_motion_system.c -lm -o build/test_ev14_monkey
python3 tools/run_ev14_monkey.py --root . --c-harness build/test_ev14_monkey --host-exe build/vehicle_motion_system_host

echo "All host-side v0.4.4 tests and telemetry checks passed."
