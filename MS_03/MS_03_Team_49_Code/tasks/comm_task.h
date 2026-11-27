#ifndef MS03_COMM_TASK_H
#define MS03_COMM_TASK_H

/*
 * ============================================================================
 * comm_task — FreeRTOS USB-SERIAL COMMUNICATION TASK (Owner: Member 7)
 * ============================================================================
 * RX: Non-blocking USB CDC reader assembling '\n'-terminated lines, calling
 *     protocol_parse_line() and posting sys_event_t to xEventQueue.
 * TX: Drains xTxQueue and writes outgoing protocol lines via rtos_usb_write().
 *
 * Priority: PRIO_COMM_TASK (4).
 * Period:   COMM_PERIOD_MS (20 ms, vTaskDelayUntil).
 * Stack:    STACK_COMM_TASK (1024 words — printf + line buffers).
 * ============================================================================
 */

void comm_task(void *params);

#endif /* MS03_COMM_TASK_H */
