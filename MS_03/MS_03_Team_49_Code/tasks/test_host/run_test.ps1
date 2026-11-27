# PC unit test for tasks/rtos_objects.c on the FreeRTOS Windows simulator port.
# Needs only MinGW gcc (no Pico SDK).  Usage:  powershell -File tasks/test_host/run_test.ps1
$ErrorActionPreference = "Stop"
$tasks = Split-Path -Parent $PSScriptRoot
$code  = Split-Path -Parent $tasks
$k     = Join-Path $code "FreeRTOS-Kernel"
$out   = Join-Path $env:TEMP "test_rtos_objects.exe"

gcc -std=gnu11 -O0 -g -DRTOS_HOST_TEST -Wall -Wextra -Wshadow `
    -I "$PSScriptRoot" -I "$tasks" -I "$code\app" -I "$code\drivers" -I "$code\comms\test_shim" `
    -I "$k\include" -I "$k\portable\MSVC-MingW" `
    "$tasks\rtos_objects.c" "$PSScriptRoot\test_rtos_objects.c" `
    "$k\tasks.c" "$k\queue.c" "$k\list.c" "$k\timers.c" "$k\event_groups.c" `
    "$k\portable\MemMang\heap_4.c" "$k\portable\MSVC-MingW\port.c" `
    -lwinmm -o $out
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
& $out
exit $LASTEXITCODE
