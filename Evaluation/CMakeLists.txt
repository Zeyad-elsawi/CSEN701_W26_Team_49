cmake_minimum_required(VERSION 3.13)

set(PICO_BOARD pico2_w CACHE STRING "Board type")

include($ENV{PICO_SDK_PATH}/external/pico_sdk_import.cmake)

project(evaluation_team_49 C CXX ASM)
set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)

pico_sdk_init()

set(EVAL_SOURCES
    app/main.c
    comms/protocol.c
    comms/wifi_tcp.c
    drivers/button_driver.c
    drivers/buzzer_driver.c
    drivers/cap_touch_sensor.c
    drivers/electromagnet_driver.c
    drivers/lcd_driver.c
    drivers/limit_switch.c
    drivers/motor_driver.c
    drivers/rgb_led_driver.c
    drivers/servo_driver.c
)

add_executable(evaluation_team_49 ${EVAL_SOURCES})

set_source_files_properties(${EVAL_SOURCES} PROPERTIES
    COMPILE_OPTIONS "-Wall;-Wextra;-Wshadow"
)

if(DEFINED WIFI_SSID AND NOT "${WIFI_SSID}" STREQUAL "")
    target_compile_definitions(evaluation_team_49 PRIVATE
        WIFI_SSID="${WIFI_SSID}"
        WIFI_PASSWORD="${WIFI_PASSWORD}"
    )
endif()

target_include_directories(evaluation_team_49 PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/app"
    "${CMAKE_CURRENT_SOURCE_DIR}/comms"
    "${CMAKE_CURRENT_SOURCE_DIR}/drivers"
)

target_link_libraries(evaluation_team_49
    pico_stdlib
    pico_cyw43_arch_lwip_threadsafe_background
    hardware_pwm
    hardware_i2c
    hardware_clocks
)

pico_enable_stdio_usb(evaluation_team_49 1)
pico_enable_stdio_uart(evaluation_team_49 0)

pico_add_extra_outputs(evaluation_team_49)
