/*
 * PC unit test for comms/protocol.c  (NOT part of the Pico build).
 * Run:  powershell -File MS_03\MS_03_Team_49_Code\comms\run_test.ps1
 */
#include <stdio.h>
#include <string.h>

#include "protocol.h"
#include "config.h"

static int failures = 0;
static int checks = 0;

#define CHECK(cond)                                                     \
    do {                                                                \
        checks++;                                                       \
        if (!(cond)) {                                                  \
            failures++;                                                 \
            printf("FAIL line %d: %s\n", __LINE__, #cond);              \
        }                                                               \
    } while (0)

static void test_parse_valid(void)
{
    sys_event_t ev;
    CHECK(protocol_parse_line("KEY 4915", &ev) && ev.type == EV_CMD_KEY && strcmp(ev.data.code, "4915") == 0);
    CHECK(protocol_parse_line("KEY 0000\n", &ev) && ev.type == EV_CMD_KEY);
    CHECK(protocol_parse_line("KEY 4915\r\n", &ev) && ev.type == EV_CMD_KEY);
    CHECK(protocol_parse_line("MOVE U", &ev) && ev.type == EV_CMD_MOVE && ev.data.dir == MOVE_DIR_UP);
    CHECK(protocol_parse_line("MOVE D", &ev) && ev.data.dir == MOVE_DIR_DOWN);
    CHECK(protocol_parse_line("MOVE L", &ev) && ev.data.dir == MOVE_DIR_LEFT);
    CHECK(protocol_parse_line("MOVE R\n", &ev) && ev.data.dir == MOVE_DIR_RIGHT);
    CHECK(protocol_parse_line("NUDGE L", &ev) && ev.type == EV_CMD_MOVE && ev.data.dir == MOVE_DIR_SLIGHT_LEFT);
    CHECK(protocol_parse_line("NUDGE R\n", &ev) && ev.type == EV_CMD_MOVE && ev.data.dir == MOVE_DIR_SLIGHT_RIGHT);
    CHECK(protocol_parse_line("ORB 1\n", &ev) && ev.type == EV_ORB_ON);
    CHECK(protocol_parse_line("ORB 0", &ev) && ev.type == EV_ORB_OFF);
    CHECK(protocol_parse_line("CELL 0 0", &ev) && ev.type == EV_VISION_CELL &&
          ev.data.cell.row == 0 && ev.data.cell.col == 0);
    CHECK(protocol_parse_line("CELL 2 1", &ev) && ev.data.cell.row == 2 && ev.data.cell.col == 1 && !ev.data.cell.has_heading);
    CHECK(protocol_parse_line("CELL 2 1 3", &ev) && ev.type == EV_VISION_CELL &&
          ev.data.cell.row == 2 && ev.data.cell.col == 1 &&
          ev.data.cell.has_heading && ev.data.cell.heading == HEADING_WEST);
    CHECK(protocol_parse_line("LOST", &ev) && ev.type == EV_VISION_LOST);
    CHECK(protocol_parse_line("RESET\n", &ev) && ev.type == EV_CMD_RESET);
    CHECK(protocol_parse_line("AUTO_RESET\n", &ev) && ev.type == EV_CMD_AUTO_RESET);
    CHECK(protocol_parse_line("ASTEP D 900\n", &ev) && ev.type == EV_CMD_AUTO_STEP &&
          ev.data.auto_step.dir == MOVE_DIR_DOWN && ev.data.auto_step.duration_ms == 900u);
    CHECK(protocol_parse_line("ASTEP R 250", &ev) && ev.type == EV_CMD_AUTO_STEP &&
          ev.data.auto_step.dir == MOVE_DIR_RIGHT && ev.data.auto_step.duration_ms == 250u);
    CHECK(protocol_parse_line("PING", &ev) && ev.type == EV_CMD_PING);
}

static void test_parse_invalid(void)
{
    static const char *bad[] = {
        "", "\n", " ", "KEY", "KEY 12", "KEY 12345", "KEY 49a5", "KEY  4915", "KEY 4915 x",
        "key 4915", "KEY -123", "MOVE", "MOVE X", "MOVE UU", "MOVE u", "MOVE U D",
        "CELL", "CELL 1", "CELL 1 2 3", "CELL 2 1 4", "CELL 2 1 0 0", "CELL 9 9", "CELL 3 0", "CELL 0 2", "CELL -1 0",
        "CELL a b", "CELL 1000 0", "NUDGE", "NUDGE U", "ORB", "ORB 2",
        "ASTEP", "ASTEP D", "ASTEP X 900", "ASTEP D 50", "ASTEP D 5000",
        "LOST now", "RESET 1", "PING x", "HELLO", "lost",
        " KEY 4915", "KEY 4915 ", "KEY\t4915"
    };
    for (size_t i = 0; i < sizeof(bad) / sizeof(bad[0]); i++) {
        sys_event_t ev;
        bool ok = protocol_parse_line(bad[i], &ev);
        if (ok) {
            printf("  should be invalid: \"%s\"\n", bad[i]);
        }
        CHECK(!ok);
        CHECK(ev.type == EV_NONE);
    }

    /* Overlong line (no terminator within 63 chars). */
    char longline[200];
    memset(longline, 'A', sizeof(longline) - 1u);
    longline[sizeof(longline) - 1u] = '\0';
    sys_event_t ev;
    CHECK(!protocol_parse_line(longline, &ev));
    CHECK(!protocol_parse_line("KEY 4915", NULL));
    CHECK(!protocol_parse_line(NULL, &ev));
}

static void test_format(void)
{
    char b[PROTOCOL_MAX_LINE_LEN];
    CHECK(protocol_fmt_key_ok(b, sizeof b) == 7 && strcmp(b, "OK KEY\n") == 0);
    CHECK(protocol_fmt_code_invalid(b, sizeof b) > 0 && strcmp(b, "ERR CODE_INVALID\n") == 0);
    CHECK(protocol_fmt_auth(b, sizeof b, true) > 0 && strcmp(b, "AUTH 1\n") == 0);
    CHECK(protocol_fmt_auth(b, sizeof b, false) > 0 && strcmp(b, "AUTH 0\n") == 0);
    CHECK(protocol_fmt_auth_failed(b, sizeof b) > 0 && strcmp(b, "ERR AUTH_FAILED\n") == 0);
    CHECK(protocol_fmt_step_done(b, sizeof b) > 0 && strcmp(b, "STEP_DONE\n") == 0);
    CHECK(protocol_fmt_pos(b, sizeof b, 1, 2, HEADING_SOUTH) > 0 && strcmp(b, "POS 1 2 2\n") == 0);
    CHECK(protocol_fmt_pos(b, sizeof b, 0, 0, (car_heading_t)9) > 0 && strcmp(b, "POS 0 0 0\n") == 0);
    CHECK(protocol_fmt_status(b, sizeof b, VISION_SYNCED) > 0 && strcmp(b, "STATUS SYNCED\n") == 0);
    CHECK(protocol_fmt_status(b, sizeof b, VISION_DESYNC) > 0 && strcmp(b, "STATUS DESYNC\n") == 0);
    CHECK(protocol_fmt_status(b, sizeof b, VISION_NOT_VISIBLE) > 0 && strcmp(b, "STATUS NOT_VISIBLE\n") == 0);
    CHECK(protocol_fmt_win(b, sizeof b) > 0 && strcmp(b, "WIN\n") == 0);
    CHECK(protocol_fmt_state(b, sizeof b, SM_MOVING_STEP) > 0 && strcmp(b, "STATE MOVING_STEP\n") == 0);
    CHECK(protocol_fmt_state(b, sizeof b, SM_REWARD_SEQUENCE) > 0 && strcmp(b, "STATE REWARD_SEQUENCE\n") == 0);
    CHECK(protocol_fmt_state(b, sizeof b, (game_state_t)77) > 0 && strcmp(b, "STATE UNKNOWN\n") == 0);
    CHECK(protocol_fmt_pong(b, sizeof b) > 0 && strcmp(b, "PONG\n") == 0);
    CHECK(protocol_fmt_err(b, sizeof b, "BAD CMD") > 0 && strcmp(b, "ERR BAD_CMD\n") == 0);
    CHECK(protocol_fmt_err(b, sizeof b, NULL) > 0 && strcmp(b, "ERR UNKNOWN\n") == 0);
    CHECK(protocol_fmt_err(b, sizeof b, "AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA") > 0 &&
          strlen(b) < PROTOCOL_MAX_LINE_LEN);

    /* Truncation / NULL safety: return 0, never overflow. */
    char tiny[4];
    CHECK(protocol_fmt_key_ok(tiny, sizeof tiny) == 0);
    CHECK(protocol_fmt_key_ok(NULL, 10) == 0);
    CHECK(protocol_fmt_key_ok(b, 0) == 0);
}

int main(void)
{
    test_parse_valid();
    test_parse_invalid();
    test_format();
    printf("%d checks, %d failures\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
