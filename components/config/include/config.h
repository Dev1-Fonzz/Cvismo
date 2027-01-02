/* SPDX-License-Identifier: MIT */
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "esp_err.h"
#include "pair.h"

#define CV_ROLE_GATEWAY 0
#define CV_ROLE_NODE    1
#define CV_PASS_LEN     10     /* setup and recovery hotspot password */

typedef struct {
    bool provisioned;
    uint8_t role;
    uint8_t node_id;          /* 1..6 for nodes, 0 for gateway */
    char ssid[33];
    char wifi_pass[65];
    uint8_t salt[16];
    uint8_t admin_hash[32];
    uint8_t radio_key[32];    /* random pairing key (first 16 bytes), rest zero */
    uint16_t boot_count;
    /* added in 2.0 */
    uint8_t radio_channel;
    uint8_t paired;           /* a node without the gateway's code stays silent */
    uint8_t threshold;        /* detection threshold, percent of default (70..200) */
} cv_config_t;

void config_init(void);
const cv_config_t *config_get(void);
/* Unique per device, created on first boot and shown on the serial console. */
const char *config_ap_password(void);
/* pair_code: required for a node, ignored for a gateway (which makes its own). */
esp_err_t config_provision(uint8_t role, uint8_t node_id, const char *ssid, const char *wifi_pass,
                           const char *admin_pass, const char *pair_code);
/* Change only the Wi-Fi credentials; the admin password is kept. */
esp_err_t config_set_wifi(const char *ssid, const char *wifi_pass);
esp_err_t config_new_pairing(uint8_t channel);          /* gateway: new key, old packets die */
esp_err_t config_join(const char *pair_code);           /* node */
esp_err_t config_set_threshold(uint8_t percent);
bool config_check_password(const char *password);
/* False if the boot counter could not be stored: the radio must then stay silent. */
bool config_counter_ok(void);
esp_err_t config_next_counter(void);
void config_factory_reset(void);
/* Blob storage in the "store" partition (baseline, room, history, replay floors). */
esp_err_t config_save_blob(const char *key, const void *data, size_t len);
esp_err_t config_load_blob(const char *key, void *data, size_t *len);
