#include "motor_driver.h"
#include "config.h"
#include "hardware/pwm.h"
#include "hardware/clocks.h"

#ifndef DRIVE_LEFT_PWM
#define DRIVE_LEFT_PWM   MOTOR_SPEED_MAX
#endif
#ifndef DRIVE_RIGHT_PWM
#define DRIVE_RIGHT_PWM  MOTOR_SPEED_MAX
#endif
#ifndef DRIVE_SPEED_PWM
#define DRIVE_SPEED_PWM  MOTOR_SPEED_MAX
#endif

#ifdef USE_FREERTOS
#include <FreeRTOS.h>
#include <task.h>
#endif

/*
 * PWM frequencies with TOP = 255 (256 steps):
 *   - Direction pins (GP2..GP5): 2500 Hz -> DIV = 234.375 @ 150 MHz (195.3 @ 125 MHz)
 *     Valid range on RP2040/RP2350 is [1.0, 255.9375]; 1000 Hz overflowed DIV (585.9)!
 *   - Enable pins (GP10/GP11):  20000 Hz -> DIV =  29.297 @ 150 MHz ( 24.4 @ 125 MHz)
 */
#define MOTOR_DIR_PWM_FREQ_HZ  2500.0f
#define MOTOR_EN_PWM_FREQ_HZ  20000.0f
#define PWM_CLKDIV_MIN            1.0f
#define PWM_CLKDIV_MAX          255.9375f

/* Internal driver state to detect direction reversals (Tutorial 4 Slide 29) */
static bool left_dir_forward  = true;
static bool right_dir_forward = true;
static volatile uint16_t s_left_trim_pwm  = DRIVE_LEFT_PWM;
static volatile uint16_t s_right_trim_pwm = DRIVE_RIGHT_PWM;

void motor_set_trim(uint16_t left_pwm, uint16_t right_pwm)
{
    s_left_trim_pwm  = (left_pwm  > MOTOR_SPEED_MAX) ? MOTOR_SPEED_MAX : left_pwm;
    s_right_trim_pwm = (right_pwm > MOTOR_SPEED_MAX) ? MOTOR_SPEED_MAX : right_pwm;
}

void motor_get_trim(uint16_t *left_pwm, uint16_t *right_pwm)
{
    if (left_pwm != NULL) {
        *left_pwm = s_left_trim_pwm;
    }
    if (right_pwm != NULL) {
        *right_pwm = s_right_trim_pwm;
    }
}

static uint16_t scale_trim_speed(uint16_t speed, uint16_t trim_pwm)
{
    if (speed == 0u || trim_pwm == 0u) {
        return 0u;
    }
    uint32_t base = (DRIVE_SPEED_PWM > 0u) ? DRIVE_SPEED_PWM : MOTOR_SPEED_MAX;
    uint32_t scaled = ((uint32_t)speed * (uint32_t)trim_pwm + (base / 2u)) / base;
    if (scaled > MOTOR_SPEED_MAX) {
        scaled = MOTOR_SPEED_MAX;
    }
    return (uint16_t)scaled;
}

static void motor_delay_ms(uint32_t ms)
{
#ifdef USE_FREERTOS
    if (xTaskGetSchedulerState() == taskSCHEDULER_RUNNING) {
        vTaskDelay(pdMS_TO_TICKS(ms));
        return;
    }
#endif
    sleep_ms(ms);
}

static uint16_t speed_to_pwm_level(uint16_t speed)
{
    if (speed == 0u) {
        return 0u;
    }
    /* Tutorial 4 Slide 16: with TOP = 255, true 100% duty requires CC = TOP + 1 = 256 */
    if (speed >= MOTOR_SPEED_MAX) {
        return (uint16_t)(MOTOR_SPEED_MAX + 1u);
    }
    return speed;
}

static void init_pwm_pin(uint pwm_pin, float freq_hz)
{
    gpio_set_function(pwm_pin, GPIO_FUNC_PWM);
    uint slice = pwm_gpio_to_slice_num(pwm_pin);

    /*
     * Tutorial 4 Formula: f_PWM = f_sys / (DIV * (TOP + 1))
     * Compute DIV dynamically and clamp to the hardware register limits.
     */
    float div = (float)clock_get_hz(clk_sys) / (freq_hz * (float)(MOTOR_SPEED_MAX + 1u));
    if (div < PWM_CLKDIV_MIN) {
        div = PWM_CLKDIV_MIN;
    } else if (div > PWM_CLKDIV_MAX) {
        div = PWM_CLKDIV_MAX;
    }

    pwm_set_enabled(slice, false);
    pwm_set_wrap(slice, MOTOR_SPEED_MAX);
    pwm_set_clkdiv(slice, div);
    pwm_set_gpio_level(pwm_pin, 0);
    pwm_set_enabled(slice, true);
}

void motor_init(void)
{
    /*
     * Configure IN1..IN4 (GP2, GP3, GP4, GP5) as 2.5 kHz PWM channels (Slices 1 & 2)
     * so speed control works directly when ENA/ENB jumpers are left on the L298N.
     * Also configure ENA/ENB (GP10, GP11) at 20 kHz PWM (Slice 5) if wired.
     */
    init_pwm_pin(MOTOR_LEFT_DIR_PIN1,  MOTOR_DIR_PWM_FREQ_HZ);
    init_pwm_pin(MOTOR_LEFT_DIR_PIN2,  MOTOR_DIR_PWM_FREQ_HZ);
    init_pwm_pin(MOTOR_RIGHT_DIR_PIN1, MOTOR_DIR_PWM_FREQ_HZ);
    init_pwm_pin(MOTOR_RIGHT_DIR_PIN2, MOTOR_DIR_PWM_FREQ_HZ);

    init_pwm_pin(MOTOR_LEFT_PWM_PIN,   MOTOR_EN_PWM_FREQ_HZ);
    init_pwm_pin(MOTOR_RIGHT_PWM_PIN,  MOTOR_EN_PWM_FREQ_HZ);

    left_dir_forward  = true;
    right_dir_forward = true;
    car_stop();
}

