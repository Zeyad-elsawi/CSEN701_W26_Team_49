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
 *      - Reads Capacitive Touch Orb (GP15), Maze End Limit Switch (GP16),
 *        and Reset Pushbutton (GP28).
 *      - Option A (LED Sync): RGB LED (GP7/GP8/GP9) follows the sensors
 *        (GREEN = Orb touched, RED = Orb released, BLUE = Limit Switch pressed).
 *        Releasing the Orb also sounds the 2 kHz PWM buzzer (GP6) for 3 seconds.
 *      - Option B (LCD Display): I2C 16x2 LCD (GP0 SDA, GP1 SCL, addr 0x27)
 *        Row 0 shows live sensor readings ("O:ON  L:CLR R:0").
 *   2. INTERACTIVE SENSOR EVENTS:
 *      - Reset Button (GP28) -> Motors STOP, Servo (GP17) returns to 0 deg,
 *                               short 80 ms beep, test sequence restarts at
 *                               Stage 0. Does NOT touch the solenoid.
 *      - Limit Switch (GP16) -> Motors STOP, Solenoid Relay (GP21) energizes
 *                               (OPENS) while the switch is held and releases
 *                               when the switch is released; Servo (GP17)
 *                               rotates to 90 deg for 2 seconds then
 *                               automatically returns to 0 deg ("WIN!").
 *                               The actuator test pauses while held.
 *   3. ACTUATOR VERIFICATION (Dummy-Control Performance Variation):
 *      While the Capacitive Touch Orb (GP15) is held and the Limit Switch is
 *      clear, the next actuator stage runs every 2.5 s (Row 1 of LCD shows it).
 *      SERVO RULE: The servo rotates to 90 deg ONLY when the Limit Switch is
 *      pressed, automatically returns to 0 deg after 2 seconds (SERVO_REWARD_MS),
 *      and also returns to 0 deg immediately if Reset is pressed. Stages never
 *      move the servo.
 *      SOLENOID RULE: Completely independent of the touch sensor and actuator
 *      stages. It OPENS (energizes) only while the limit switch is held, and is
 *      RELEASED (de-energized) the rest of the time, including right after boot.
 *          Stage 0: Motors Forward 100% (speed 255)
 *          Stage 1: Motors Stop (pre-reverse pause)
 *          Stage 2: Motors Backward 50% (speed 128)
 *          Stage 3: Motors Stop (pre-turn pause)
 *          Stage 4: Car Pivot Left 50% (speed 128)
 *          Stage 5: Motors Stop (pre-turn pause)
 *          Stage 6: Car Pivot Right 50% (speed 128)
 *          Stage 7: Motors Stop, 100 ms beep (end of cycle)
 *
 * All timing is based on the real clock (to_ms_since_boot), so slow LCD
 * writes cannot stretch the 3-second buzzer warning, 2-second servo window,
 * or the 2.5-second stage period.
 * ============================================================================
 */

/* Set to 1 to ONLY test the solenoid relay on GP21 (click every 3 s). Set back to 0 afterwards. */
#define SOLENOID_TEST_ONLY    0

/* Set to 1 to ONLY test each wheel individually (helps isolate a dead/reversed
 * motor channel). Set back to 0 afterwards. */
#define MOTOR_TEST_ONLY        0

#define LOOP_PERIOD_MS        50u
#define STAGE_PERIOD_MS       2500u
#define BUZZER_WARNING_MS     3000u
#define SERVO_REWARD_MS       2000u
#define NUM_ACTUATOR_STAGES   8u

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

