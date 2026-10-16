cmake_minimum_required(VERSION 3.13)

# Select the Pico 2 W board configuration.
set(PICO_BOARD pico2_w)

# Include the Pico SDK.
include($ENV{PICO_SDK_PATH}/external/pico_sdk_import.cmake)

project(MS_01_Pico2W C CXX ASM)
set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)

pico_sdk_init()

add_executable(ms_01_pico2w
    main.c
)

# The project uses the standard Pico libraries for GPIO and timing.
target_link_libraries(ms_01_pico2w
    pico_stdlib
    pico_cyw43_arch_none
)

# Enable USB serial for debugging; disable UART output.
pico_enable_stdio_usb(ms_01_pico2w 1)
pico_enable_stdio_uart(ms_01_pico2w 0)

# Generate .uf2 and .hex outputs.
pico_add_extra_outputs(ms_01_pico2w)
