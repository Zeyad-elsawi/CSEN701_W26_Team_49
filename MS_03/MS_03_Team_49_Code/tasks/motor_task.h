#ifndef MS03_MOTOR_TASK_H
#define MS03_MOTOR_TASK_H

/*
 * ============================================================================
 * motor_task — FreeRTOS MOTOR CONTROL TASK (Owner: Member 7)
 * ============================================================================
 * Sole owner of motor_driver (car_drive, car_stop).
 * Blocks on xMotorQueue for motor_cmd_t commands; executes step/pivot for
 * duration_ms in MOTOR_TICK_MS slices, checking BIT_MOTION_ABORT each tick.
 * Posts EV_STEP_FINISHED or EV_STEP_ABORTED to xEventQueue when done.
 *
 * Priority: PRIO_MOTOR_TASK (6, highest app task — RM: shortest deadline).
 * Stack:    STACK_MOTOR_TASK (512 words).
 * ============================================================================
 */

void motor_task(void *params);

#endif /* MS03_MOTOR_TASK_H */
