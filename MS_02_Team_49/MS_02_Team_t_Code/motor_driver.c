#include "motor_driver.h"
#include "hardware/pwm.h"
#include "hardware/clocks.h"

/* Internal driver state to detect direction reversals (Tutorial 4 Slide 29) */
static bool left_dir_forward  = true;
static bool right_dir_forward = true;

static void init_pwm_pin(uint pwm_pin, float freq_hz)
{
    gpio_set_function(pwm_pin, GPIO_FUNC_PWM);
    uint slice = pwm_gpio_to_slice_num(pwm_pin);

    /*
     * Tutorial 4 Formula: f_PWM = f_sys / (DIV * (TOP + 1))
     * Compute DIV dynamically from system clock for target freq_hz and TOP = 255.
     */
    float div = (float)clock_get_hz(clk_sys) / (freq_hz * (float)(MOTOR_SPEED_MAX + 1u));

    pwm_set_wrap(slice, MOTOR_SPEED_MAX);
    pwm_set_clkdiv(slice, div);
    pwm_set_gpio_level(pwm_pin, 0);
    pwm_set_enabled(slice, true);
}

void motor_init(void)
{
    /*
     * Configure IN1..IN4 (GP2, GP3, GP4, GP5) as 1 kHz PWM channels (Slices 1 & 2).
     * Why? Because when only IN1..IN4 are wired to the Pico (with ENA/ENB jumpers ON),
     * driving the active direction pin with PWM varies motor speed directly on GP2..GP5!
     * Also configure ENA/ENB (GP10, GP11) at 20 kHz PWM in case ENA/ENB are wired too.
     */
    init_pwm_pin(MOTOR_LEFT_DIR_PIN1,  1000.0f);
    init_pwm_pin(MOTOR_LEFT_DIR_PIN2,  1000.0f);
    init_pwm_pin(MOTOR_RIGHT_DIR_PIN1, 1000.0f);
    init_pwm_pin(MOTOR_RIGHT_DIR_PIN2, 1000.0f);

    init_pwm_pin(MOTOR_LEFT_PWM_PIN,   20000.0f);
    init_pwm_pin(MOTOR_RIGHT_PWM_PIN,  20000.0f);

    car_stop();
}

void motor_left_control(uint16_t speed, bool forward)
{
    if (speed == 0) {
        pwm_set_gpio_level(MOTOR_LEFT_PWM_PIN,  0);
        pwm_set_gpio_level(MOTOR_LEFT_DIR_PIN1, 0);
        pwm_set_gpio_level(MOTOR_LEFT_DIR_PIN2, 0);
        return;
    }

    if (speed > MOTOR_SPEED_MAX) {
        speed = MOTOR_SPEED_MAX;
    }

    if (forward != left_dir_forward) {
        /* Tutorial 4: PWM off for 1 ms before the H-bridge flips direction */
        pwm_set_gpio_level(MOTOR_LEFT_PWM_PIN,  0);
        pwm_set_gpio_level(MOTOR_LEFT_DIR_PIN1, 0);
        pwm_set_gpio_level(MOTOR_LEFT_DIR_PIN2, 0);
        sleep_ms(1);
        left_dir_forward = forward;
    }

    /* Drive active direction pin with PWM speed and opposite pin at 0 */
    pwm_set_gpio_level(MOTOR_LEFT_DIR_PIN1, forward ? speed : 0);
    pwm_set_gpio_level(MOTOR_LEFT_DIR_PIN2, forward ? 0 : speed);
    pwm_set_gpio_level(MOTOR_LEFT_PWM_PIN,  speed);
}

void motor_right_control(uint16_t speed, bool forward)
{
    if (speed == 0) {
        pwm_set_gpio_level(MOTOR_RIGHT_PWM_PIN,  0);
        pwm_set_gpio_level(MOTOR_RIGHT_DIR_PIN1, 0);
        pwm_set_gpio_level(MOTOR_RIGHT_DIR_PIN2, 0);
        return;
    }

    if (speed > MOTOR_SPEED_MAX) {
        speed = MOTOR_SPEED_MAX;
    }

    if (forward != right_dir_forward) {
        /* Tutorial 4: PWM off for 1 ms before the H-bridge flips direction */
        pwm_set_gpio_level(MOTOR_RIGHT_PWM_PIN,  0);
        pwm_set_gpio_level(MOTOR_RIGHT_DIR_PIN1, 0);
        pwm_set_gpio_level(MOTOR_RIGHT_DIR_PIN2, 0);
        sleep_ms(1);
        right_dir_forward = forward;
    }

    /* Drive active direction pin with PWM speed and opposite pin at 0 */
    pwm_set_gpio_level(MOTOR_RIGHT_DIR_PIN1, forward ? speed : 0);
    pwm_set_gpio_level(MOTOR_RIGHT_DIR_PIN2, forward ? 0 : speed);
    pwm_set_gpio_level(MOTOR_RIGHT_PWM_PIN,  speed);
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
    pwm_set_gpio_level(MOTOR_LEFT_PWM_PIN,   0);
    pwm_set_gpio_level(MOTOR_RIGHT_PWM_PIN,  0);
    pwm_set_gpio_level(MOTOR_LEFT_DIR_PIN1,  0);
    pwm_set_gpio_level(MOTOR_LEFT_DIR_PIN2,  0);
    pwm_set_gpio_level(MOTOR_RIGHT_DIR_PIN1, 0);
    pwm_set_gpio_level(MOTOR_RIGHT_DIR_PIN2, 0);
}

