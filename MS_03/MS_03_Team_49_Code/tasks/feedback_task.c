/*
 * ============================================================================
 * feedback_task.c — FreeRTOS ACTUATOR FEEDBACK TASK (Owner: Member 5)
 * ============================================================================
 * See feedback_task.h for the behaviour. Rules followed (Tutorial 7, A9):
 *   - blocks on its queue (portMAX_DELAY) between commands: 0 % CPU when idle
 *   - sole owner of its four actuators, so they need no mutex
 *   - no sleep_ms() / vTaskDelay(): one command = a few register writes
 * ============================================================================
 */

#include "feedback_task.h"

#include "FreeRTOS.h"
#include "task.h"
#include "queue.h"

#include "rtos_objects.h"
#include "sm_types.h"

#include "rgb_led_driver.h"
#include "buzzer_driver.h"
#include "electromagnet_driver.h"
#include "servo_driver.h"

static void apply_feedback(const feedback_cmd_t *cmd)
{
    /* Reward hardware first, so a "drop the plate" command takes effect even
     * if the LED / buzzer part of the same command is invalid. */
    if (cmd->set_electromagnet) {
        if (cmd->electromagnet_hold) {
            electromagnet_hold(ELECTROMAGNET_RELAY_PIN);
        } else {
            electromagnet_release(ELECTROMAGNET_RELAY_PIN);
        }
    }

    if (cmd->set_servo) {
        servo_set_angle(SERVO_PIN, cmd->servo_angle_deg);   /* driver clamps to 0..180 */
    }

    if (cmd->set_buzzer) {
        if (cmd->buzzer_on) {
            buzzer_on(BUZZER_PIN);
        } else {
            buzzer_off(BUZZER_PIN);
        }
    }

    if (cmd->set_rgb && cmd->rgb_color <= RGB_COLOR_WHITE) {
        rgb_led_set_color(cmd->rgb_color);
    }
}

void feedback_task(void *params)
{
    (void) params;
    feedback_cmd_t cmd;

    for (;;) {
        if (xQueueReceive(xFeedbackQueue, &cmd, portMAX_DELAY) != pdPASS) {
            continue;
        }

        RTOS_JOB_BEGIN();
        apply_feedback(&cmd);
        RTOS_JOB_END(RTOS_TASK_FEEDBACK);
    }
}
