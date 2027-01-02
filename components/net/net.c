/* SPDX-License-Identifier: MIT */
#include "net.h"
#include "dns.h"
#include "hub.h"
#include "config.h"
#include "lwip/sockets.h"
#include <stdio.h>
#include <string.h>
#include "esp_event.h"
#include "esp_netif.h"
#include "esp_wifi.h"
#include "esp_mac.h"
#include "esp_netif_net_stack.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "lwip/etharp.h"
#include "ping/ping_sock.h"
#include "lwip/ip_addr.h"

/* 40 pings/s gives the router a steady stream of frames to measure CSI from. */
#define PING_INTERVAL_MS 20   /* up to 50 CSI frames per second */

static volatile bool s_connected;
static volatile uint8_t s_reason, s_last_reason;
static volatile uint32_t s_disconnects;
static volatile bool s_retry_wanted, s_rescue;
static bool s_had_bssid;
static uint8_t s_bssid[6];
static char s_host[24] = "cvismo";
static esp_netif_t *s_sta;
static esp_ping_handle_t s_ping;

const char *net_host_name(void) { return s_host; }

/* Tiny name server. Setup mode: captive portal (every name is us).
   Home network: answers mDNS for cvismo.local. */
static void name_task(void *arg)
{
    bool captive = arg != NULL;
    char local[32];
    snprintf(local, sizeof(local), "%s.local", s_host);
    int sock = socket(AF_INET, SOCK_DGRAM, 0), yes = 1;
    struct sockaddr_in addr = { .sin_family = AF_INET, .sin_port = htons(captive ? 53 : 5353) };
    setsockopt(sock, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(yes));
    if (sock < 0 || bind(sock, (struct sockaddr *)&addr, sizeof(addr)) != 0) {
        vTaskDelete(NULL);
        return;
    }
    static uint8_t query[512], reply[560];
    uint32_t joined = 0;
    struct timeval wait = { .tv_sec = 2 };
    setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO, &wait, sizeof(wait));
    for (;;) {
        esp_netif_ip_info_t ip = {0};
        uint32_t mine = ESP_IP4TOADDR(192, 168, 4, 1);
        if (!captive) {
            esp_netif_get_ip_info(s_sta, &ip);
            mine = ip.ip.addr;
            if (mine && mine != joined) {
                struct ip_mreq group = { .imr_multiaddr.s_addr = inet_addr("224.0.0.251"), .imr_interface.s_addr = mine };
                if (setsockopt(sock, IPPROTO_IP, IP_ADD_MEMBERSHIP, &group, sizeof(group)) == 0) joined = mine;
            }
        }
        struct sockaddr_in from;
        socklen_t from_len = sizeof(from);
        int len = recvfrom(sock, query, sizeof(query), 0, (struct sockaddr *)&from, &from_len);
        if (len <= 0 || !mine) continue;
        int out = dns_answer(query, len, reply, sizeof(reply), (const uint8_t *)&mine, captive ? NULL : local);
        if (out <= 0) continue;
        if (!captive && ntohs(from.sin_port) == 5353) {
            from.sin_addr.s_addr = inet_addr("224.0.0.251");
        }
        sendto(sock, reply, out, 0, (struct sockaddr *)&from, from_len);
    }
}

static void stop_ping(void)
{
    if (!s_ping) return;
    esp_ping_stop(s_ping);
    esp_ping_delete_session(s_ping);
    s_ping = NULL;
}

static void start_ping(const esp_ip4_addr_t *gw)
{
    stop_ping();
    esp_ping_config_t cfg = ESP_PING_DEFAULT_CONFIG();
    ip_addr_set_ip4_u32(&cfg.target_addr, gw->addr);
    cfg.count = ESP_PING_COUNT_INFINITE;
    cfg.interval_ms = PING_INTERVAL_MS;
    cfg.data_size = 8;
    cfg.timeout_ms = 200;
    esp_ping_callbacks_t cbs = {0};
    if (esp_ping_new_session(&cfg, &cbs, &s_ping) == ESP_OK) esp_ping_start(s_ping);
}

static void on_event(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    if (base == WIFI_EVENT && id == WIFI_EVENT_STA_START) {
        esp_wifi_connect();
    } else if (base == WIFI_EVENT && id == WIFI_EVENT_STA_CONNECTED) {
        const uint8_t *bssid = ((wifi_event_sta_connected_t *)data)->bssid;
        /* A different router or access point has a different channel response. */
        if (s_had_bssid && memcmp(s_bssid, bssid, 6) != 0) hub_invalidate();
        memcpy(s_bssid, bssid, 6);
        s_had_bssid = true;
    } else if (base == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED) {
        s_connected = false;
        s_reason = ((wifi_event_sta_disconnected_t *)data)->reason;
        s_last_reason = s_reason;
        s_disconnects++;
        s_retry_wanted = true;   /* the supervisor retries with a growing delay */
    } else if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP) {
        s_connected = true;
        s_reason = 0;
        start_ping(&((ip_event_got_ip_t *)data)->ip_info.gw);
    }
}

