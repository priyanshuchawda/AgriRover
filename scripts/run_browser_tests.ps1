$ErrorActionPreference = 'Stop'
Set-Location (Split-Path -Parent $PSScriptRoot)
python -m pip install -r requirements-test.txt
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
python -m playwright install chromium
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
& .\scripts\build_bridge.ps1
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
python -m pytest tests/browser -v
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
