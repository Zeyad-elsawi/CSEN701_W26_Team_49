# Whole-firmware integration test on the FreeRTOS Windows simulator port:
# real tasks + state machine + protocol + rtos_objects, fake HAL drivers.
# Needs only MinGW gcc (no Pico SDK).
#   powershell -File tasks/test_host/run_test_integration.ps1
$ErrorActionPreference = "Stop"
$tasks = Split-Path -Parent $PSScriptRoot
$code  = Split-Path -Parent $tasks
$k     = Join-Path $code "FreeRTOS-Kernel"
$out   = Join-Path $env:TEMP "test_integration.exe"

if (Test-Path "C:\msys64\ucrt64\bin\gcc.exe") { $env:PATH = "C:\msys64\ucrt64\bin;$env:PATH" }

gcc -std=gnu11 -O0 -g -DRTOS_HOST_TEST -DORB_ALWAYS_ON=0 -DUI_ORB_CONTROL=0 -Wall -Wextra -Wshadow `
    -I "$PSScriptRoot\m5_shim" -I "$PSScriptRoot" -I "$tasks" -I "$code\app" -I "$code\drivers" -I "$code\comms" `
    -I "$k\include" -I "$k\portable\MSVC-MingW" `
    "$tasks\motor_task.c" "$tasks\sensor_task.c" "$tasks\supervisor_task.c" `
    "$tasks\feedback_task.c" "$tasks\display_task.c" "$tasks\rtos_objects.c" `
    "$code\app\state_machine.c" "$code\comms\protocol.c" `
    "$PSScriptRoot\test_integration.c" `
    "$k\tasks.c" "$k\queue.c" "$k\list.c" "$k\timers.c" "$k\event_groups.c" `
    "$k\portable\MemMang\heap_4.c" "$k\portable\MSVC-MingW\port.c" `
    -lwinmm -o $out
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
& $out
exit $LASTEXITCODE
