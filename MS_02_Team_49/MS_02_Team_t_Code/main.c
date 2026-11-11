#include <stdio.h>
#include <stdbool.h>
#include <string.h>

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
 *      - Option A (LED Sync): RGB LED follows the sensors
 *        (GREEN = Orb touched, RED = Orb released, BLUE = Limit Switch pressed).
 *        Releasing the Orb also sounds the buzzer for 3 seconds (project spec).
 *      - Option B (LCD Display): Row 0 shows live sensor readings
 *        ("O:ON  L:CLR R:0").
 *   2. ACTUATOR VERIFICATION (Dummy-Control Performance Variation):
 *      Every 2.5 s the next actuator test stage runs; Row 1 of the LCD shows it:
 *          Stage 0: Electromagnet HOLD, Servo 0 deg, Motors Forward 100%
 *          Stage 1: Motors Stop
 *          Stage 2: Motors Backward 50%
 *          Stage 3: Motors Stop
 *          Stage 4: Car Pivot Left 70%
 *          Stage 5: Motors Stop
 *          Stage 6: Car Pivot Right 70%
 *          Stage 7: Reward Release: Motors Stop, Electromagnet RELEASE, Servo 90 deg
 *          Stage 8: Servo 180 deg (full-range sweep check)
 *      Pressing the Reset button mimics the project Reset: motors stop,
 *      electromagnet re-energizes, servo returns to 0 deg, test restarts at Stage 0.
 *
 * All timing is based on the real clock (to_ms_since_boot), so slow LCD
 * writes cannot stretch the 3-second buzzer warning or the stage period.
 * ============================================================================
 */

#define LOOP_PERIOD_MS        50u
#define STAGE_PERIOD_MS       2500u
#define BUZZER_WARNING_MS     3000u
#define NUM_ACTUATOR_STAGES   9u

static uint32_t now_ms(void)
{
    return to_ms_since_boot(get_absolute_time());
}

/* Only rewrite an LCD row when its text changes (I2C LCD writes are slow) */
static void lcd_update_line(uint8_t row, const char *text)
{
    static char shown[2][17] = { "", "" };
    if (row > 1 || strncmp(shown[row], text, 16) == 0) {
        return;
    }
    strncpy(shown[row], text, 16);
    shown[row][16] = '\0';
    lcd_print_line(row, text);
}

