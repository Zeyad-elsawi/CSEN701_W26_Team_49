#include "wifi_tcp.h"

#include <stdio.h>
#include <string.h>

#include "pico/cyw43_arch.h"
#include "lwip/ip4_addr.h"
#include "lwip/netif.h"
#include "lwip/pbuf.h"
#include "lwip/tcp.h"

#include "protocol.h"

#define RX_QUEUE_DEPTH  16u

static struct tcp_pcb *g_listen_pcb = NULL;
static struct tcp_pcb *g_client_pcb = NULL;

static char     g_ip_str[20] = "NO WIFI";
static char     g_rx_partial[PROTOCOL_MAX_LINE_LEN];
static size_t   g_rx_partial_len = 0u;

static char     g_rx_q[RX_QUEUE_DEPTH][PROTOCOL_MAX_LINE_LEN];
static uint8_t  g_rx_head = 0u;
static uint8_t  g_rx_tail = 0u;

static void rx_queue_push_locked(const char *line, size_t len)
{
    uint8_t next = (uint8_t)((g_rx_head + 1u) % RX_QUEUE_DEPTH);
    if (next == g_rx_tail) {
        return; /* queue full: drop newest line safely */
    }
    if (len >= PROTOCOL_MAX_LINE_LEN) {
        len = PROTOCOL_MAX_LINE_LEN - 1u;
    }
    memcpy(g_rx_q[g_rx_head], line, len);
    g_rx_q[g_rx_head][len] = '\0';
    g_rx_head = next;
}

static void close_client_locked(struct tcp_pcb *pcb)
{
    if (pcb == NULL) {
        return;
    }
    tcp_arg(pcb, NULL);
    tcp_recv(pcb, NULL);
    tcp_err(pcb, NULL);
    tcp_poll(pcb, NULL, 0);
    if (tcp_close(pcb) != ERR_OK) {
        tcp_abort(pcb);
    }
    if (g_client_pcb == pcb) {
        g_client_pcb = NULL;
        g_rx_partial_len = 0u;
    }
}

static void on_client_err(void *arg, err_t err)
{
    (void)err;
    struct tcp_pcb *pcb = (struct tcp_pcb *)arg;
    /* lwIP has already freed pcb when err callback fires */
    if (g_client_pcb == pcb) {
        g_client_pcb = NULL;
        g_rx_partial_len = 0u;
    }
}

static err_t on_client_recv(void *arg, struct tcp_pcb *tpcb, struct pbuf *p, err_t err)
{
    (void)arg;
    if (p == NULL) {
        /* Peer closed TCP connection cleanly */
        close_client_locked(tpcb);
        return ERR_OK;
    }
    if (err != ERR_OK) {
        pbuf_free(p);
        return err;
    }

    for (struct pbuf *q = p; q != NULL; q = q->next) {
        const char *data = (const char *)q->payload;
        for (u16_t i = 0; i < q->len; i++) {
            char ch = data[i];
            if (ch == '\r') {
                continue;
            }
            if (ch == '\n') {
                if (g_rx_partial_len > 0u) {
                    rx_queue_push_locked(g_rx_partial, g_rx_partial_len);
                    g_rx_partial_len = 0u;
                }
            } else if (g_rx_partial_len < PROTOCOL_MAX_LINE_LEN - 1u) {
                g_rx_partial[g_rx_partial_len++] = ch;
            } else {
                g_rx_partial_len = 0u; /* overlong line guard */
            }
        }
    }

    tcp_recved(tpcb, p->tot_len);
    pbuf_free(p);
    return ERR_OK;
}

static err_t on_client_accept(void *arg, struct tcp_pcb *newpcb, err_t err)
{
    (void)arg;
    if (err != ERR_OK || newpcb == NULL) {
        return ERR_VAL;
    }

    /* Replace any previous client so laptop reconnects always succeed immediately */
    if (g_client_pcb != NULL) {
        close_client_locked(g_client_pcb);
    }

    g_client_pcb = newpcb;
    g_rx_partial_len = 0u;
    tcp_nagle_disable(newpcb);
    tcp_arg(newpcb, newpcb);
    tcp_recv(newpcb, on_client_recv);
    tcp_err(newpcb, on_client_err);
    return ERR_OK;
}

