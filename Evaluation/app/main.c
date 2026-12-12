#include <stdio.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "pico/stdlib.h"
#include "pico/cyw43_arch.h"

#include "config.h"
#include "sm_types.h"
#include "protocol.h"
#include "wifi_tcp.h"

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
 * Evaluation Firmware — Team 49 Logic Grid Car (Pico 2 W, USB-Serial 115200)
 * ============================================================================
 * Connects directly to Evaluation/laptop_web/app.py --port COM5 (Contract A)
 * and drives all 9 real I/O drivers in Evaluation/drivers/.
 * ============================================================================
 */

typedef struct {
    bool stable;
    bool last_raw;
    uint8_t count;
} debounce_t;

static bool debounce_update(debounce_t *d, bool raw)
{
    if (raw == d->last_raw) {
        if (d->count < 4u) {
            d->count++;
        }
    } else {
        d->last_raw = raw;
        d->count = 1u;
    }
    if (d->count >= 4u && d->stable != raw) {
        d->stable = raw;
        return true; /* edge */
    }
    return false;
}

static uint32_t now_ms(void)
{
    return to_ms_since_boot(get_absolute_time());
}

static void tx_send(const char *line)
{
    if (line != NULL && line[0] != '\0') {
        fputs(line, stdout);
        fflush(stdout);
        wifi_tcp_send(line);
    }
}

static void lcd_show(const char *r0, const char *r1)
{
    static char prev0[17] = "";
    static char prev1[17] = "";
    if (r0 != NULL && strncmp(prev0, r0, 16) != 0) {
        strncpy(prev0, r0, 16);
        prev0[16] = '\0';
        lcd_print_line(0, prev0);
    }
    if (r1 != NULL && strncmp(prev1, r1, 16) != 0) {
        strncpy(prev1, r1, 16);
        prev1[16] = '\0';
        lcd_print_line(1, prev1);
    }
}

/* --- Runtime Game State --- */
static game_state_t g_state = SM_KEYPAD_LOCKED;
static uint8_t g_row = MAZE_START_ROW;
static uint8_t g_col = MAZE_START_COL;
static car_heading_t g_heading = (car_heading_t)MAZE_START_HEADING;

static bool g_orb_active = false;
static bool g_limit_hit = false;

static bool g_buzzer_active = false;
static uint32_t g_buzzer_end_ms = 0u;

static move_dir_t g_step_dir = MOVE_DIR_NONE;
static uint32_t g_step_end_ms = 0u;
static uint32_t g_desync_end_ms = 0u;

typedef enum {
    REWARD_IDLE = 0,
    REWARD_SERVO_WAIT,
    REWARD_STEP_BACK
} reward_stage_t;
static reward_stage_t g_reward_stage = REWARD_IDLE;
static uint32_t g_reward_end_ms = 0u;

static void send_state(game_state_t st)
{
    char buf[PROTOCOL_MAX_LINE_LEN];
    g_state = st;
    if (protocol_fmt_state(buf, sizeof(buf), st) > 0u) {
        tx_send(buf);
    }
}

static void send_pos(void)
{
    char buf[PROTOCOL_MAX_LINE_LEN];
    if (protocol_fmt_pos(buf, sizeof(buf), g_row, g_col, g_heading) > 0u) {
        tx_send(buf);
    }
}

static void send_auth(bool active)
{
    char buf[PROTOCOL_MAX_LINE_LEN];
    if (protocol_fmt_auth(buf, sizeof(buf), active) > 0u) {
        tx_send(buf);
    }
}

static void send_status(vision_status_t vs)
{
    char buf[PROTOCOL_MAX_LINE_LEN];
    if (protocol_fmt_status(buf, sizeof(buf), vs) > 0u) {
        tx_send(buf);
    }
}

static void start_buzzer_warning(uint32_t t_ms)
{
    buzzer_on(BUZZER_PIN);
    g_buzzer_active = true;
    g_buzzer_end_ms = t_ms + BUZZER_WARNING_MS;
}

static void stop_buzzer_warning(void)
{
    buzzer_off(BUZZER_PIN);
    g_buzzer_active = false;
}

static void start_reward_sequence(uint32_t t_ms)
{
    car_stop();
    stop_buzzer_warning();
    rgb_led_set_color(RGB_COLOR_BLUE);
    electromagnet_release(ELECTROMAGNET_RELAY_PIN);
    servo_set_angle(SERVO_PIN, 90);
    g_reward_stage = REWARD_SERVO_WAIT;
    g_reward_end_ms = t_ms + SERVO_REWARD_MS;
    send_state(SM_REWARD_SEQUENCE);
    lcd_show("MAZE COMPLETE!", "Reward Releasing");
}

