#include "protocol.h"

#include <stdio.h>
#include <string.h>

#include "config.h"

/*
 * ============================================================================
 * protocol.c — Contract A implementation (USB-serial ASCII protocol)
 * Owner: Member 1. Pure C, no Pico/FreeRTOS calls -> testable on a PC
 * (see comms/test_protocol.c).
 * ============================================================================
 */

#define ERR_REASON_MAX_LEN  24u

static bool is_digit(char c) { return c >= '0' && c <= '9'; }

/* Parse an unsigned decimal token (1..4 digits). Returns false if invalid. */
static bool parse_small_uint(const char *s, size_t len, uint32_t *out)
{
    if (len == 0u || len > 4u) {
        return false;
    }
    uint32_t v = 0u;
    for (size_t i = 0; i < len; i++) {
        if (!is_digit(s[i])) {
            return false;
        }
        v = v * 10u + (uint32_t)(s[i] - '0');
    }
    *out = v;
    return true;
}

/* Split buf in place on single spaces. Returns token count (max max_tokens+1
 * means "too many"). Empty tokens (double spaces) are invalid -> returns 0. */
static size_t tokenize(char *buf, char *tokens[], size_t max_tokens)
{
    size_t n = 0u;
    char *p = buf;
    if (*p == '\0') {
        return 0u;
    }
    for (;;) {
        if (*p == ' ' || *p == '\0') {
            return 0u; /* empty token */
        }
        if (n >= max_tokens) {
            return max_tokens + 1u; /* too many */
        }
        tokens[n++] = p;
        while (*p != ' ' && *p != '\0') {
            p++;
        }
        if (*p == '\0') {
            return n;
        }
        *p++ = '\0';
    }
}

bool protocol_parse_line(const char *line, sys_event_t *out_event)
{
    if (out_event == NULL) {
        return false;
    }
    memset(out_event, 0, sizeof(*out_event));
    out_event->type = EV_NONE;
    if (line == NULL) {
        return false;
    }

    /* Copy; reject lines that do not fit (len must be < PROTOCOL_MAX_LINE_LEN). */
    char buf[PROTOCOL_MAX_LINE_LEN];
    size_t len = 0u;
    while (line[len] != '\0') {
        if (len >= PROTOCOL_MAX_LINE_LEN - 1u) {
            return false;
        }
        buf[len] = line[len];
        len++;
    }
    buf[len] = '\0';

    /* Strip trailing CR / LF. */
    while (len > 0u && (buf[len - 1u] == '\n' || buf[len - 1u] == '\r')) {
        buf[--len] = '\0';
    }

    char *tok[4];
    size_t n = tokenize(buf, tok, 4u);
    if (n == 0u || n > 4u) {
        return false;
    }

    if (strcmp(tok[0], "KEY") == 0) {
        if (n != 2u || strlen(tok[1]) != 4u) {
            return false;
        }
        for (size_t i = 0; i < 4u; i++) {
            if (!is_digit(tok[1][i])) {
                return false;
            }
        }
        out_event->type = EV_CMD_KEY;
        memcpy(out_event->data.code, tok[1], 4u);
        out_event->data.code[4] = '\0';
        return true;
    }

    if (strcmp(tok[0], "MOVE") == 0) {
        if (n != 2u || tok[1][1] != '\0') {
            return false;
        }
        move_dir_t d;
        switch (tok[1][0]) {
            case 'U': d = MOVE_DIR_UP;    break;
            case 'D': d = MOVE_DIR_DOWN;  break;
            case 'L': d = MOVE_DIR_LEFT;  break;
            case 'R': d = MOVE_DIR_RIGHT; break;
            default:  return false;
        }
        out_event->type = EV_CMD_MOVE;
        out_event->data.dir = d;
        return true;
    }

    if (strcmp(tok[0], "NUDGE") == 0) {
        if (n != 2u || tok[1][1] != '\0') {
            return false;
        }
        move_dir_t d;
        switch (tok[1][0]) {
            case 'L': d = MOVE_DIR_SLIGHT_LEFT;  break;
            case 'R': d = MOVE_DIR_SLIGHT_RIGHT; break;
            default:  return false;
        }
        out_event->type = EV_CMD_MOVE;
        out_event->data.dir = d;
        return true;
    }

    if (strcmp(tok[0], "ORB") == 0) {
        if (n != 2u || tok[1][1] != '\0' || (tok[1][0] != '0' && tok[1][0] != '1')) {
            return false;
        }
        out_event->type = (tok[1][0] == '1') ? EV_ORB_ON : EV_ORB_OFF;
        return true;
    }

    if (strcmp(tok[0], "ASTEP") == 0) {
        uint32_t dur = 0u;
        if (n != 3u || tok[1][1] != '\0' ||
            !parse_small_uint(tok[2], strlen(tok[2]), &dur) ||
            dur < 80u || dur > 3000u) {
            return false;
        }
        move_dir_t d;
        switch (tok[1][0]) {
            case 'U': d = MOVE_DIR_UP;    break;
            case 'D': d = MOVE_DIR_DOWN;  break;
            case 'L': d = MOVE_DIR_LEFT;  break;
            case 'R': d = MOVE_DIR_RIGHT; break;
            default:  return false;
        }
        out_event->type = EV_CMD_AUTO_STEP;
        out_event->data.auto_step.dir = d;
        out_event->data.auto_step.duration_ms = (uint16_t)dur;
        return true;
    }

    if (strcmp(tok[0], "CELL") == 0) {
        uint32_t r, c, h = 0u;
        bool has_h = false;
        if ((n != 3u && n != 4u) ||
            !parse_small_uint(tok[1], strlen(tok[1]), &r) ||
            !parse_small_uint(tok[2], strlen(tok[2]), &c) ||
            r >= MAZE_ROWS || c >= MAZE_COLS) {
            return false;
        }
        if (n == 4u) {
            if (!parse_small_uint(tok[3], strlen(tok[3]), &h) || h > (uint32_t)HEADING_WEST) {
                return false;
            }
            has_h = true;
        }
        out_event->type = EV_VISION_CELL;
        out_event->data.cell.row = (uint8_t)r;
        out_event->data.cell.col = (uint8_t)c;
        out_event->data.cell.has_heading = has_h;
        out_event->data.cell.heading = (car_heading_t)h;
        return true;
    }

    if (n == 1u) {
        if (strcmp(tok[0], "LOST") == 0)       { out_event->type = EV_VISION_LOST;    return true; }
        if (strcmp(tok[0], "RESET") == 0)      { out_event->type = EV_CMD_RESET;      return true; }
        if (strcmp(tok[0], "AUTO_RESET") == 0) { out_event->type = EV_CMD_AUTO_RESET; return true; }
        if (strcmp(tok[0], "PING") == 0)       { out_event->type = EV_CMD_PING;       return true; }
    }

    return false;
}

