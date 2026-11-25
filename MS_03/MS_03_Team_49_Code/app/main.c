#include <stdio.h>
#include <stdbool.h>

#include "pico/stdlib.h"
#include "pico/cyw43_arch.h"

#include "config.h"
#include "sm_types.h"
#include "protocol.h"

/* Reused HAL Drivers from MS_02 (located in drivers/) */
#include "button_driver.h"
#include "buzzer_driver.h"
#include "cap_touch_sensor.h"
#include "electromagnet_driver.h"
#include "lcd_driver.h"
#include "limit_switch.h"
#include "motor_driver.h"
#include "rgb_led_driver.h"
#include "servo_driver.h"

/*
 * ============================================================================
 * MS_03_Team_49 — LOGIC GRID CAR BASE ENTRY POINT (SCAFFOLD ONLY)
 * ============================================================================
 * TODO (Next implementation phases — see MS_03/context.md):
 *   1. Create FreeRTOS queues, mutexes (LCD/I2C, USB stdio), and event groups.
 *   2. Spawn tasks from tasks/:
 *        - motor_task, sensor_task, comm_task, supervisor_task,
 *          feedback_task, display_task
 *      NOTE: When FreeRTOS is enabled, move cyw43_arch_init() inside a task
 *      after vTaskStartScheduler() starts (per pico-examples/hello_freertos).
 *   3. Call vTaskStartScheduler().
 * ============================================================================
 */

int main(void)
{
    stdio_init_all();

    if (cyw43_arch_init() == 0) {
        cyw43_arch_gpio_put(CYW43_WL_GPIO_LED_PIN, true);
    }

    /* Initialize HAL drivers */
    cap_touch_init(CAP_TOUCH_PIN);
    limit_switch_init(LIMIT_SWITCH_PIN);
    button_init(RESET_BUTTON_PIN);
    lcd_init();
    rgb_led_init();
    buzzer_init(BUZZER_PIN);
    motor_init();
    electromagnet_init(ELECTROMAGNET_RELAY_PIN);
    servo_init(SERVO_PIN);

    lcd_print_line(0, "Team 49 - MS_03");
    lcd_print_line(1, "Base Ready");
    printf("# [MS_03] Base scaffold initialized. FreeRTOS tasks not yet implemented.\n");

    while (true) {
        sleep_ms(1000);
    }
}
