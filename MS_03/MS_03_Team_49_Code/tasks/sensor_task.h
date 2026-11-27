#ifndef MS03_SENSOR_TASK_H
#define MS03_SENSOR_TASK_H

/*
 * ============================================================================
 * sensor_task — FreeRTOS SENSOR POLLING TASK (Owner: Member 5)
 * ============================================================================
 * Periodic task (SENSOR_PERIOD_MS = 20 ms, vTaskDelayUntil, PRIO_SENSOR_TASK).
 *
 * Every period it polls the three debounced digital inputs through their HAL
 * drivers (each driver confirms a change over 2 samples = 40 ms):
 *   - capacitive orb   cap_touch_sample(CAP_TOUCH_PIN)
 *   - END limit switch limit_switch_sample(LIMIT_SWITCH_PIN)
 *   - reset button     button_sample(RESET_BUTTON_PIN)
 *
 * and turns every confirmed EDGE into:
 *   1. xSysEvents bits (set FIRST, so motor_task can react within 10 ms):
 *        orb on       -> set   BIT_ORB_ACTIVE
 *        orb off      -> clear BIT_ORB_ACTIVE, set BIT_MOTION_ABORT
 *        limit hit    -> set   BIT_MOTION_ABORT
 *        reset press  -> set   BIT_MOTION_ABORT
 *   2. one sys_event_t posted to xEventQueue (-> supervisor_task):
 *        EV_ORB_ON, EV_ORB_OFF, EV_LIMIT_HIT, EV_LIMIT_RELEASED, EV_RESET_PRESSED
 *
 * Levels never produce repeated events; only changes do.
 * The task never sleeps with sleep_ms() and never touches an actuator.
 * ============================================================================
 */

/* FreeRTOS task entry point. Create with STACK_SENSOR_TASK / PRIO_SENSOR_TASK.
 * `params` is unused. Never returns. */
void sensor_task(void *params);

#endif /* MS03_SENSOR_TASK_H */
