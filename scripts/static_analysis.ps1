$ErrorActionPreference = 'Stop'
cppcheck --enable=warning,style --std=c++17 --error-exitcode=1 lib src simulation test
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
