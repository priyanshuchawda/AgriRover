$ErrorActionPreference = 'Stop'
Set-Location (Split-Path -Parent $PSScriptRoot)
python -m pip install gcovr==8.8
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
Remove-Item -Recurse -Force .pio\build\native_coverage -ErrorAction SilentlyContinue
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
pio test -e native_coverage -f test_native
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
gcovr --root . --filter 'lib/agrirover_core/' --filter 'lib/agrirover_api/' --exclude 'test/' --print-summary --txt
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
