/* SPDX-License-Identifier: MIT */
#pragma once
#include <stdbool.h>
#include <stdint.h>

#define CV_SETUP_AP_PASS "cvismo-setup"

void net_start_setup_ap(void);
/* node_id 0 answers cvismo.local; nodes answer cvismo-N.local so names never clash. */
void net_start_station(const char *ssid, const char *password, int node_id);
const char *net_host_name(void);            /* without ".local" */
bool net_connected(void);
/* Why the home network is not connected (NULL when connected or not yet known). */
const char *net_error_text(void);
bool net_recovery_ap(void);                 /* fallback access point is on */
void net_ip_string(char *out, int len);
bool net_router_bssid(uint8_t out[6]);

/* ARP scan of the home subnet: which devices answer on this router. */
#define NET_MAX_DEVICES 40
typedef struct { uint8_t ip[4], mac[6]; } net_device_t;
#define NET_MAX_SSIDS 20
typedef struct { char ssid[33]; int8_t rssi; uint8_t channel; bool secure; } net_ap_t;
int  net_wifi_list(net_ap_t out[NET_MAX_SSIDS]);    /* strongest first, 2.4 GHz only */
void net_scan_start(void);
bool net_scanning(void);
int  net_devices(net_device_t out[NET_MAX_DEVICES]);

typedef struct { char gateway[16], netmask[16]; uint32_t disconnects; int last_reason; } net_stats_t;
void net_stats(net_stats_t *out);
