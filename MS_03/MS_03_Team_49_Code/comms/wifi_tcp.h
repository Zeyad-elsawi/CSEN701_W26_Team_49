#ifndef EVAL_WIFI_TCP_H
#define EVAL_WIFI_TCP_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/*
 * ============================================================================
 * Wi-Fi TCP Line Server for Pico 2 W (Contract A over TCP port 4242)
 * ============================================================================
 * Non-blocking Wi-Fi STA connect with automatic 5-second retry if the hotspot
 * is opened late or drops temporarily. Runs alongside USB-Serial.
 * ============================================================================
 */

/* Configure Wi-Fi STA, bind TCP port 4242, and start connecting asynchronously.
 * Never blocks; call wifi_tcp_poll(now_ms) periodically to handle retries & IP. */
bool wifi_tcp_start_async(const char *ssid, const char *password, uint16_t tcp_port);

/* Poll Wi-Fi link status and retry every 5 seconds if disconnected.
 * Returns true ONCE each time Wi-Fi transitions to UP with a valid IPv4. */
bool wifi_tcp_poll(uint32_t now_ms);

/* Pop one complete '\n'-stripped ASCII line received over TCP.
 * Returns true if a line was popped, false if RX queue is empty. */
bool wifi_tcp_pop_line(char *out_buf, size_t buf_size);

/* Send one null-terminated ASCII line (ending in '\n') to the connected TCP client.
 * Safe no-op if no client is currently connected. */
void wifi_tcp_send(const char *line);

/* Returns Pico's IPv4 string (e.g., "172.20.10.3") or status text. */
const char *wifi_tcp_ip_str(void);

/* Returns true if Wi-Fi is currently connected with an IPv4 address. */
bool wifi_tcp_is_up(void);

/* Returns true if a laptop TCP client is currently connected. */
bool wifi_tcp_client_connected(void);

#endif /* EVAL_WIFI_TCP_H */
