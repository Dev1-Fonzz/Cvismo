#include "net.h"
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
#define PING_INTERVAL_MS 25

static volatile bool s_connected;
static uint8_t s_bssid[6];
static esp_netif_t *s_sta;
static esp_ping_handle_t s_ping;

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
        memcpy(s_bssid, ((wifi_event_sta_connected_t *)data)->bssid, 6);
    } else if (base == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED) {
        s_connected = false;
        esp_wifi_connect();
    } else if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP) {
        s_connected = true;
        start_ping(&((ip_event_got_ip_t *)data)->ip_info.gw);
    }
}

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
    strlcpy((char *)ap.ap.password, CV_SETUP_AP_PASS, sizeof(ap.ap.password));
    ap.ap.authmode = WIFI_AUTH_WPA2_PSK;
    ap.ap.max_connection = 2;
    ap.ap.channel = 1;
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_AP));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_AP, &ap));
    ESP_ERROR_CHECK(esp_wifi_start());
}

void net_start_station(const char *ssid, const char *password)
{
    common_init();
    s_sta = esp_netif_create_default_wifi_sta();
    esp_netif_set_hostname(s_sta, "cvismo");
    ESP_ERROR_CHECK(esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, on_event, NULL));
    ESP_ERROR_CHECK(esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, on_event, NULL));
    wifi_config_t sta = {0};
    memcpy(sta.sta.ssid, ssid, strnlen(ssid, sizeof(sta.sta.ssid)));
    memcpy(sta.sta.password, password, strnlen(password, sizeof(sta.sta.password)));
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &sta));
    ESP_ERROR_CHECK(esp_wifi_start());
    esp_wifi_set_ps(WIFI_PS_NONE);
}

bool net_connected(void) { return s_connected; }

void net_ip_string(char *out, int len)
{
    esp_netif_ip_info_t ip = {0};
    if (s_sta) esp_netif_get_ip_info(s_sta, &ip);
    snprintf(out, len, IPSTR, IP2STR(&ip.ip));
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
