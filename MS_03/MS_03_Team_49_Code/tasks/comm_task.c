/*
 * ============================================================================
 * comm_task.c — FreeRTOS USB-SERIAL COMMUNICATION TASK (Owner: Member 7)
 * ============================================================================
 */

#include "comm_task.h"

#include <string.h>
#include <stdio.h>

#include "FreeRTOS.h"
#include "task.h"

#include "pico/stdlib.h"

#include "rtos_objects.h"
#include "sm_types.h"
#include "protocol.h"
#include "config.h"

#define RX_LINE_MAX  PROTOCOL_MAX_LINE_LEN

static char    s_rx_buf[RX_LINE_MAX];
static uint8_t s_rx_len;

static void rx_reset(void)
{
    s_rx_len = 0;
}

static void rx_process_line(void)
{
    s_rx_buf[s_rx_len] = '\0';

    if (s_rx_len > 0 && s_rx_buf[0] == '#') {
        rx_reset();
        return;
    }

    sys_event_t ev;
    if (protocol_parse_line(s_rx_buf, &ev) && ev.type != EV_NONE) {
        rtos_post_event(&ev, pdMS_TO_TICKS(10));
    } else if (s_rx_len > 0) {
        tx_msg_t err;
        protocol_fmt_err(err.line, sizeof(err.line), "BAD_CMD");
        (void)xQueueSendToBack(xTxQueue, &err, 0);
    }

    rx_reset();
}

static void rx_poll(void)
{
    for (;;) {
        int c = getchar_timeout_us(0);
        if (c == PICO_ERROR_TIMEOUT) {
            break;
        }

        if (c == '\n' || c == '\r') {
            if (s_rx_len > 0) {
                rx_process_line();
            }
            continue;
        }

        if (s_rx_len < RX_LINE_MAX - 1u) {
            s_rx_buf[s_rx_len++] = (char)c;
        } else {
            rx_reset();
        }
    }
}

static void tx_drain(void)
{
    tx_msg_t msg;
    while (xQueueReceive(xTxQueue, &msg, 0) == pdPASS) {
        rtos_usb_write(msg.line, pdMS_TO_TICKS(20));
    }
}

void comm_task(void *params)
{
    (void)params;
    rx_reset();

    TickType_t last_wake = xTaskGetTickCount();

    for (;;) {
        vTaskDelayUntil(&last_wake, pdMS_TO_TICKS(COMM_PERIOD_MS));
        RTOS_JOB_BEGIN();

        rx_poll();
        tx_drain();

        RTOS_JOB_END(RTOS_TASK_COMM);
    }
}