static void do_reset(void)
{
    car_stop();
    stop_buzzer_warning();
    electromagnet_hold(ELECTROMAGNET_RELAY_PIN);
    servo_set_angle(SERVO_PIN, 0);
    g_reward_stage = REWARD_IDLE;
    g_step_dir = MOVE_DIR_NONE;

    g_row = MAZE_START_ROW;
    g_col = MAZE_START_COL;
    g_heading = (car_heading_t)MAZE_START_HEADING;

    rgb_led_set_color(g_orb_active ? RGB_COLOR_GREEN : RGB_COLOR_RED);
    send_pos();
    send_state(SM_KEYPAD_LOCKED);
    lcd_show("Team 49 - Eval", "Locked: 4915");
}

static bool is_wall_between(uint8_t r1, uint8_t c1, uint8_t r2, uint8_t c2)
{
#if defined(MAZE_WALL_COUNT) && (MAZE_WALL_COUNT > 0u)
    static const uint8_t walls[MAZE_WALL_COUNT][4] = MAZE_WALLS_INIT;
    for (uint8_t i = 0u; i < MAZE_WALL_COUNT; i++) {
        if ((r1 == walls[i][0] && c1 == walls[i][1] &&
             r2 == walls[i][2] && c2 == walls[i][3]) ||
            (r1 == walls[i][2] && c1 == walls[i][3] &&
             r2 == walls[i][0] && c2 == walls[i][1])) {
            return true;
        }
    }
#else
    (void)r1;
    (void)c1;
    (void)r2;
    (void)c2;
#endif
    return false;
}

typedef enum {
    MOVE_OK = 0,
    MOVE_OUT_OF_BOUNDS,
    MOVE_WALL_BLOCKED
} move_check_t;

static move_check_t check_move_allowed(move_dir_t dir)
{
    static const int8_t dr[4] = { -1, 0, 1, 0 }; /* N, E, S, W */
    static const int8_t dc[4] = {  0, 1, 0, -1 };

    if (dir == MOVE_DIR_LEFT || dir == MOVE_DIR_RIGHT) {
        return MOVE_OK; /* In-place 90-deg pivot never crosses a wall */
    }
    if (dir != MOVE_DIR_UP && dir != MOVE_DIR_DOWN) {
        return MOVE_OUT_OF_BOUNDS;
    }
    int8_t s = (dir == MOVE_DIR_UP) ? 1 : -1;
    int16_t nr = (int16_t)g_row + s * dr[g_heading];
    int16_t nc = (int16_t)g_col + s * dc[g_heading];
    if (nr < 0 || nr >= (int16_t)MAZE_ROWS || nc < 0 || nc >= (int16_t)MAZE_COLS) {
        return MOVE_OUT_OF_BOUNDS;
    }
    if (is_wall_between(g_row, g_col, (uint8_t)nr, (uint8_t)nc)) {
        return MOVE_WALL_BLOCKED;
    }
    return MOVE_OK;
}

static void apply_virtual_step(move_dir_t dir)
{
    static const int8_t dr[4] = { -1, 0, 1, 0 }; /* N, E, S, W */
    static const int8_t dc[4] = {  0, 1, 0, -1 };

    if (dir == MOVE_DIR_LEFT) {
        g_heading = (car_heading_t)((g_heading + 3u) % 4u);
    } else if (dir == MOVE_DIR_RIGHT) {
        g_heading = (car_heading_t)((g_heading + 1u) % 4u);
    } else if (dir == MOVE_DIR_UP || dir == MOVE_DIR_DOWN) {
        int8_t s = (dir == MOVE_DIR_UP) ? 1 : -1;
        int16_t nr = (int16_t)g_row + s * dr[g_heading];
        int16_t nc = (int16_t)g_col + s * dc[g_heading];
        if (nr >= 0 && nr < (int16_t)MAZE_ROWS && nc >= 0 && nc < (int16_t)MAZE_COLS &&
            !is_wall_between(g_row, g_col, (uint8_t)nr, (uint8_t)nc)) {
            g_row = (uint8_t)nr;
            g_col = (uint8_t)nc;
        }
    }
}

