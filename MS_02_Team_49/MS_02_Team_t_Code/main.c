#include <stdio.h>
#include <stdbool.h>

#include "pico/stdlib.h"
#include "pico/cyw43_arch.h"

/* Include all HAL Drivers (Tutorial 4 Layered Architecture) */
#include "cap_touch_sensor.h"
#include "limit_switch.h"
#include "button_driver.h"
#include "lcd_driver.h"
#include "rgb_led_driver.h"
#include "buzzer_driver.h"
#include "motor_driver.h"
#include "electromagnet_driver.h"
#include "servo_driver.h"

/*
 * ============================================================================
 * MS_02_Team_49 — HARDWARE & DRIVER VERIFICATION APPLICATION (main.c)
 * ============================================================================
 * Fulfils all Milestone 2 Hardware Tasks:
 *   1. SENSOR VERIFICATION (Both Option A & Option B):
 *      - Reads Capacitive Touch Orb, Maze End Limit Switch, and Reset Button.
 *      - Option A (LED Sync): Synchronizes RGB LED colors directly with the
 *        sensors (GREEN when Orb touched, BLUE when Limit Switch pressed,
 *        RED when Orb released).
 *      - Option B (LCD Display): Continuously displays live sensor readings on
 *        Row 0 of the 16x2 I2C LCD ("ORB:ON  LIM:OFF").
 *   2. ACTUATOR VERIFICATION (Dummy-Control Performance Variation):
 *      - Cycles through actuator test stages automatically (or when pressing
 *        the Reset/Test button) and displays the active actuator test on Row 1
 *        of the LCD:
 *          Stage 0: Motors Forward MAX Speed (255)
 *          Stage 1: Motors Stop (0)
 *          Stage 2: Motors Backward HALF Speed (128)
 *          Stage 3: Motors Turn Left & Turn Right Pivot
 *          Stage 4: Electromagnet Hold -> Release + Servo 90 deg Sweep + Buzzer Beep
 * ============================================================================
 */

