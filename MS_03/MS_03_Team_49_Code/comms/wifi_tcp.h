#ifndef EVAL_WIFI_TCP_H
#define EVAL_WIFI_TCP_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/*
 * ============================================================================
 * Wi-Fi TCP Line Server for Pico 2 W (Contract A over TCP port 4242)
 * ============================================================================
 * Runs alongside USB-Serial so Evaluation/laptop_web/app.py can connect
 * wirelessly (--host <pico-ip>) OR wired (--port COM5) with the same .uf2.
 * ============================================================================
 */

/* Connect to Wi-Fi STA and start listening on tcp_port.
 * Returns true if Wi-Fi connected and TCP server started, false otherwise
 * (non-fatal: USB-Serial continues working even if Wi-Fi is unavailable). */
bool wifi_tcp_init(const char *ssid, const char *password,
                   uint16_t tcp_port, uint32_t timeout_ms);

/* Pop one complete '\n'-stripped ASCII line received over TCP.
 * Returns true if a line was popped, false if RX queue is empty. */
bool wifi_tcp_pop_line(char *out_buf, size_t buf_size);

/* Send one null-terminated ASCII line (ending in '\n') to the connected TCP client.
 * Safe no-op if no client is currently connected. */
void wifi_tcp_send(const char *line);

/* Returns Pico's IPv4 string (e.g., "192.168.43.50") or "NO WIFI". */
const char *wifi_tcp_ip_str(void);

/* Returns true if a laptop TCP client is currently connected. */
bool wifi_tcp_client_connected(void);

#endif /* EVAL_WIFI_TCP_H */
