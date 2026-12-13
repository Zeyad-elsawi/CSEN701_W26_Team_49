#ifndef MS03_PROTOCOL_H
#define MS03_PROTOCOL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "sm_types.h"

/*
 * ============================================================================
 * CONTRACT A — USB-SERIAL ASCII PROTOCOL (Member 1 <-> Members 4/5/6/7)
 * ============================================================================
 * Transport: USB CDC stdio (COM5 @ 115200 baud, 8N1), '\n'-terminated lines.
 *
 * Owner: Member 1 implements comms/protocol.c (and Python mirror in laptop_web/).
 * Consumer: Member 7 calls these from tasks/comm_task.c (RTOS team: M5/M6/M7).
 *
 * Laptop -> Pico lines:
 *   KEY <4digits>         -> EV_CMD_KEY      (e.g., "KEY 4915\n")
 *   MOVE <U|D|L|R>        -> EV_CMD_MOVE     (e.g., "MOVE U\n")
 *   CELL <row> <col> [h]  -> EV_VISION_CELL  (e.g., "CELL 0 1\n" or "CELL 0 1 3\n", h=0..3)
 *   LOST                  -> EV_VISION_LOST  ("LOST\n")
 *   RESET                 -> EV_CMD_RESET    ("RESET\n")
 *   AUTO_RESET            -> EV_CMD_AUTO_RESET ("AUTO_RESET\n")
 *   PING                  -> EV_CMD_PING     ("PING\n")
 *
 * Pico -> Laptop lines:
 *   OK KEY\n
 *   ERR CODE_INVALID\n
 *   AUTH <0|1>\n
 *   ERR AUTH_FAILED\n
 *   STEP_DONE\n
 *   POS <row> <col> <heading>\n
 *   STATUS <SYNCED|DESYNC|NOT_VISIBLE>\n
 *   WIN\n
 *   STATE <name>\n
 *   PONG\n
 *   ERR <reason>\n
 *   # <debug text>\n      (ignored by serial_bridge.py protocol parser; printed to console)
 * ============================================================================
 */

#define PROTOCOL_MAX_LINE_LEN   SM_TX_LINE_MAX_LEN

/*
 * Parse one null-terminated ASCII line (with or without trailing \r/\n) into
 * out_event. Returns true on a valid command, false on malformed/unknown input.
 */
bool protocol_parse_line(const char *line, sys_event_t *out_event);

/* Format Pico -> Laptop ASCII messages into caller buffer (all end with '\n').
 * Return number of characters written (excluding null terminator). */
size_t protocol_fmt_key_ok(char *buf, size_t buf_size);
size_t protocol_fmt_code_invalid(char *buf, size_t buf_size);
size_t protocol_fmt_auth(char *buf, size_t buf_size, bool orb_active);
size_t protocol_fmt_auth_failed(char *buf, size_t buf_size);
size_t protocol_fmt_step_done(char *buf, size_t buf_size);
size_t protocol_fmt_pos(char *buf, size_t buf_size, uint8_t row, uint8_t col, car_heading_t heading);
size_t protocol_fmt_status(char *buf, size_t buf_size, vision_status_t status);
size_t protocol_fmt_win(char *buf, size_t buf_size);
size_t protocol_fmt_state(char *buf, size_t buf_size, game_state_t state);
size_t protocol_fmt_pong(char *buf, size_t buf_size);
size_t protocol_fmt_err(char *buf, size_t buf_size, const char *reason);

#endif /* MS03_PROTOCOL_H */