/* ------------------------------ Formatters ------------------------------- */

/* Returns chars written, or 0 if the buffer is NULL / too small. */
static size_t fmt_done(char *buf, size_t buf_size, int written)
{
    if (written < 0 || (size_t)written >= buf_size) {
        if (buf != NULL && buf_size > 0u) {
            buf[0] = '\0';
        }
        return 0u;
    }
    return (size_t)written;
}

#define FMT_LINE(buf, size, ...)                                      \
    do {                                                              \
        if ((buf) == NULL || (size) == 0u) { return 0u; }             \
        return fmt_done((buf), (size), snprintf((buf), (size), __VA_ARGS__)); \
    } while (0)

size_t protocol_fmt_key_ok(char *buf, size_t buf_size)       { FMT_LINE(buf, buf_size, "OK KEY\n"); }
size_t protocol_fmt_code_invalid(char *buf, size_t buf_size) { FMT_LINE(buf, buf_size, "ERR CODE_INVALID\n"); }
size_t protocol_fmt_auth_failed(char *buf, size_t buf_size)  { FMT_LINE(buf, buf_size, "ERR AUTH_FAILED\n"); }
size_t protocol_fmt_step_done(char *buf, size_t buf_size)    { FMT_LINE(buf, buf_size, "STEP_DONE\n"); }
size_t protocol_fmt_win(char *buf, size_t buf_size)          { FMT_LINE(buf, buf_size, "WIN\n"); }
size_t protocol_fmt_pong(char *buf, size_t buf_size)         { FMT_LINE(buf, buf_size, "PONG\n"); }

size_t protocol_fmt_auth(char *buf, size_t buf_size, bool orb_active)
{
    FMT_LINE(buf, buf_size, "AUTH %d\n", orb_active ? 1 : 0);
}

size_t protocol_fmt_pos(char *buf, size_t buf_size, uint8_t row, uint8_t col, car_heading_t heading)
{
    unsigned h = ((unsigned)heading <= (unsigned)HEADING_WEST) ? (unsigned)heading : 0u;
    FMT_LINE(buf, buf_size, "POS %u %u %u\n", (unsigned)row, (unsigned)col, h);
}

size_t protocol_fmt_status(char *buf, size_t buf_size, vision_status_t status)
{
    const char *s;
    switch (status) {
        case VISION_SYNCED:      s = "SYNCED";      break;
        case VISION_DESYNC:      s = "DESYNC";      break;
        case VISION_NOT_VISIBLE: s = "NOT_VISIBLE"; break;
        default:                 s = "NOT_VISIBLE"; break;
    }
    FMT_LINE(buf, buf_size, "STATUS %s\n", s);
}

size_t protocol_fmt_state(char *buf, size_t buf_size, game_state_t state)
{
    const char *s;
    switch (state) {
        case SM_KEYPAD_LOCKED:    s = "KEYPAD_LOCKED";    break;
        case SM_READY:            s = "READY";            break;
        case SM_MOVING_STEP:      s = "MOVING_STEP";      break;
        case SM_WAIT_VISION:      s = "WAIT_VISION";      break;
        case SM_DESYNC_PAUSE:     s = "DESYNC_PAUSE";     break;
        case SM_MARKER_LOST:      s = "MARKER_LOST";      break;
        case SM_REWARD_SEQUENCE:  s = "REWARD_SEQUENCE";  break;
        case SM_WON:              s = "WON";              break;
        default:                  s = "UNKNOWN";          break;
    }
    FMT_LINE(buf, buf_size, "STATE %s\n", s);
}

size_t protocol_fmt_err(char *buf, size_t buf_size, const char *reason)
{
    char clean[ERR_REASON_MAX_LEN + 1u];
    size_t n = 0u;
    if (reason != NULL) {
        for (; reason[n] != '\0' && n < ERR_REASON_MAX_LEN; n++) {
            char c = reason[n];
            /* Keep printable, non-space ASCII; replace everything else. */
            clean[n] = (c > ' ' && c < 0x7F) ? c : '_';
        }
    }
    if (n == 0u) {
        memcpy(clean, "UNKNOWN", 7u);
        n = 7u;
    }
    clean[n] = '\0';
    FMT_LINE(buf, buf_size, "ERR %s\n", clean);
}
