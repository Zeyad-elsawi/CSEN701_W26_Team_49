#include "motor_driver.h"
#include "hardware/pwm.h"
#include "hardware/clocks.h"

/* Internal driver state to detect direction reversals (Tutorial 4 Slide 29) */
static bool left_dir_forward  = true;
static bool right_dir_forward = true;

static void init_pwm_pin_20khz(uint pwm_pin)
{
    gpio_set_function(pwm_pin, GPIO_FUNC_PWM);
    uint slice = pwm_gpio_to_slice_num(pwm_pin);

    /*
     * Tutorial 4 Formula: f_PWM = f_sys / (DIV * (TOP + 1))
     * For TOP = 255 (256 steps) and target f_PWM = 20,000 Hz:
     *   At f_sys = 125 MHz -> DIV = 125,000,000 / (20,000 * 256) = 24.414f
     *   At f_sys = 150 MHz (Pico 2 W) -> computed dynamically via clock_get_hz(clk_sys)
     */
    float div = (float)clock_get_hz(clk_sys) / (20000.0f * (float)(MOTOR_SPEED_MAX + 1u));

    pwm_set_wrap(slice, MOTOR_SPEED_MAX);
    pwm_set_clkdiv(slice, div);
    pwm_set_gpio_level(pwm_pin, 0);
    pwm_set_enabled(slice, true);
}

void motor_init(void)
{
    /* Left Motor Direction Pins */
    gpio_init(MOTOR_LEFT_DIR_PIN1);
    gpio_set_dir(MOTOR_LEFT_DIR_PIN1, GPIO_OUT);
    gpio_init(MOTOR_LEFT_DIR_PIN2);
    gpio_set_dir(MOTOR_LEFT_DIR_PIN2, GPIO_OUT);

    /* Right Motor Direction Pins */
    gpio_init(MOTOR_RIGHT_DIR_PIN1);
    gpio_set_dir(MOTOR_RIGHT_DIR_PIN1, GPIO_OUT);
    gpio_init(MOTOR_RIGHT_DIR_PIN2);
    gpio_set_dir(MOTOR_RIGHT_DIR_PIN2, GPIO_OUT);

    /* Initialize 20 kHz PWM on both ENA (GP8) and ENB (GP9) */
    init_pwm_pin_20khz(MOTOR_LEFT_PWM_PIN);
    init_pwm_pin_20khz(MOTOR_RIGHT_PWM_PIN);

    car_stop();
}

void motor_left_control(uint16_t speed, bool forward)
{
    if (speed == 0) {
        pwm_set_gpio_level(MOTOR_LEFT_PWM_PIN, 0);
        gpio_put(MOTOR_LEFT_DIR_PIN1, false);
        gpio_put(MOTOR_LEFT_DIR_PIN2, false);
        return;
    }

    if (speed > MOTOR_SPEED_MAX) {
        speed = MOTOR_SPEED_MAX;
    }

    if (forward != left_dir_forward) {
        /* Tutorial 4: PWM off for 1 ms before the H-bridge flips direction */
        pwm_set_gpio_level(MOTOR_LEFT_PWM_PIN, 0);
        gpio_put(MOTOR_LEFT_DIR_PIN1, false);
        gpio_put(MOTOR_LEFT_DIR_PIN2, false);
        sleep_ms(1);
        left_dir_forward = forward;
    }

    gpio_put(MOTOR_LEFT_DIR_PIN1,  forward);
    gpio_put(MOTOR_LEFT_DIR_PIN2, !forward);
    pwm_set_gpio_level(MOTOR_LEFT_PWM_PIN, speed);
}

void motor_right_control(uint16_t speed, bool forward)
{
    if (speed == 0) {
        pwm_set_gpio_level(MOTOR_RIGHT_PWM_PIN, 0);
        gpio_put(MOTOR_RIGHT_DIR_PIN1, false);
        gpio_put(MOTOR_RIGHT_DIR_PIN2, false);
        return;
    }

    if (speed > MOTOR_SPEED_MAX) {
        speed = MOTOR_SPEED_MAX;
    }

    if (forward != right_dir_forward) {
        /* Tutorial 4: PWM off for 1 ms before the H-bridge flips direction */
        pwm_set_gpio_level(MOTOR_RIGHT_PWM_PIN, 0);
        gpio_put(MOTOR_RIGHT_DIR_PIN1, false);
        gpio_put(MOTOR_RIGHT_DIR_PIN2, false);
        sleep_ms(1);
        right_dir_forward = forward;
    }

    gpio_put(MOTOR_RIGHT_DIR_PIN1,  forward);
    gpio_put(MOTOR_RIGHT_DIR_PIN2, !forward);
    pwm_set_gpio_level(MOTOR_RIGHT_PWM_PIN, speed);
}

void motor_control(uint16_t speed, bool forward)
{
    motor_left_control(speed, forward);
    motor_right_control(speed, forward);
}

void car_move_forward(uint16_t speed)
{
    motor_left_control(speed, true);
    motor_right_control(speed, true);
}

void car_move_backward(uint16_t speed)
{
    motor_left_control(speed, false);
    motor_right_control(speed, false);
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
    pwm_set_gpio_level(MOTOR_LEFT_PWM_PIN, 0);
    pwm_set_gpio_level(MOTOR_RIGHT_PWM_PIN, 0);
    gpio_put(MOTOR_LEFT_DIR_PIN1, false);
    gpio_put(MOTOR_LEFT_DIR_PIN2, false);
    gpio_put(MOTOR_RIGHT_DIR_PIN1, false);
    gpio_put(MOTOR_RIGHT_DIR_PIN2, false);
}