static void run_actuator_stage(uint8_t stage)
{
    switch (stage) {
        case 0:
            electromagnet_hold(ELECTROMAGNET_RELAY_PIN);
            servo_set_angle(SERVO_PIN, 0);
            car_move_forward(MOTOR_SPEED_MAX);
            lcd_update_line(1, "MOT:FWD 100% EM1");
            printf("[Actuator Test] Motors Forward 255 (100%%), Electromagnet HOLD, Servo 0\n");
            break;

        case 1:
            /* Stop before reversing (Tutorial 4 requirement) */
            car_stop();
            lcd_update_line(1, "MOT:STOP (WAIT)");
            printf("[Actuator Test] Motors STOP\n");
            break;

        case 2:
            car_move_backward(128);
            lcd_update_line(1, "MOT:REV 50%  EM1");
            printf("[Actuator Test] Motors Reverse 128 (50%%)\n");
            break;

        case 3:
            car_stop();
            lcd_update_line(1, "MOT:STOP -> LEFT");
            printf("[Actuator Test] Motors STOP\n");
            break;

        case 4:
            car_turn_left(180);
            lcd_update_line(1, "CAR:TURN LEFT");
            printf("[Actuator Test] Car Turn Left (180 = 70%%)\n");
            break;

        case 5:
            car_stop();
            lcd_update_line(1, "MOT:STOP -> RGT");
            printf("[Actuator Test] Motors STOP\n");
            break;

        case 6:
            car_turn_right(180);
            lcd_update_line(1, "CAR:TURN RIGHT");
            printf("[Actuator Test] Car Turn Right (180 = 70%%)\n");
            break;

        case 7:
            /* Reward Release Demo: Stop Motors, Drop Electromagnet, Servo 90 deg */
            car_stop();
            electromagnet_release(ELECTROMAGNET_RELAY_PIN);
            servo_set_angle(SERVO_PIN, 90);
            lcd_update_line(1, "REWARD:SRV90 EM0");
            printf("[Actuator Test] Reward Drop! Electromagnet RELEASE, Servo 90 deg\n");
            break;

        case 8:
            servo_set_angle(SERVO_PIN, 180);
            lcd_update_line(1, "SERVO:180 EM0");
            printf("[Actuator Test] Servo 180 deg (full range)\n");
            break;

        default:
            break;
    }
}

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
    lcd_update_line(0, "Team 49 - MS_02");
    lcd_update_line(1, "Logic Grid Car");
    sleep_ms(1500);

    uint8_t  actuator_stage    = 0;
    uint32_t next_stage_ms     = now_ms();          /* run Stage 0 immediately */
    bool     prev_orb_active   = cap_touch_is_active(CAP_TOUCH_PIN); /* no false alarm at boot */
    bool     prev_reset        = false;
    bool     buzzer_warning_on = false;
    uint32_t buzzer_off_ms     = 0;

    while (true) {
        uint32_t t = now_ms();

        /* ====================================================================
         * PART 1: READ ALL SENSORS THROUGH THEIR HAL DRIVERS
         * ==================================================================== */
        bool orb_active    = cap_touch_is_active(CAP_TOUCH_PIN);
        bool limit_hit     = limit_switch_is_triggered(LIMIT_SWITCH_PIN);
        bool reset_pressed = button_is_pressed(RESET_BUTTON_PIN);

        /* ====================================================================
         * PART 2: VERIFY SENSORS VIA OPTION A (LEDs + BUZZER) & OPTION B (LCD)
         * ==================================================================== */

        /* Orb: hand removed -> 3-second buzzer warning; hand placed -> silence */
        if (prev_orb_active && !orb_active) {
            buzzer_on(BUZZER_PIN);
            buzzer_warning_on = true;
            buzzer_off_ms = t + BUZZER_WARNING_MS;
        } else if (orb_active && buzzer_warning_on) {
            buzzer_off(BUZZER_PIN);
            buzzer_warning_on = false;
        }
        prev_orb_active = orb_active;

        if (buzzer_warning_on && (int32_t)(t - buzzer_off_ms) >= 0) {
            buzzer_off(BUZZER_PIN);
            buzzer_warning_on = false;
        }

        /* RGB status: BLUE (limit switch) > GREEN (orb touched) > RED (orb released) */
        if (limit_hit) {
            rgb_led_set_color(RGB_COLOR_BLUE);
        } else if (orb_active) {
            rgb_led_set_color(RGB_COLOR_GREEN);
        } else {
            rgb_led_set_color(RGB_COLOR_RED);
        }

        /* Option B: live sensory data on LCD Row 0 */
        char sensor_line[17];
        snprintf(sensor_line, sizeof(sensor_line), "O:%s L:%s R:%s",
                 orb_active    ? "ON " : "OFF",
                 limit_hit     ? "HIT" : "CLR",
                 reset_pressed ? "1"   : "0");
        lcd_update_line(0, sensor_line);

        /* ====================================================================
         * PART 3: RESET BUTTON -> project-style reset of all actuators
         * ==================================================================== */
        if (reset_pressed && !prev_reset) {
            car_stop();
            electromagnet_hold(ELECTROMAGNET_RELAY_PIN);
            servo_set_angle(SERVO_PIN, 0);
            lcd_update_line(1, "RESET: EM1 SRV0");
            printf("[Reset] Motors STOP, Electromagnet HOLD, Servo 0 deg\n");
            actuator_stage = 0;
            next_stage_ms  = t + STAGE_PERIOD_MS; /* show the reset message first */
        }
        prev_reset = reset_pressed;

        /* ====================================================================
         * PART 4: DUMMY-CONTROL & VARY ACTUATOR PERFORMANCE (every 2.5 s)
         * ==================================================================== */
        if ((int32_t)(t - next_stage_ms) >= 0) {
            run_actuator_stage(actuator_stage);
            actuator_stage = (uint8_t)((actuator_stage + 1u) % NUM_ACTUATOR_STAGES);
            next_stage_ms = t + STAGE_PERIOD_MS;
        }

        sleep_ms(LOOP_PERIOD_MS);
    }
}
