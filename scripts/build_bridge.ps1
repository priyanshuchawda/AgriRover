$ErrorActionPreference = 'Stop'
Set-Location (Split-Path -Parent $PSScriptRoot)
Write-Host 'Building native dashboard bridge...'
pio run -e native_bridge
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
