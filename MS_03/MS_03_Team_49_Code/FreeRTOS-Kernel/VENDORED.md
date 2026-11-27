# Vendored FreeRTOS-Kernel (Member 6)

- **Source:** https://github.com/raspberrypi/FreeRTOS-Kernel (Raspberry Pi fork, the one the Pico SDK expects)
- **Commit:** `4f7299d6ea746b27a9dd19e87af568e34bd65b15` (2024-08-08), kernel `V11.1.0+`
- **License:** MIT (see `LICENSE.md`)

## Why it is vendored here
Every teammate (and the TA) can build `MS_03_Team_49_Code/` without cloning anything
into `C:/VSARM/sdk/pico/`. `FreeRTOS_Kernel_import.cmake` already searches
`${CMAKE_CURRENT_SOURCE_DIR}/FreeRTOS-Kernel` for the port directory.

## What was kept (trimmed from ~20 MB to ~2.4 MB)
| Path | Why |
|---|---|
| `*.c`, `include/` | Kernel core (tasks, queues, timers, event groups, lists, stream buffers) |
| `portable/MemMang/` | Heap allocators — we link `FreeRTOS-Kernel-Heap4` |
| `portable/ThirdParty/GCC/RP2350_ARM_NTZ/` | **Our port**: Pico 2 W, Cortex-M33, non-TrustZone |
| `portable/ThirdParty/GCC/RP2040/`, `RP2350_RISC-V/` | Kept so `FreeRTOS_Kernel_import.cmake` works if `PICO_PLATFORM` changes |
| `portable/MSVC-MingW/` | Windows simulator port used only by `tasks/test_host/` (PC unit test of `rtos_objects.c`) |

All other vendor ports were removed. Do **not** edit kernel sources; change behaviour
through `FreeRTOSConfig.h` only.

## Single-core note
The RP2350 port always compiles with `FREE_RTOS_KERNEL_SMP=1`, but because
`configNUMBER_OF_CORES == 1` the kernel uses its classic single-core scheduler,
which is the model Rate Monotonic analysis (Tutorial 7) assumes.
