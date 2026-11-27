$ErrorActionPreference = 'Stop'
Write-Host 'Running deterministic native simulation...'
pio run -e native_sim -t exec
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