static void handle_event(const sys_event_t *ev, uint32_t t_ms)
{
    char buf[PROTOCOL_MAX_LINE_LEN];

    switch (ev->type) {
        case EV_CMD_PING:
            if (protocol_fmt_pong(buf, sizeof(buf)) > 0u) {
                tx_send(buf);
            }
            break;

        case EV_CMD_RESET:
        case EV_RESET_PRESSED:
            do_reset();
            break;

        case EV_CMD_KEY:
            if (g_state != SM_KEYPAD_LOCKED) {
                if (protocol_fmt_err(buf, sizeof(buf), "BAD_STATE") > 0u) {
                    tx_send(buf);
                }
                break;
            }
            if (strcmp(ev->data.code, CLUE_CODE_STR) == 0) {
                if (protocol_fmt_key_ok(buf, sizeof(buf)) > 0u) {
                    tx_send(buf);
                }
                send_auth(g_orb_active);
                send_pos();
                send_state(SM_READY);
                rgb_led_set_color(g_orb_active ? RGB_COLOR_GREEN : RGB_COLOR_RED);
                lcd_show("UNLOCKED!", g_orb_active ? "Orb: READY" : "Touch Orb!");
            } else {
                if (protocol_fmt_code_invalid(buf, sizeof(buf)) > 0u) {
                    tx_send(buf);
                }
                lcd_show("ACCESS DENIED", "Code Invalid");
            }
            break;

        case EV_CMD_MOVE:
            if (g_state == SM_KEYPAD_LOCKED) {
                if (protocol_fmt_err(buf, sizeof(buf), "BAD_STATE") > 0u) {
                    tx_send(buf);
                }
                break;
            }
            if (!g_orb_active) {
                if (protocol_fmt_auth_failed(buf, sizeof(buf)) > 0u) {
                    tx_send(buf);
                }
                rgb_led_set_color(RGB_COLOR_RED);
                start_buzzer_warning(t_ms);
                lcd_show("AUTH FAILED!", "Touch Orb!");
                break;
            }
            if (g_state != SM_READY) {
                break; /* Ignore while moving/paused/won */
            }
            {
                move_check_t chk = check_move_allowed(ev->data.dir);
                if (chk != MOVE_OK) {
                    const char *err_tag = (chk == MOVE_WALL_BLOCKED)
                        ? "WALL_BLOCKED" : "OUT_OF_BOUNDS";
                    if (protocol_fmt_err(buf, sizeof(buf), err_tag) > 0u) {
                        tx_send(buf);
                    }
                    lcd_show((chk == MOVE_WALL_BLOCKED) ? "WALL BLOCKED!" : "EDGE BLOCKED!",
                             "Turn around");
                    break;
                }
            }
            g_step_dir = ev->data.dir;
            if (g_step_dir == MOVE_DIR_UP) {
                car_move_forward(DRIVE_SPEED_PWM);
                g_step_end_ms = t_ms + STEP_FORWARD_MS;
                lcd_show("Driving...", "FORWARD");
            } else if (g_step_dir == MOVE_DIR_DOWN) {
                car_move_backward(DRIVE_SPEED_PWM);
                g_step_end_ms = t_ms + STEP_BACKWARD_MS;
                lcd_show("Driving...", "BACKWARD");
            } else if (g_step_dir == MOVE_DIR_LEFT) {
                car_turn_left(DRIVE_SPEED_PWM);
                g_step_end_ms = t_ms + PIVOT_90_DEG_MS;
                lcd_show("Driving...", "TURN LEFT");
            } else if (g_step_dir == MOVE_DIR_RIGHT) {
                car_turn_right(DRIVE_SPEED_PWM);
                g_step_end_ms = t_ms + PIVOT_90_DEG_MS;
                lcd_show("Driving...", "TURN RIGHT");
            }
            send_state(SM_MOVING_STEP);
            break;

        case EV_VISION_CELL:
            if (g_state != SM_WAIT_VISION && g_state != SM_MARKER_LOST && g_state != SM_READY) {
                break;
            }
            if (ev->data.cell.row == g_row && ev->data.cell.col == g_col) {
                send_status(VISION_SYNCED);
                if (g_limit_hit && g_row == MAZE_END_ROW && g_col == MAZE_END_COL) {
                    start_reward_sequence(t_ms);
                } else {
                    send_state(SM_READY);
                    lcd_show("SYNCED", g_orb_active ? "Orb: READY" : "Touch Orb!");
                }
            } else {
                g_row = ev->data.cell.row;
                g_col = ev->data.cell.col;
                send_pos();
                send_status(VISION_DESYNC);
                if (g_limit_hit && g_row == MAZE_END_ROW && g_col == MAZE_END_COL) {
                    start_reward_sequence(t_ms);
                } else {
                    g_desync_end_ms = t_ms + DESYNC_PAUSE_MS;
                    send_state(SM_DESYNC_PAUSE);
                    lcd_show("DESYNC DETECTED", "Syncing 1s...");
                }
            }
            break;

        case EV_VISION_LOST:
            if (g_state == SM_WAIT_VISION || g_state == SM_READY) {
                send_status(VISION_NOT_VISIBLE);
                send_state(SM_MARKER_LOST);
                lcd_show("car NOT VISIBLE", "Paused...");
            }
            break;

        default:
            break;
    }
}

