$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
Set-Location $root

& .\scripts\test_native.ps1
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

& .\scripts\run_simulation.ps1
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

& .\scripts\static_analysis.ps1
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

& .\scripts\build_firmware.ps1
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

& .\scripts\build_bridge.ps1
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

& .\scripts\run_api_tests.ps1
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
