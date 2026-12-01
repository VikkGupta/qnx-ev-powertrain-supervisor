# v0.4.4 QNX telemetry dashboard

Open `QNX_v0.4.4_Integrated_Dashboard.html` in Chrome or Edge. It is an offline page and uses the local `vendor/plotly.min.js` dependency. The page starts with an embedded host reference run from `results/raw/v044_host_reference.csv`.

## Load an actual QNX run

1. On QNX, write telemetry to a CSV file:

   ```sh
   cd /data/home/qnxuser
   ./vehicle_motion_system 10 40 2 0.35 0 0.95 > vehicle_motion_v044.csv
   ```

2. In Windows PowerShell, from the project root, fetch and validate it:

   ```powershell
   .\tools\fetch_qnx_telemetry.ps1
   ```

3. Open this HTML page and choose **Load QNX CSV**. Select `results\raw\qnx_vehicle_motion_v044.csv`.

The fetch helper defaults to `qnxuser@192.168.12.128` and `/data/home/qnxuser/vehicle_motion_v044.csv`. Both are configurable:

```powershell
.\tools\fetch_qnx_telemetry.ps1 -QnxTarget "qnxuser@192.168.12.128" -RemoteFile "/data/home/qnxuser/vehicle_motion_v044.csv" -Destination "results/raw/qnx_vehicle_motion_v044.csv"
```

The integrated executable writes one 100 Hz record per 10 ms control step. The dashboard can zoom, pan, toggle signal traces, inspect run metadata/events and download the currently loaded CSV.

**Connection mode:** CSV over SCP, not live streaming. No QNX web server, TCP telemetry daemon or dashboard-side socket is included in v0.4.4.
