#pragma once
#include <stdint.h>
typedef struct { uint8_t bssid[6], primary; } wifi_ap_record_t;
static inline int esp_wifi_sta_get_ap_info(wifi_ap_record_t *a) { (void)a; return -1; }
