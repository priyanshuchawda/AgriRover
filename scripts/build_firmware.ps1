$ErrorActionPreference = 'Stop'
Write-Host 'Compiling ESP8266 firmware (no upload, no flash)...'
pio run -e nodemcuv2
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
pio run -e nodemcuv2 -t buildfs
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