bool wifi_tcp_init(const char *ssid, const char *password,
                   uint16_t tcp_port, uint32_t timeout_ms)
{
    if (ssid == NULL || ssid[0] == '\0' || strcmp(ssid, "YOUR_HOTSPOT_NAME") == 0) {
        snprintf(g_ip_str, sizeof(g_ip_str), "SET WIFI SSID");
        return false;
    }

    cyw43_arch_enable_sta_mode();
    /* Disable CYW43 Wi-Fi power-save so incoming ARP / TCP SYN packets are never dropped */
    cyw43_wifi_pm(&cyw43_state, cyw43_pm_value(CYW43_NO_POWERSAVE_MODE, 20, 1, 1, 1));

    int rc = cyw43_arch_wifi_connect_timeout_ms(
        ssid,
        (password != NULL) ? password : "",
        (password != NULL && password[0] != '\0') ? CYW43_AUTH_WPA2_MIXED_PSK : CYW43_AUTH_OPEN,
        timeout_ms
    );
    if (rc != 0) {
        snprintf(g_ip_str, sizeof(g_ip_str), "WIFI ERR %d", rc);
        return false;
    }

    cyw43_arch_lwip_begin();
    const ip4_addr_t *ip = netif_ip4_addr(netif_default);
    if (ip != NULL && !ip4_addr_isany_val(*ip)) {
        snprintf(g_ip_str, sizeof(g_ip_str), "%s", ip4addr_ntoa(ip));
    } else {
        snprintf(g_ip_str, sizeof(g_ip_str), "NO IP");
    }

    struct tcp_pcb *pcb = tcp_new_ip_type(IPADDR_TYPE_ANY);
    if (pcb == NULL) {
        cyw43_arch_lwip_end();
        return false;
    }
    if (tcp_bind(pcb, IP_ANY_TYPE, tcp_port) != ERR_OK) {
        tcp_close(pcb);
        cyw43_arch_lwip_end();
        return false;
    }
    g_listen_pcb = tcp_listen_with_backlog(pcb, 2);
    if (g_listen_pcb == NULL) {
        tcp_close(pcb);
        cyw43_arch_lwip_end();
        return false;
    }
    tcp_accept(g_listen_pcb, on_client_accept);
    cyw43_arch_lwip_end();

    return true;
}

bool wifi_tcp_pop_line(char *out_buf, size_t buf_size)
{
    if (out_buf == NULL || buf_size == 0u) {
        return false;
    }

    bool got = false;
    cyw43_arch_lwip_begin();
    if (g_rx_tail != g_rx_head) {
        size_t len = strlen(g_rx_q[g_rx_tail]);
        if (len >= buf_size) {
            len = buf_size - 1u;
        }
        memcpy(out_buf, g_rx_q[g_rx_tail], len);
        out_buf[len] = '\0';
        g_rx_tail = (uint8_t)((g_rx_tail + 1u) % RX_QUEUE_DEPTH);
        got = true;
    }
    cyw43_arch_lwip_end();
    return got;
}

void wifi_tcp_send(const char *line)
{
    if (line == NULL || line[0] == '\0') {
        return;
    }
    size_t len = strlen(line);

    cyw43_arch_lwip_begin();
    if (g_client_pcb != NULL && tcp_sndbuf(g_client_pcb) >= len) {
        if (tcp_write(g_client_pcb, line, (u16_t)len, TCP_WRITE_FLAG_COPY) == ERR_OK) {
            (void)tcp_output(g_client_pcb);
        }
    }
    cyw43_arch_lwip_end();
}

const char *wifi_tcp_ip_str(void)
{
    return g_ip_str;
}

bool wifi_tcp_client_connected(void)
{
    bool connected;
    cyw43_arch_lwip_begin();
    connected = (g_client_pcb != NULL);
    cyw43_arch_lwip_end();
    return connected;
}
