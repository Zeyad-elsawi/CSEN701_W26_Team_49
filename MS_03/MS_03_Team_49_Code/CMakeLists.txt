cmake_minimum_required(VERSION 3.13)

# Select the Pico 2 W board configuration (matches MS_01 / MS_02).
set(PICO_BOARD pico2_w)

# Include the Pico SDK.
include($ENV{PICO_SDK_PATH}/external/pico_sdk_import.cmake)

project(MS_03_Team_49 C CXX ASM)
set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)

pico_sdk_init()

# FreeRTOS-Kernel integration (Tutorial 7 Appendix A4).
# Auto-detects FreeRTOS-Kernel cloned next to pico-sdk OR via FREERTOS_KERNEL_PATH.
if(DEFINED FREERTOS_KERNEL_PATH OR DEFINED ENV{FREERTOS_KERNEL_PATH} OR EXISTS "${PICO_SDK_PATH}/../FreeRTOS-Kernel")
    include(FreeRTOS_Kernel_import.cmake)
    set(USE_FREERTOS ON)
else()
    message(WARNING "FREERTOS_KERNEL_PATH is not set; building base scaffold without FreeRTOS-Kernel.")
    set(USE_FREERTOS OFF)
endif()

# Explicitly list every .c file (Tutorial 4 Slide 22 requirement)
set(MS03_PROJECT_SOURCES
    app/main.c
    drivers/button_driver.c
    drivers/buzzer_driver.c
    drivers/cap_touch_sensor.c
    drivers/electromagnet_driver.c
    drivers/lcd_driver.c
    drivers/limit_switch.c
    drivers/motor_driver.c
    drivers/rgb_led_driver.c
    drivers/servo_driver.c
    # TODO (MS_03): Add tasks/*.c, comms/*.c, and app/state_machine.c as they are implemented
)

add_executable(ms_03_team_49
    ${MS03_PROJECT_SOURCES}
)

# Enforce clean compiler warnings on Team 49's own source files without touching SDK internals
set_source_files_properties(${MS03_PROJECT_SOURCES} PROPERTIES
    COMPILE_OPTIONS "-Wall;-Wextra;-Wshadow"
)

target_include_directories(ms_03_team_49 PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}"
    "${CMAKE_CURRENT_SOURCE_DIR}/app"
    "${CMAKE_CURRENT_SOURCE_DIR}/drivers"
    "${CMAKE_CURRENT_SOURCE_DIR}/tasks"
    "${CMAKE_CURRENT_SOURCE_DIR}/comms"
)

target_link_libraries(ms_03_team_49
    pico_stdlib
    pico_cyw43_arch_none
    hardware_pwm
    hardware_adc
    hardware_i2c
    hardware_clocks
)

if(USE_FREERTOS)
    # Single-core FreeRTOS to match CSEN701 Tutorial 7 theory
    target_compile_definitions(ms_03_team_49 PRIVATE
        configNUMBER_OF_CORES=1
        USE_FREERTOS=1
    )
    target_link_libraries(ms_03_team_49
        FreeRTOS-Kernel-Heap4
    )
endif()

# USB serial is our Laptop <-> Pico link (COM5 @ 115200); UART stdio disabled.
pico_enable_stdio_usb(ms_03_team_49 1)
pico_enable_stdio_uart(ms_03_team_49 0)

# Generate .uf2, .hex, and .bin outputs.
pico_add_extra_outputs(ms_03_team_49)
