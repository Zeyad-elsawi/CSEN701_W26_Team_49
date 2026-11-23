cmake_minimum_required(VERSION 3.13)

# Select the Pico 2 W board configuration (matches MS_01 setup).
set(PICO_BOARD pico2_w)

# Include the Pico SDK.
include($ENV{PICO_SDK_PATH}/external/pico_sdk_import.cmake)

project(MS_02_Team_49 C CXX ASM)
set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)

pico_sdk_init()

# Explicitly list every .c file (Tutorial 4 Slide 22 requirement)
add_executable(ms_02_team_49
    MS_02_Team_49_Code/main.c
    MS_02_Team_49_Code/cap_touch_sensor.c
    MS_02_Team_49_Code/limit_switch.c
    MS_02_Team_49_Code/button_driver.c
    MS_02_Team_49_Code/lcd_driver.c
    MS_02_Team_49_Code/rgb_led_driver.c
    MS_02_Team_49_Code/buzzer_driver.c
    MS_02_Team_49_Code/motor_driver.c
    MS_02_Team_49_Code/electromagnet_driver.c
    MS_02_Team_49_Code/servo_driver.c
)

target_include_directories(ms_02_team_49 PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/MS_02_Team_49_Code"
)

# Link standard Pico libraries + MCAL hardware peripherals (Tutorial 4: ADC, PWM, I2C, Clocks)
target_link_libraries(ms_02_team_49
    pico_stdlib
    pico_cyw43_arch_none
    hardware_pwm
    hardware_adc
    hardware_i2c
    hardware_clocks
)

# Enable USB serial for debugging; disable UART output.
pico_enable_stdio_usb(ms_02_team_49 1)
pico_enable_stdio_uart(ms_02_team_49 0)

# Generate .uf2, .hex, and .bin outputs.
pico_add_extra_outputs(ms_02_team_49)