static void rescue_ap_config(wifi_config_t *ap)
{
    uint8_t mac[6];
    esp_read_mac(mac, ESP_MAC_WIFI_SOFTAP);
    memset(ap, 0, sizeof(*ap));
    snprintf((char *)ap->ap.ssid, sizeof(ap->ap.ssid), "Cvismo Radar %02X%02X", mac[4], mac[5]);
    strlcpy((char *)ap->ap.password, config_ap_password(), sizeof(ap->ap.password));
    ap->ap.authmode = WIFI_AUTH_WPA2_PSK;
    ap->ap.max_connection = 2;
    ap->ap.channel = 1;
}

/* Reconnect with back-off; if the home network stays away, open the fallback
   access point so the reason can be read and the settings fixed. */
static void supervisor_task(void *arg)
{
    int down_s = 0, wait_s = 0, delay_s = 1;
    bool ever = false;
    for (;;) {
        vTaskDelay(pdMS_TO_TICKS(1000));
        if (s_connected) {
            ever = true;
            down_s = 0;
            delay_s = 1;
            if (s_rescue) {
                esp_wifi_set_mode(WIFI_MODE_STA);
                s_rescue = false;
            }
            continue;
        }
        down_s++;
        if (!s_rescue && down_s >= (ever ? 300 : 60)) {
            wifi_config_t ap;
            rescue_ap_config(&ap);
            if (esp_wifi_set_mode(WIFI_MODE_APSTA) == ESP_OK && esp_wifi_set_config(WIFI_IF_AP, &ap) == ESP_OK)
                s_rescue = true;
        }
        if (s_retry_wanted && ++wait_s >= delay_s) {
            wait_s = 0;
            s_retry_wanted = false;
            esp_wifi_connect();
            delay_s = delay_s < 30 ? delay_s * 2 : 30;
        }
    }
}

const char *net_error_text(void)
{
    static char text[96];
    if (s_connected || !s_reason) return NULL;
    switch (s_reason) {
    case WIFI_REASON_NO_AP_FOUND:
        return "Rangkaian tidak dijumpai. Semak nama WiFi; mesti 2.4 GHz.";
    case WIFI_REASON_AUTH_FAIL:
    case WIFI_REASON_4WAY_HANDSHAKE_TIMEOUT:
    case WIFI_REASON_HANDSHAKE_TIMEOUT:
        return "Kata laluan WiFi ditolak oleh router.";
    default:
        snprintf(text, sizeof(text), "Sambungan WiFi gagal (kod %d).", s_reason);
        return text;
    }
}

bool net_recovery_ap(void) { return s_rescue; }

static void common_init(void)
{
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    wifi_init_config_t init = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&init));
    ESP_ERROR_CHECK(esp_wifi_set_storage(WIFI_STORAGE_RAM));
}

void net_start_setup_ap(void)
{
    common_init();
    esp_netif_create_default_wifi_ap();
    wifi_config_t ap = {0};
    uint8_t mac[6];
    esp_read_mac(mac, ESP_MAC_WIFI_SOFTAP);
    snprintf((char *)ap.ap.ssid, sizeof(ap.ap.ssid), "Cvismo Radar %02X%02X", mac[4], mac[5]);
    strlcpy((char *)ap.ap.password, config_ap_password(), sizeof(ap.ap.password));
    ap.ap.authmode = WIFI_AUTH_WPA2_PSK;
    ap.ap.max_connection = 2;
    ap.ap.channel = 1;
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_APSTA));   /* STA side only scans */
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_AP, &ap));
    ESP_ERROR_CHECK(esp_wifi_start());
    xTaskCreate(name_task, "dns", 3072, (void *)1, 3, NULL);
}

void net_start_station(const char *ssid, const char *password, int node_id)
{
    if (node_id > 0) snprintf(s_host, sizeof(s_host), "cvismo-%d", node_id);
    common_init();
    s_sta = esp_netif_create_default_wifi_sta();
    esp_netif_create_default_wifi_ap();   /* used only for recovery */
    esp_netif_set_hostname(s_sta, s_host);
    ESP_ERROR_CHECK(esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, on_event, NULL));
    ESP_ERROR_CHECK(esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, on_event, NULL));
    wifi_config_t sta = {0};
    memcpy(sta.sta.ssid, ssid, strnlen(ssid, sizeof(sta.sta.ssid)));
    memcpy(sta.sta.password, password, strnlen(password, sizeof(sta.sta.password)));
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &sta));
    ESP_ERROR_CHECK(esp_wifi_start());
    esp_wifi_set_ps(WIFI_PS_NONE);
    xTaskCreate(name_task, "mdns", 3072, NULL, 3, NULL);
    xTaskCreate(supervisor_task, "wifi", 3072, NULL, 3, NULL);
}

