[CmdletBinding()]
param(
    [string]$QnxTarget = "qnxuser@192.168.12.128",
    [string]$RemoteFile = "/data/home/qnxuser/vehicle_motion_v043.csv",
    [string]$Destination = "results/raw/qnx_vehicle_motion_v043.csv"
)

$ErrorActionPreference = "Stop"
$repoRoot = Split-Path -Parent $PSScriptRoot
$destinationPath = Join-Path $repoRoot $Destination
$destinationDirectory = Split-Path -Parent $destinationPath
New-Item -ItemType Directory -Force -Path $destinationDirectory | Out-Null

$remoteSpec = "${QnxTarget}:$RemoteFile"
Write-Host "Fetching QNX telemetry from $remoteSpec" -ForegroundColor Cyan
scp -o MACs=hmac-sha2-256 $remoteSpec $destinationPath
if ($LASTEXITCODE -ne 0) {
    throw "SCP failed with exit code $LASTEXITCODE. Check QNX connectivity, credentials and remote file path."
}

$validator = Join-Path $PSScriptRoot "validate_motion_telemetry.py"
$python = Get-Command python -ErrorAction SilentlyContinue
if ($python) {
    python $validator $destinationPath
    if ($LASTEXITCODE -ne 0) {
        throw "Telemetry was copied but validation failed. Preserve the file and inspect the reported issue."
    }
} else {
    Write-Warning "Python was not found. Telemetry was copied but schema validation was skipped."
}

Write-Host "Telemetry saved to: $destinationPath" -ForegroundColor Green
