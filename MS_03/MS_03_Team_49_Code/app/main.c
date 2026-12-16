#include <stdio.h>
#include <stdbool.h>

#include "pico/stdlib.h"
#include "pico/cyw43_arch.h"

#include "config.h"
#include "sm_types.h"
#include "protocol.h"
#ifdef MS03_WIFI_TCP
#include "wifi_tcp.h"
#endif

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

#ifdef USE_FREERTOS
#include "FreeRTOS.h"
#include "task.h"
#include "rtos_objects.h"
#include "motor_task.h"
#include "sensor_task.h"
#include "comm_task.h"
#include "supervisor_task.h"
#include "feedback_task.h"
#include "display_task.h"
#endif

/*
 * ============================================================================
 * MS_03_Team_49 — LOGIC GRID CAR ENTRY POINT
 * ============================================================================
 * Start-up order (FreeRTOS build):
 *   1. stdio + HAL drivers (safe states: motors stopped, solenoid holding)
 *   2. rtos_objects_init()            — M6: all queues/mutexes/event group/timers
 *   3. xTaskCreate() x 6              — M7: TODO below, check each == pdPASS
 *   4. rtos_stats_task_create()       — M6: "# STATS" table for the RM proof
 *   5. vTaskStartScheduler()          — never returns
 *   cyw43_arch_init() runs inside boot_task AFTER the scheduler starts
 *   (per pico-examples/freertos/hello_freertos).
 * ============================================================================
 */

static void hal_init_all(void)
{
    cap_touch_init(CAP_TOUCH_PIN);
    limit_switch_init(LIMIT_SWITCH_PIN);
    button_init(RESET_BUTTON_PIN);
    lcd_init();
    rgb_led_init();
    buzzer_init(BUZZER_PIN);
    motor_init();
    electromagnet_init_state(ELECTROMAGNET_RELAY_PIN, true); /* hold reward plate right from boot */
    servo_init(SERVO_PIN);
}

#ifdef USE_FREERTOS

/* Halt with motors stopped if start-up fails (no tasks will run). */
static void startup_failed(const char *what)
{
    car_stop();
    rgb_led_set_color(RGB_COLOR_MAGENTA);
    for (;;) {
        printf("# [MS_03] START-UP FAILED: %s\n", what);
        sleep_ms(1000);
    }
}

/* Wireless init + low-rate Wi-Fi auto-retry monitor (must run after scheduler starts). */
static void boot_task(void *arg)
{
    (void) arg;
    bool cyw43_ok = (cyw43_arch_init() == 0);
    if (cyw43_ok) {
        cyw43_arch_gpio_put(CYW43_WL_GPIO_LED_PIN, true);   /* "alive" LED */
#ifdef MS03_WIFI_TCP
        display_msg_t msg;
        snprintf(msg.row0, sizeof(msg.row0), "WiFi Searching..");
        snprintf(msg.row1, sizeof(msg.row1), "USB Mode Ready");
        rtos_display_post(&msg);
        (void)wifi_tcp_start_async(WIFI_SSID, WIFI_PASSWORD, WIFI_TCP_PORT);
        rtos_debug_printf("[WIFI] Auto-connect started (retries every 5 s)");
#endif
    } else {
        rtos_debug_printf("[MS_03] cyw43_arch_init failed (onboard LED only)");
    }
    rtos_debug_printf("[MS_03] FreeRTOS running, %u tasks", (unsigned) uxTaskGetNumberOfTasks());

#ifdef MS03_WIFI_TCP
    if (cyw43_ok) {
        for (;;) {
            uint32_t t = to_ms_since_boot(get_absolute_time());
            if (wifi_tcp_poll(t)) {
                display_msg_t msg;
                snprintf(msg.row0, sizeof(msg.row0), "%s", wifi_tcp_ip_str());
                snprintf(msg.row1, sizeof(msg.row1), "Port %u Ready", (unsigned)WIFI_TCP_PORT);
                rtos_display_post(&msg);
                rtos_debug_printf("[WIFI] Connected! IP=%s Port=%u",
                                  wifi_tcp_ip_str(), (unsigned)WIFI_TCP_PORT);
            }
            vTaskDelay(pdMS_TO_TICKS(500));
        }
    }
#endif
    vTaskDelete(NULL);
}

int main(void)
{
    stdio_init_all();
    hal_init_all();

    lcd_print_line(0, "Team 49 - MS_03");
    lcd_print_line(1, "RTOS starting");

    if (!rtos_objects_init()) {
        startup_failed("rtos_objects_init");
    }

    bool ok = true;

    ok &= xTaskCreate(motor_task,      TASK_NAME_MOTOR,      STACK_MOTOR_TASK,      NULL, PRIO_MOTOR_TASK,      NULL) == pdPASS;
    ok &= xTaskCreate(sensor_task,     TASK_NAME_SENSOR,     STACK_SENSOR_TASK,     NULL, PRIO_SENSOR_TASK,     NULL) == pdPASS;
    ok &= xTaskCreate(comm_task,       TASK_NAME_COMM,       STACK_COMM_TASK,       NULL, PRIO_COMM_TASK,       NULL) == pdPASS;
    ok &= xTaskCreate(supervisor_task, TASK_NAME_SUPERVISOR, STACK_SUPERVISOR_TASK, NULL, PRIO_SUPERVISOR_TASK, NULL) == pdPASS;
    ok &= xTaskCreate(feedback_task,   TASK_NAME_FEEDBACK,   STACK_FEEDBACK_TASK,   NULL, PRIO_FEEDBACK_TASK,   NULL) == pdPASS;
    ok &= xTaskCreate(display_task,    TASK_NAME_DISPLAY,    STACK_DISPLAY_TASK,    NULL, PRIO_DISPLAY_TASK,    NULL) == pdPASS;

    ok &= xTaskCreate(boot_task, "wifi_mon", 1024, NULL, PRIO_DISPLAY_TASK, NULL) == pdPASS;
    ok &= rtos_stats_task_create();
    if (!ok) {
        startup_failed("xTaskCreate (not enough heap?)");
    }

    rtos_debug_printf("[MS_03] starting scheduler (heap free %u B)", (unsigned) xPortGetFreeHeapSize());
    vTaskStartScheduler();

    /* Only reached if the idle/timer task could not be created. */
    startup_failed("vTaskStartScheduler returned");
    return 0;
}

#else /* !USE_FREERTOS — bare-metal scaffold (FreeRTOS-Kernel not found) */

int main(void)
{
    stdio_init_all();

    if (cyw43_arch_init() == 0) {
        cyw43_arch_gpio_put(CYW43_WL_GPIO_LED_PIN, true);
    }

    hal_init_all();

    lcd_print_line(0, "Team 49 - MS_03");
    lcd_print_line(1, "Base Ready");
    printf("# [MS_03] Base scaffold initialized. FreeRTOS-Kernel not found.\n");

    while (true) {
        sleep_ms(1000);
    }
}

#endif /* USE_FREERTOS */