void motor_left_control(uint16_t speed, bool forward)
{
    if (speed == 0u) {
        pwm_set_gpio_level(MOTOR_LEFT_PWM_PIN,  0);
        pwm_set_gpio_level(MOTOR_LEFT_DIR_PIN1, 0);
        pwm_set_gpio_level(MOTOR_LEFT_DIR_PIN2, 0);
        return;
    }

    uint16_t level = speed_to_pwm_level(speed);

    if (forward != left_dir_forward) {
        /* Tutorial 4: PWM off for 1 ms before the H-bridge flips direction */
        pwm_set_gpio_level(MOTOR_LEFT_PWM_PIN,  0);
        pwm_set_gpio_level(MOTOR_LEFT_DIR_PIN1, 0);
        pwm_set_gpio_level(MOTOR_LEFT_DIR_PIN2, 0);
        motor_delay_ms(1u);
        left_dir_forward = forward;
    }

    /* Polarity inverted to match physical chassis motor wiring (FWD/BACK & LEFT/RIGHT).
     * Drive ENA at 100% DC so speed is controlled linearly by DIR_PIN PWM (no duty squaring). */
    pwm_set_gpio_level(MOTOR_LEFT_DIR_PIN1, forward ? 0 : level);
    pwm_set_gpio_level(MOTOR_LEFT_DIR_PIN2, forward ? level : 0);
    pwm_set_gpio_level(MOTOR_LEFT_PWM_PIN,  (uint16_t)(MOTOR_SPEED_MAX + 1u));
}

void motor_right_control(uint16_t speed, bool forward)
{
    if (speed == 0u) {
        pwm_set_gpio_level(MOTOR_RIGHT_PWM_PIN,  0);
        pwm_set_gpio_level(MOTOR_RIGHT_DIR_PIN1, 0);
        pwm_set_gpio_level(MOTOR_RIGHT_DIR_PIN2, 0);
        return;
    }

    uint16_t level = speed_to_pwm_level(speed);

    if (forward != right_dir_forward) {
        /* Tutorial 4: PWM off for 1 ms before the H-bridge flips direction */
        pwm_set_gpio_level(MOTOR_RIGHT_PWM_PIN,  0);
        pwm_set_gpio_level(MOTOR_RIGHT_DIR_PIN1, 0);
        pwm_set_gpio_level(MOTOR_RIGHT_DIR_PIN2, 0);
        motor_delay_ms(1u);
        right_dir_forward = forward;
    }

    /* Polarity inverted to match physical chassis motor wiring (FWD/BACK & LEFT/RIGHT).
     * Drive ENB at 100% DC so speed is controlled linearly by DIR_PIN PWM (no duty squaring). */
    pwm_set_gpio_level(MOTOR_RIGHT_DIR_PIN1, forward ? 0 : level);
    pwm_set_gpio_level(MOTOR_RIGHT_DIR_PIN2, forward ? level : 0);
    pwm_set_gpio_level(MOTOR_RIGHT_PWM_PIN,  (uint16_t)(MOTOR_SPEED_MAX + 1u));
}

void motor_control(uint16_t speed, bool forward)
{
    motor_left_control(scale_trim_speed(speed, s_left_trim_pwm), forward);
    motor_right_control(scale_trim_speed(speed, s_right_trim_pwm), forward);
}

void car_drive(int16_t left_speed, int16_t right_speed)
{
    if (left_speed >= 0) {
        motor_left_control((uint16_t)left_speed, true);
    } else {
        motor_left_control((uint16_t)(-left_speed), false);
    }

    if (right_speed >= 0) {
        motor_right_control((uint16_t)right_speed, true);
    } else {
        motor_right_control((uint16_t)(-right_speed), false);
    }
}

void car_move_forward(uint16_t speed)
{
    motor_left_control(scale_trim_speed(speed, s_left_trim_pwm), true);
    motor_right_control(scale_trim_speed(speed, s_right_trim_pwm), true);
}

void car_move_backward(uint16_t speed)
{
    motor_left_control(scale_trim_speed(speed, s_left_trim_pwm), false);
    motor_right_control(scale_trim_speed(speed, s_right_trim_pwm), false);
}

void car_turn_left(uint16_t speed)
{
    /* Differential pivot left: Left wheel backward, Right wheel forward */
    motor_left_control(speed, false);
    motor_right_control(speed, true);
}

void car_turn_right(uint16_t speed)
{
    /* Differential pivot right: Left wheel forward, Right wheel backward */
    motor_left_control(speed, true);
    motor_right_control(speed, false);
}

void car_stop(void)
{
    pwm_set_gpio_level(MOTOR_LEFT_PWM_PIN,   0);
    pwm_set_gpio_level(MOTOR_RIGHT_PWM_PIN,  0);
    pwm_set_gpio_level(MOTOR_LEFT_DIR_PIN1,  0);
    pwm_set_gpio_level(MOTOR_LEFT_DIR_PIN2,  0);
    pwm_set_gpio_level(MOTOR_RIGHT_DIR_PIN1, 0);
    pwm_set_gpio_level(MOTOR_RIGHT_DIR_PIN2, 0);
}