int main(void)
{
    stdio_init_all();

    /* Initialize onboard wireless chip LED as heartbeat indicator */
    if (cyw43_arch_init() == 0) {
        cyw43_arch_gpio_put(CYW43_WL_GPIO_LED_PIN, true);
    }

    /* 1. Initialize all Sensor HAL Drivers */
    cap_touch_init(CAP_TOUCH_PIN);
    limit_switch_init(LIMIT_SWITCH_PIN);
    button_init(RESET_BUTTON_PIN);

    /* 2. Initialize all Actuator & Display HAL Drivers */
    lcd_init();
    rgb_led_init();
    buzzer_init(BUZZER_PIN);
    motor_init();
    electromagnet_init(ELECTROMAGNET_RELAY_PIN);
    servo_init(SERVO_PIN);

    /* Welcome Banner on 16x2 I2C LCD */
    lcd_print_line(0, "Team 49 - MS_02");
    lcd_print_line(1, "Logic Grid Car");
    sleep_ms(1500);

    uint32_t tick_count = 0;
    uint8_t  actuator_stage = 0;

    /* Initialize previous sensor states from actual hardware so buzzer does not false-trigger at boot */
    bool     prev_orb_active    = cap_touch_is_active(CAP_TOUCH_PIN);
    bool     prev_limit_hit     = limit_switch_is_triggered(LIMIT_SWITCH_PIN);
    bool     prev_reset_pressed = button_is_pressed(RESET_BUTTON_PIN);
    uint32_t buzzer_off_tick    = 0;

    while (true) {
        /* ====================================================================
         * PART 1: READ ALL SENSORS THROUGH THEIR HAL DRIVERS
         * ==================================================================== */
        bool orb_active    = cap_touch_is_active(CAP_TOUCH_PIN);
        bool limit_hit     = limit_switch_is_triggered(LIMIT_SWITCH_PIN);
        bool reset_pressed = button_is_pressed(RESET_BUTTON_PIN);

        /* ====================================================================
         * PART 2: VERIFY SENSORS VIA OPTION A (LEDs + BUZZER) & OPTION B (LCD)
         * ==================================================================== */
        if (limit_hit) {
            /* Endgame Winning Switch pressed -> RGB turns BLUE */
            rgb_led_set_color(RGB_COLOR_BLUE);
        } else if (orb_active) {
            /* Hand on Capacitive Orb -> RGB turns GREEN */
            rgb_led_set_color(RGB_COLOR_GREEN);
            buzzer_off(BUZZER_PIN);
            buzzer_off_tick = 0;
        } else {
            /* Hand removed from Orb -> RGB turns RED */
            rgb_led_set_color(RGB_COLOR_RED);

            /* Project Logic: Sound buzzer for 3 seconds when hand is removed */
            if (prev_orb_active && !orb_active) {
                buzzer_on(BUZZER_PIN);
                buzzer_off_tick = tick_count + 30; /* 30 * 100ms = 3.0 seconds */
                printf("[Sensor Event] Orb released -> Red LED + 3s Buzzer Warning!\n");
            }
        }
        prev_orb_active = orb_active;

        /* Turn off warning buzzer once 3 seconds have elapsed */
        if (buzzer_off_tick > 0 && tick_count >= buzzer_off_tick) {
            buzzer_off(BUZZER_PIN);
            buzzer_off_tick = 0;
        }

        /* Option B: Format and display live sensory data on LCD Row 0 */
        char sensor_line[17];
        snprintf(sensor_line, sizeof(sensor_line), "O:%s L:%s R:%s",
                 orb_active    ? "ON " : "OFF",
                 limit_hit     ? "HIT" : "CLR",
                 reset_pressed ? "1"   : "0");
        lcd_print_line(0, sensor_line);

        /* Interactive Reset Button Check (Rising Edge) */
        if (reset_pressed && !prev_reset_pressed) {
            car_stop();
            electromagnet_hold(ELECTROMAGNET_RELAY_PIN);
            servo_set_angle(SERVO_PIN, 0);
            buzzer_beep_ms(BUZZER_PIN, 80);
            actuator_stage = 0;
            lcd_print_line(1, "RESET -> START!");
            printf("[Sensor Event] Reset Button Pressed -> Re-energized EM, Servo 0 deg\n");
        }
        prev_reset_pressed = reset_pressed;

        /* Interactive Endgame Limit Switch Check */
        if (limit_hit) {
            if (!prev_limit_hit) {
                car_stop();
                electromagnet_release(ELECTROMAGNET_RELAY_PIN);
                servo_set_angle(SERVO_PIN, 90);
                lcd_print_line(1, "WIN! EM:0 SRV:90");
                printf("[Sensor Event] Limit Switch Triggered -> Motors STOP, Reward Released!\n");
            }
            prev_limit_hit = true;
            tick_count++;
            sleep_ms(100);
            continue;
        }
        prev_limit_hit = false;

        /* ====================================================================
         * PART 3: DUMMY-CONTROL & VARY ACTUATOR PERFORMANCE (Every 2.5 seconds)
         * ==================================================================== */
        if (tick_count % 25 == 0) {
            switch (actuator_stage) {
                case 0:
                    /* Motors Forward at Full Speed (255), Electromagnet Holding, Servo 0 deg */
                    electromagnet_hold(ELECTROMAGNET_RELAY_PIN);
                    servo_set_angle(SERVO_PIN, 0);
                    car_move_forward(255);
                    lcd_print_line(1, "MOT:FWD 100% EM1");
                    printf("[Actuator Test] Motors Forward 255 (100%%), Electromagnet HOLD, Servo 0\n");
                    break;

                case 1:
                    /* Stop before reversing (Tutorial 4 requirement) */
                    car_stop();
                    servo_set_angle(SERVO_PIN, 45);
                    lcd_print_line(1, "STOP | SRV:45deg");
                    printf("[Actuator Test] Motors STOP, Servo 45 deg\n");
                    break;

                case 2:
                    /* Motors Backward at Half Speed (128) */
                    car_move_backward(128);
                    lcd_print_line(1, "MOT:REV 50%  EM1");
                    printf("[Actuator Test] Motors Reverse 128 (50%%)\n");
                    break;

                case 3:
                    /* Stop before pivoting */
                    car_stop();
                    servo_set_angle(SERVO_PIN, 90);
                    lcd_print_line(1, "STOP | SRV:90deg");
                    printf("[Actuator Test] Motors STOP, Servo 90 deg\n");
                    break;

                case 4:
                    /* Turn Left at 70% Speed (180) */
                    car_turn_left(180);
                    lcd_print_line(1, "CAR:TURN LEFT");
                    printf("[Actuator Test] Car Turn Left (180)\n");
                    break;

                case 5:
                    /* Stop before turning right */
                    car_stop();
                    servo_set_angle(SERVO_PIN, 180);
                    lcd_print_line(1, "STOP | SRV:180d");
                    printf("[Actuator Test] Motors STOP, Servo 180 deg\n");
                    break;

                case 6:
                    /* Turn Right at 70% Speed (180) */
                    car_turn_right(180);
                    lcd_print_line(1, "CAR:TURN RIGHT");
                    printf("[Actuator Test] Car Turn Right (180)\n");
                    break;

                case 7:
                    /* Reward Release Demo: Stop Motors, Drop Electromagnet, Servo 90 deg + Short Beep */
                    car_stop();
                    electromagnet_release(ELECTROMAGNET_RELAY_PIN);
                    servo_set_angle(SERVO_PIN, 90);
                    if (buzzer_off_tick == 0) {
                        buzzer_beep_ms(BUZZER_PIN, 100);
                    }
                    lcd_print_line(1, "REWARD:SRV90 EM0");
                    printf("[Actuator Test] Reward Drop! Electromagnet RELEASE, Servo 90 deg\n");
                    break;
            }

            actuator_stage = (actuator_stage + 1) % 8;
        }

        tick_count++;
        sleep_ms(100);
    }
}

