$ErrorActionPreference = "Stop"
$code = Split-Path -Parent $PSScriptRoot
$out = Join-Path $env:TEMP "test_protocol.exe"
gcc -Wall -Wextra -Wshadow -std=c11 `
    -I "$PSScriptRoot\test_shim" -I "$code\app" -I "$code\comms" -I "$code\drivers" `
    "$PSScriptRoot\protocol.c" "$PSScriptRoot\test_protocol.c" -o $out
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
& $out
exit $LASTEXITCODE
