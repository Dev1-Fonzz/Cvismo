#pragma once
#include <stdbool.h>
#include <stdint.h>

#define CV_SETUP_AP_PASS "cvismo-setup"

void net_start_setup_ap(void);
void net_start_station(const char *ssid, const char *password);
bool net_connected(void);
void net_ip_string(char *out, int len);
bool net_router_bssid(uint8_t out[6]);

/* ARP scan of the home subnet: which devices answer on this router. */
#define NET_MAX_DEVICES 40
typedef struct { uint8_t ip[4], mac[6]; } net_device_t;
void net_scan_start(void);
bool net_scanning(void);
int  net_devices(net_device_t out[NET_MAX_DEVICES]);