bool net_connected(void) { return s_connected; }

void net_ip_string(char *out, int len)
{
    esp_netif_ip_info_t ip = {0};
    if (s_sta) esp_netif_get_ip_info(s_sta, &ip);
    snprintf(out, len, IPSTR, IP2STR(&ip.ip));
}

void net_stats(net_stats_t *out)
{
    esp_netif_ip_info_t ip = {0};
    if (s_sta) esp_netif_get_ip_info(s_sta, &ip);
    snprintf(out->gateway, sizeof(out->gateway), IPSTR, IP2STR(&ip.gw));
    snprintf(out->netmask, sizeof(out->netmask), IPSTR, IP2STR(&ip.netmask));
    out->disconnects = s_disconnects;
    out->last_reason = s_last_reason;
}

bool net_router_bssid(uint8_t out[6])
{
    memcpy(out, s_bssid, 6);
    return s_connected;
}

/* lwIP keeps only a small ARP table, so ask in small batches and collect. */
#define SCAN_BATCH 6
static net_device_t s_found[NET_MAX_DEVICES];
static volatile int s_count;
static volatile bool s_scanning;
static uint32_t s_base;   /* first three octets, host order */
static int s_next;

static esp_err_t ask_batch(void *ctx)
{
    struct netif *n = esp_netif_get_netif_impl(s_sta);
    for (int i = 0; n && i < SCAN_BATCH && s_next < 255; i++, s_next++) {
        ip4_addr_t ip = { .addr = lwip_htonl(s_base | s_next) };
        etharp_request(n, &ip);
    }
    return ESP_OK;
}

static esp_err_t collect(void *ctx)
{
    for (size_t i = 0; i < ARP_TABLE_SIZE; i++) {
        ip4_addr_t *ip;
        struct netif *n;
        struct eth_addr *mac;
        if (!etharp_get_entry(i, &ip, &n, &mac)) continue;
        bool known = false;
        for (int k = 0; k < s_count; k++) known |= memcmp(s_found[k].mac, mac->addr, 6) == 0;
        if (known || s_count >= NET_MAX_DEVICES) continue;
        memcpy(s_found[s_count].ip, &ip->addr, 4);
        memcpy(s_found[s_count].mac, mac->addr, 6);
        s_count++;
    }
    return ESP_OK;
}

static void scan_task(void *arg)
{
    esp_netif_ip_info_t info = {0};
    esp_netif_get_ip_info(s_sta, &info);
    s_base = lwip_ntohl(info.ip.addr) & 0xffffff00u;
    for (s_next = 1; s_next < 255;) {
        esp_netif_tcpip_exec(ask_batch, NULL);
        vTaskDelay(pdMS_TO_TICKS(350));
        esp_netif_tcpip_exec(collect, NULL);
    }
    s_scanning = false;
    vTaskDelete(NULL);
}

void net_scan_start(void)
{
    if (s_scanning || !s_connected) return;
    s_scanning = true;
    s_count = 0;
    if (xTaskCreate(scan_task, "scan", 3072, NULL, 3, NULL) != pdPASS) s_scanning = false;
}

bool net_scanning(void) { return s_scanning; }

int net_devices(net_device_t out[NET_MAX_DEVICES])
{
    int n = s_count;
    memcpy(out, s_found, n * sizeof(*out));
    return n;
}

int net_wifi_list(net_ap_t out[NET_MAX_SSIDS])
{
    if (esp_wifi_scan_start(NULL, true) != ESP_OK) return 0;
    static wifi_ap_record_t found[30];
    uint16_t count = 30;
    if (esp_wifi_scan_get_ap_records(&count, found) != ESP_OK) return 0;
    int n = 0;                       /* records arrive sorted by signal */
    for (int i = 0; i < count && n < NET_MAX_SSIDS; i++) {
        bool seen = found[i].ssid[0] == 0;
        for (int k = 0; k < n; k++) seen |= strcmp(out[k].ssid, (char *)found[i].ssid) == 0;
        if (seen) continue;
        strlcpy(out[n].ssid, (char *)found[i].ssid, sizeof(out[n].ssid));
        out[n].rssi = found[i].rssi;
        out[n].channel = found[i].primary;
        out[n].secure = found[i].authmode != WIFI_AUTH_OPEN;
        n++;
    }
    return n;
}
