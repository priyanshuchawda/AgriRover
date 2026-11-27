$ErrorActionPreference = 'Stop'
cppcheck --enable=warning,style --std=c++17 lib src simulation test
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
