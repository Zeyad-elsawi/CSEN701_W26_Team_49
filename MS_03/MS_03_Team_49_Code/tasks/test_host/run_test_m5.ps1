# PC test for Member 5's tasks (sensor_task, feedback_task, display_task) on the
# FreeRTOS Windows simulator port. Real task code + real rtos_objects.c, fake HAL
# drivers. Needs only MinGW gcc (no Pico SDK).
#   Usage:  powershell -File tasks/test_host/run_test_m5.ps1
$ErrorActionPreference = "Stop"
$tasks = Split-Path -Parent $PSScriptRoot
$code  = Split-Path -Parent $tasks
$k     = Join-Path $code "FreeRTOS-Kernel"
$out   = Join-Path $env:TEMP "test_m5_tasks.exe"

# The FreeRTOS Windows port needs <timeapi.h>; old mingw.org gcc 6.x lacks it.
# Prefer MSYS2's gcc when it is installed.
if (Test-Path "C:\msys64\ucrt64\bin\gcc.exe") { $env:PATH = "C:\msys64\ucrt64\bin;$env:PATH" }

gcc -std=gnu11 -O0 -g -DRTOS_HOST_TEST -DORB_ALWAYS_ON=0 -DUI_ORB_CONTROL=0 -Wall -Wextra -Wshadow `
    -I "$PSScriptRoot\m5_shim" -I "$PSScriptRoot" -I "$tasks" -I "$code\app" -I "$code\drivers" `
    -I "$k\include" -I "$k\portable\MSVC-MingW" `
    "$tasks\sensor_task.c" "$tasks\feedback_task.c" "$tasks\display_task.c" `
    "$tasks\rtos_objects.c" "$PSScriptRoot\test_m5_tasks.c" `
    "$k\tasks.c" "$k\queue.c" "$k\list.c" "$k\timers.c" "$k\event_groups.c" `
    "$k\portable\MemMang\heap_4.c" "$k\portable\MSVC-MingW\port.c" `
    -lwinmm -o $out
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
& $out
exit $LASTEXITCODE