static void run_actuator_stage(uint8_t stage, bool buzzer_warning_on)
{
    switch (stage) {
        case 0:
            /* Motors Forward at Full Speed (255). Solenoid is independent (limit-switch only). */
            car_move_forward(MOTOR_SPEED_MAX);
            lcd_update_line(1, "MOT:FWD 100%");
            printf("[Actuator Test] Motors Forward 255 (100%%)\n");
            break;

        case 1:
            /* Stop before reversing (Tutorial 4 requirement) */
            car_stop();
            lcd_update_line(1, "STOP (pre-REV)");
            printf("[Actuator Test] Motors STOP\n");
            break;

        case 2:
            car_move_backward(128);
            lcd_update_line(1, "MOT:REV 50%");
            printf("[Actuator Test] Motors Reverse 128 (50%%)\n");
            break;

        case 3:
            /* Stop before pivoting */
            car_stop();
            lcd_update_line(1, "STOP (pre-TURN)");
            printf("[Actuator Test] Motors STOP\n");
            break;

        case 4:
            car_turn_left(128);
            lcd_update_line(1, "CAR:TURN LEFT");
            printf("[Actuator Test] Car Turn Left (128 = 50%%)\n");
            break;

        case 5:
            /* Stop before turning right */
            car_stop();
            lcd_update_line(1, "STOP (pre-TURN)");
            printf("[Actuator Test] Motors STOP\n");
            break;

        case 6:
            car_turn_right(128);
            lcd_update_line(1, "CAR:TURN RIGHT");
            printf("[Actuator Test] Car Turn Right (128 = 50%%)\n");
            break;

        case 7:
            /* Final stop of the cycle. Solenoid/servo are untouched here (limit-switch only). */
            car_stop();
            if (!buzzer_warning_on) {
                buzzer_beep_ms(BUZZER_PIN, 100);
            }
            lcd_update_line(1, "STOP (end cycle)");
            printf("[Actuator Test] Motors STOP (end of cycle)\n");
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

#if SOLENOID_TEST_ONLY
    while (true) {
        electromagnet_hold(ELECTROMAGNET_RELAY_PIN);
        lcd_print_line(0, "SOLENOID TEST");
        lcd_print_line(1, "ENERGIZED (2s)");
        printf("[Solenoid Test] ENERGIZED\n");
        sleep_ms(2000);
        electromagnet_release(ELECTROMAGNET_RELAY_PIN);
        lcd_print_line(1, "RELEASED (3s)");
        printf("[Solenoid Test] RELEASED\n");
        sleep_ms(3000);
    }
#endif

#if MOTOR_TEST_ONLY
    /* Elevate the wheels off the table before running this! */
    lcd_print_line(0, "MOTOR TEST");
    while (true) {
        lcd_print_line(1, "LEFT FWD (2s)");
        printf("[Motor Test] LEFT wheel FORWARD only (right held at 0)\n");
        motor_left_control(MOTOR_SPEED_MAX, true);
        motor_right_control(0, true);
        sleep_ms(2000);
        car_stop(); sleep_ms(500);

        lcd_print_line(1, "LEFT REV (2s)");
        printf("[Motor Test] LEFT wheel REVERSE only (right held at 0)\n");
        motor_left_control(MOTOR_SPEED_MAX, false);
        motor_right_control(0, true);
        sleep_ms(2000);
        car_stop(); sleep_ms(500);

        lcd_print_line(1, "RIGHT FWD (2s)");
        printf("[Motor Test] RIGHT wheel FORWARD only (left held at 0)\n");
        motor_left_control(0, true);
        motor_right_control(MOTOR_SPEED_MAX, true);
        sleep_ms(2000);
        car_stop(); sleep_ms(500);

        lcd_print_line(1, "RIGHT REV (2s)");
        printf("[Motor Test] RIGHT wheel REVERSE only (left held at 0)\n");
        motor_left_control(0, true);
        motor_right_control(MOTOR_SPEED_MAX, false);
        sleep_ms(2000);
        car_stop(); sleep_ms(500);
    }
#endif

    /* Welcome Banner & All-Connected Hardware Self-Test on Boot */
    lcd_print_line(0, "Team 49 - MS_02");
    lcd_print_line(1, "1.TEST LED 7,8,9");
    rgb_led_set_color(RGB_COLOR_RED);   /* GP7 ON */
    sleep_ms(500);
    rgb_led_set_color(RGB_COLOR_GREEN); /* GP8 ON */
    sleep_ms(500);
    rgb_led_set_color(RGB_COLOR_BLUE);  /* GP9 ON */
    sleep_ms(500);
    rgb_led_set_color(RGB_COLOR_WHITE); /* GP7 + GP8 + GP9 ALL ON */
    sleep_ms(500);

    lcd_print_line(1, "2.TEST BUZZ GP6");
    buzzer_beep_ms(BUZZER_PIN, 150);
    sleep_ms(100);
    buzzer_beep_ms(BUZZER_PIN, 150);
    sleep_ms(300);

    /* Quick 1-second motor self-test on boot so you see H-bridge work immediately */
    lcd_print_line(1, "3.TEST MOT GP2-5");
    car_move_forward(MOTOR_SPEED_MAX);
    sleep_ms(600);
    car_stop();

    uint8_t  actuator_stage    = 0;
    uint32_t next_stage_ms     = now_ms();
    uint32_t last_lcd_init_ms  = now_ms();
    uint32_t last_diag_ms      = now_ms();
    bool     buzzer_warning_on = false;
    uint32_t buzzer_off_ms     = 0;
    bool     servo_reward_on   = false;
    uint32_t servo_return_ms   = 0;

    /* Initialize previous sensor states from actual hardware so nothing false-triggers at boot */
    bool prev_orb_active    = cap_touch_is_active(CAP_TOUCH_PIN);
    bool prev_limit_hit     = limit_switch_is_triggered(LIMIT_SWITCH_PIN);
    bool prev_reset_pressed = button_is_pressed(RESET_BUTTON_PIN);

    while (true) {
        uint32_t t = now_ms();

        /*
         * If the user turned on the external 5V switch AFTER the Pico booted,
         * re-initialize the I2C LCD every 5 seconds so it wakes up automatically!
         */
        if ((int32_t)(t - last_lcd_init_ms) >= 5000) {
            lcd_init();
            last_lcd_init_ms = t;
        }

        /* ====================================================================
         * PART 1: READ ALL SENSORS THROUGH THEIR HAL DRIVERS
         * ==================================================================== */
        bool orb_active    = cap_touch_is_active(CAP_TOUCH_PIN);
        bool limit_hit     = limit_switch_is_triggered(LIMIT_SWITCH_PIN);
        bool reset_pressed = button_is_pressed(RESET_BUTTON_PIN);

        /* Raw diagnostic heartbeat every 1s: proves the firmware is alive and
         * shows the RAW pin levels so wiring problems are visible even if the
         * LCD/buzzer/motor never visibly react. */
        if ((int32_t)(t - last_diag_ms) >= 1000) {
            last_diag_ms = t;
            printf("[DIAG] t=%lums GP%d(touch)=%d GP%d(limit)=%d GP%d(reset)=%d "
                   "orb_active=%d limit_hit=%d reset_pressed=%d\n",
                   (unsigned long)t,
                   CAP_TOUCH_PIN, gpio_get(CAP_TOUCH_PIN),
                   LIMIT_SWITCH_PIN, gpio_get(LIMIT_SWITCH_PIN),
                   RESET_BUTTON_PIN, gpio_get(RESET_BUTTON_PIN),
                   orb_active, limit_hit, reset_pressed);
        }

        /* ====================================================================
         * PART 2: BIO-AUTHENTICATION GATING (Touch Sensor GP15 Controls All!)
         * ==================================================================== */
        if (!prev_orb_active && orb_active) {
            /* Hand just placed on Touch Sensor (GP15) */
            buzzer_off(BUZZER_PIN);
            buzzer_warning_on = false;
            buzzer_beep_ms(BUZZER_PIN, 60); /* Short confirmation chirp */
            next_stage_ms = t;              /* Start motor stage immediately */
            printf("[Sensor Event] Orb TOUCHED -> Green LED (GP8) + Motors ENABLED!\n");
        } else if (prev_orb_active && !orb_active) {
            /* Hand just removed from Touch Sensor (GP15) -> Stop Motors, Red LED, 3s Buzzer */
            car_stop();
            buzzer_on(BUZZER_PIN);
            buzzer_warning_on = true;
            buzzer_off_ms = t + BUZZER_WARNING_MS;
            lcd_print_line(1, "ORB OFF->STOPPED");
            printf("[Sensor Event] Orb RELEASED -> Motors STOP + Red LED (GP7) + 3s Buzzer (GP6)!\n");
        }
        prev_orb_active = orb_active;

        if (buzzer_warning_on && (int32_t)(t - buzzer_off_ms) >= 0) {
            buzzer_off(BUZZER_PIN);
            buzzer_warning_on = false;
        }

        /* RGB status: BLUE (limit switch) > GREEN (orb touched GP8) > RED (orb released GP7) */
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
        lcd_print_line(0, sensor_line);

        /* ====================================================================
         * PART 3: INTERACTIVE SENSOR EVENTS (Reset Button & Limit Switch)
         * ==================================================================== */
        if (reset_pressed && !prev_reset_pressed) {
            /* Reset does NOT touch the solenoid; it only ever follows the limit switch. */
            car_stop();
            servo_set_angle(SERVO_PIN, 0);
            servo_reward_on = false;
            if (!buzzer_warning_on) {
                buzzer_beep_ms(BUZZER_PIN, 80);
            }
            lcd_print_line(1, "RESET -> START!");
            actuator_stage = 0;
            next_stage_ms  = t + STAGE_PERIOD_MS;
        }
        prev_reset_pressed = reset_pressed;

        if (limit_hit && !prev_limit_hit) {
            /* Limit switch clicked: stop motors, OPEN solenoid, rotate servo 90 deg for 2s.
             * Solenoid state follows the limit switch ONLY - never the touch sensor. */
            car_stop();
            electromagnet_hold(ELECTROMAGNET_RELAY_PIN); /* energize = OPEN */
            servo_set_angle(SERVO_PIN, 90);
            servo_reward_on = true;
            servo_return_ms = t + SERVO_REWARD_MS;
            lcd_print_line(1, "WIN! SOL1 SRV:90");
            printf("[Sensor Event] Limit Switch HIT -> Motors STOP, Solenoid OPEN, Servo 90 deg for 2s!\n");
        } else if (!limit_hit && prev_limit_hit) {
            /* Limit switch released: de-energize the solenoid again */
            electromagnet_release(ELECTROMAGNET_RELAY_PIN);
            printf("[Sensor Event] Limit Switch RELEASED -> Solenoid back to RELEASED\n");
        }
        prev_limit_hit = limit_hit;

        /* Return servo to 0 deg automatically after 2 seconds (SERVO_REWARD_MS) */
        if (servo_reward_on && (int32_t)(t - servo_return_ms) >= 0) {
            servo_set_angle(SERVO_PIN, 0);
            servo_reward_on = false;
            if (limit_hit) {
                lcd_print_line(1, "WIN! SOL1 SRV:0");
            }
            printf("[Servo Event] 2s elapsed -> Servo returned to 0 deg\n");
        }

        /* ====================================================================
         * PART 4: ACTUATOR DUMMY-CONTROL (Runs while Touch Sensor GP15 is held!)
         * ==================================================================== */
        if (orb_active && !limit_hit && (int32_t)(t - next_stage_ms) >= 0) {
            run_actuator_stage(actuator_stage, buzzer_warning_on);
            actuator_stage = (uint8_t)((actuator_stage + 1u) % NUM_ACTUATOR_STAGES);
            next_stage_ms = t + STAGE_PERIOD_MS;
        } else if (!orb_active && !limit_hit) {
            car_stop();
            lcd_print_line(1, "TOUCH GP15->MOVE");
        }

        sleep_ms(LOOP_PERIOD_MS);
    }
}
