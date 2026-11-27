#ifndef MS03_FEEDBACK_TASK_H
#define MS03_FEEDBACK_TASK_H

/*
 * ============================================================================
 * feedback_task — FreeRTOS ACTUATOR FEEDBACK TASK (Owner: Member 5)
 * ============================================================================
 * Event-driven task (PRIO_FEEDBACK_TASK): blocks on xFeedbackQueue and applies
 * each feedback_cmd_t (app/sm_types.h) sent by supervisor_task.
 *
 * It is the ONLY task that drives these actuators:
 *   - RGB LED        rgb_led_set_color()               (set_rgb)
 *   - buzzer         buzzer_on() / buzzer_off()        (set_buzzer)
 *   - electromagnet  electromagnet_hold() / _release() (set_electromagnet,
 *                    Active-HIGH relay on GP21)
 *   - reward servo   servo_set_angle()                 (set_servo)
 *
 * Only the fields whose set_* flag is true are applied; the rest keep their
 * current state. Every call is non-blocking: there is no sleep_ms() and no
 * vTaskDelay(). Timed behaviour (3 s buzzer, 2 s servo) is done by Member 6's
 * software timers, which make the supervisor send a second command.
 * ============================================================================
 */

/* FreeRTOS task entry point. Create with STACK_FEEDBACK_TASK / PRIO_FEEDBACK_TASK.
 * `params` is unused. Never returns. */
void feedback_task(void *params);

#endif /* MS03_FEEDBACK_TASK_H */
