/* SPDX-License-Identifier: MIT */
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "esp_err.h"

#define CV_ROLE_GATEWAY 0
#define CV_ROLE_NODE    1

typedef struct {
    bool provisioned;
    uint8_t role;
    uint8_t node_id;          /* 1..6 for nodes, 0 for gateway */
    char ssid[33];
    char wifi_pass[65];
    uint8_t salt[16];
    uint8_t admin_hash[32];
    uint8_t radio_key[32];
    uint16_t boot_count;
} cv_config_t;

void config_init(void);
const cv_config_t *config_get(void);
esp_err_t config_provision(uint8_t role, uint8_t node_id, const char *ssid,
                           const char *wifi_pass, const char *admin_pass);
/* Change only the Wi-Fi credentials; the admin password is kept. */
esp_err_t config_set_wifi(const char *ssid, const char *wifi_pass);
bool config_check_password(const char *password);
void config_factory_reset(void);
/* Blob storage in the "store" partition (floor plan, training, baseline). */
esp_err_t config_save_blob(const char *key, const void *data, size_t len);
esp_err_t config_load_blob(const char *key, void *data, size_t *len);
