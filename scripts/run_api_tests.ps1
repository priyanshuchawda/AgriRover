$ErrorActionPreference = 'Stop'
Set-Location (Split-Path -Parent $PSScriptRoot)
python -m pip install -r requirements-test.txt
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
& .\scripts\build_bridge.ps1
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
python -m pytest tests/api -v
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