static void process_rx_line(const char *line)
{
    if (line == NULL || line[0] == '\0') {
        return;
    }
    if (strcmp(line, "WIFI") == 0) {
        printf("# [WIFI] IP=%s Port=%u Link=%d Client=%d\n",
               wifi_tcp_ip_str(), (unsigned)WIFI_TCP_PORT,
               cyw43_tcpip_link_status(&cyw43_state, CYW43_ITF_STA),
               wifi_tcp_client_connected() ? 1 : 0);
        fflush(stdout);
        return;
    }
    sys_event_t ev;
    if (protocol_parse_line(line, &ev)) {
        handle_event(&ev, now_ms());
    } else {
        char err[PROTOCOL_MAX_LINE_LEN];
        if (protocol_fmt_err(err, sizeof(err), "BAD_CMD") > 0u) {
            tx_send(err);
        }
    }
}

int main(void)
{
    stdio_init_all();

    bool cyw43_ok = (cyw43_arch_init() == 0);
    if (cyw43_ok) {
        cyw43_arch_gpio_put(CYW43_WL_GPIO_LED_PIN, true);
    }

    cap_touch_init(CAP_TOUCH_PIN);
    limit_switch_init(LIMIT_SWITCH_PIN);
    button_init(RESET_BUTTON_PIN);
    lcd_init();
    rgb_led_init();
    buzzer_init(BUZZER_PIN);
    motor_init();
    electromagnet_init(ELECTROMAGNET_RELAY_PIN);
    servo_init(SERVO_PIN);

    /* Hold electromagnet ON during gameplay (Decision L2) */
    electromagnet_hold(ELECTROMAGNET_RELAY_PIN);
    servo_set_angle(SERVO_PIN, 0);

    debounce_t db_orb = { .stable = cap_touch_is_active(CAP_TOUCH_PIN), .last_raw = false, .count = 4u };
    db_orb.last_raw = db_orb.stable;
    g_orb_active = db_orb.stable;

    debounce_t db_limit = { .stable = limit_switch_is_triggered(LIMIT_SWITCH_PIN), .last_raw = false, .count = 4u };
    db_limit.last_raw = db_limit.stable;
    g_limit_hit = db_limit.stable;

    debounce_t db_reset = { .stable = button_is_pressed(RESET_BUTTON_PIN), .last_raw = false, .count = 4u };
    db_reset.last_raw = db_reset.stable;

    rgb_led_set_color(g_orb_active ? RGB_COLOR_GREEN : RGB_COLOR_RED);

    /* Start non-blocking Wi-Fi TCP server (auto-retries every 5 s; USB stays active) */
    if (cyw43_ok) {
        (void)wifi_tcp_start_async(WIFI_SSID, WIFI_PASSWORD, WIFI_TCP_PORT);
        lcd_show("WiFi Searching..", "USB Mode Ready");
        printf("# [WIFI] Auto-connect started (retries every 5 s)\n");
    } else {
        lcd_show("Team 49 - Eval", "USB Mode Ready");
    }
    fflush(stdout);

    char rx_line[PROTOCOL_MAX_LINE_LEN];
    size_t rx_len = 0u;
    char wifi_line[PROTOCOL_MAX_LINE_LEN];
    uint32_t last_tick_ms = now_ms();
    uint32_t last_wifi_poll_ms = last_tick_ms;

    while (true) {
        /* 1a. Non-blocking USB-Serial RX */
        int ch;
        while ((ch = getchar_timeout_us(0)) != PICO_ERROR_TIMEOUT) {
            if (ch == '\r') {
                continue;
            }
            if (ch == '\n') {
                rx_line[rx_len] = '\0';
                process_rx_line(rx_line);
                rx_len = 0u;
            } else if (rx_len < PROTOCOL_MAX_LINE_LEN - 1u) {
                rx_line[rx_len++] = (char)ch;
            } else {
                rx_len = 0u; /* overflow guard */
            }
        }

        /* 1b. Non-blocking Wi-Fi TCP RX (port 4242) */
        while (wifi_tcp_pop_line(wifi_line, sizeof(wifi_line))) {
            process_rx_line(wifi_line);
        }

        /* 2. 10 ms cooperative tick for sensors, motion & timers */
        uint32_t t = now_ms();
        if ((t - last_wifi_poll_ms) >= 500u) {
            last_wifi_poll_ms = t;
            if (cyw43_ok && wifi_tcp_poll(t)) {
                char row1[17];
                snprintf(row1, sizeof(row1), "Port %u Ready", (unsigned)WIFI_TCP_PORT);
                if (g_state == SM_KEYPAD_LOCKED) {
                    lcd_show(wifi_tcp_ip_str(), row1);
                }
                printf("# [WIFI] Connected! IP=%s Port=%u\n",
                       wifi_tcp_ip_str(), (unsigned)WIFI_TCP_PORT);
                fflush(stdout);
            }
        }
        if ((t - last_tick_ms) < 10u) {
            sleep_ms(1);
            continue;
        }
        last_tick_ms = t;

        /* Sensor debouncing */
        if (debounce_update(&db_reset, button_is_pressed(RESET_BUTTON_PIN)) && db_reset.stable) {
            do_reset();
        }

        if (debounce_update(&db_orb, cap_touch_is_active(CAP_TOUCH_PIN))) {
            g_orb_active = db_orb.stable;
            send_auth(g_orb_active);
            if (g_state != SM_REWARD_SEQUENCE && g_state != SM_WON) {
                if (g_orb_active) {
                    rgb_led_set_color(RGB_COLOR_GREEN);
                    stop_buzzer_warning();
                } else {
                    rgb_led_set_color(RGB_COLOR_RED);
                    start_buzzer_warning(t);
                    if (g_state == SM_MOVING_STEP) {
                        car_stop();
                        g_step_dir = MOVE_DIR_NONE;
                        send_state(SM_READY);
                        lcd_show("ABORT: ORB OFF!", "Touch Orb!");
                    }
                }
            }
        }

        if (debounce_update(&db_limit, limit_switch_is_triggered(LIMIT_SWITCH_PIN))) {
            g_limit_hit = db_limit.stable;
            if (g_limit_hit && g_state == SM_MOVING_STEP) {
                car_stop();
                apply_virtual_step(g_step_dir);
                g_step_dir = MOVE_DIR_NONE;
                send_pos();
                char buf[PROTOCOL_MAX_LINE_LEN];
                if (protocol_fmt_step_done(buf, sizeof(buf)) > 0u) {
                    tx_send(buf);
                }
                send_state(SM_WAIT_VISION);
            } else if (g_limit_hit && g_state == SM_READY &&
                       g_row == MAZE_END_ROW && g_col == MAZE_END_COL) {
                start_reward_sequence(t);
            }
        }

        /* Buzzer 3s warning timeout */
        if (g_buzzer_active && (int32_t)(t - g_buzzer_end_ms) >= 0) {
            stop_buzzer_warning();
        }

        /* Step completion */
        if (g_state == SM_MOVING_STEP && (int32_t)(t - g_step_end_ms) >= 0) {
            car_stop();
            apply_virtual_step(g_step_dir);
            g_step_dir = MOVE_DIR_NONE;
            send_pos();
            char buf[PROTOCOL_MAX_LINE_LEN];
            if (protocol_fmt_step_done(buf, sizeof(buf)) > 0u) {
                tx_send(buf);
            }
            send_state(SM_WAIT_VISION);
        }

        /* Desync 1s pause completion */
        if (g_state == SM_DESYNC_PAUSE && (int32_t)(t - g_desync_end_ms) >= 0) {
            send_state(SM_READY);
            lcd_show("SYNCED", g_orb_active ? "Orb: READY" : "Touch Orb!");
        }

        /* Phase 4 Reward sequence: Servo 90deg (2s) -> Servo 0deg -> 1 step back -> WIN */
        if (g_state == SM_REWARD_SEQUENCE && (int32_t)(t - g_reward_end_ms) >= 0) {
            if (g_reward_stage == REWARD_SERVO_WAIT) {
                servo_set_angle(SERVO_PIN, 0);
                car_move_backward(DRIVE_SPEED_PWM);
                g_reward_stage = REWARD_STEP_BACK;
                g_reward_end_ms = t + STEP_BACKWARD_MS;
            } else if (g_reward_stage == REWARD_STEP_BACK) {
                car_stop();
                g_reward_stage = REWARD_IDLE;
                char buf[PROTOCOL_MAX_LINE_LEN];
                if (protocol_fmt_win(buf, sizeof(buf)) > 0u) {
                    tx_send(buf);
                }
                send_state(SM_WON);
                lcd_show("YOU WON!", "Press Reset");
            }
        }
    }
}
