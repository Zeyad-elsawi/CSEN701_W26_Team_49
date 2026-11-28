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
# Preferred: the kernel vendored in this folder (FreeRTOS-Kernel/, see VENDORED.md),
# so every machine builds the same pinned version. Falls back to FREERTOS_KERNEL_PATH
# or a FreeRTOS-Kernel cloned next to pico-sdk.
if(NOT DEFINED FREERTOS_KERNEL_PATH AND NOT DEFINED ENV{FREERTOS_KERNEL_PATH}
   AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/FreeRTOS-Kernel/tasks.c")
    set(FREERTOS_KERNEL_PATH "${CMAKE_CURRENT_SOURCE_DIR}/FreeRTOS-Kernel")
endif()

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
    comms/protocol.c              # M1: USB-serial ASCII protocol parser/formatters
    comms/wifi_tcp.c              # Wi-Fi TCP server (port 4242, runs alongside USB)
    app/state_machine.c           # M4: pure-C game state machine
)

if(USE_FREERTOS)
    # RTOS-only sources (need FreeRTOS headers)
    list(APPEND MS03_PROJECT_SOURCES
        tasks/rtos_objects.c          # M6: queues, mutexes, event group, timers, hooks, stats
        tasks/motor_task.c            # M7: motor control task
        tasks/comm_task.c             # M7: USB-serial communication task
        tasks/supervisor_task.c       # M7: game supervisor task (runs state machine)
        tasks/sensor_task.c           # M5: sensor polling task (stub until M5 implements)
        tasks/feedback_task.c         # M5: actuator feedback task (stub until M5 implements)
        tasks/display_task.c          # M5: LCD display task (stub until M5 implements)
    )
endif()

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
    pico_cyw43_arch_lwip_threadsafe_background
    hardware_pwm
    hardware_adc
    hardware_i2c
    hardware_clocks
)

target_compile_definitions(ms_03_team_49 PRIVATE
    MS03_WIFI_TCP=1
)

if(DEFINED WIFI_SSID AND NOT "${WIFI_SSID}" STREQUAL "")
    target_compile_definitions(ms_03_team_49 PRIVATE
        WIFI_SSID="${WIFI_SSID}"
        WIFI_PASSWORD="${WIFI_PASSWORD}"
    )
endif()

if(USE_FREERTOS)
    # Single-core FreeRTOS to match CSEN701 Tutorial 7 theory
    target_compile_definitions(ms_03_team_49 PRIVATE
        configNUMBER_OF_CORES=1
        USE_FREERTOS=1
        # 1 = print "# STATS" table every 5 s for the RM proof (tasks/RM_ANALYSIS.md §6).
        # Set to 0 for the final demo build.
        RTOS_STATS_ENABLE=1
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
