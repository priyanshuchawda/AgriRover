$ErrorActionPreference = 'Stop'
Write-Host 'Running native Unity tests...'
pio test -e native -f test_native
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
