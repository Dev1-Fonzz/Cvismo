/* SPDX-License-Identifier: MIT */
#include "config.h"
#include <stdio.h>
#include <string.h>
#include "nvs_flash.h"
#include "nvs.h"
#include "esp_random.h"
#include "mbedtls/md.h"
#include "mbedtls/pkcs5.h"

#define PBKDF2_ROUNDS 4000
static cv_config_t s_cfg;
static void radio_key_from(const char *wifi_pass, const char *ssid, uint8_t out[32]);

static void derive(const char *password, const uint8_t salt[16], uint8_t out[32])
{
    mbedtls_pkcs5_pbkdf2_hmac_ext(MBEDTLS_MD_SHA256, (const uint8_t *)password,
                                  strlen(password), salt, 16, PBKDF2_ROUNDS, 32, out);
}

static esp_err_t open_partition(const char *part)
{
    esp_err_t err = nvs_flash_init_partition(part);
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase_partition(part));
        err = nvs_flash_init_partition(part);
    }
    return err;
}

void config_init(void)
{
    ESP_ERROR_CHECK(open_partition("nvs"));
    ESP_ERROR_CHECK(open_partition("store"));
    nvs_handle_t h;
    ESP_ERROR_CHECK(nvs_open("cvismo", NVS_READWRITE, &h));
    size_t len = sizeof(s_cfg);
    if (nvs_get_blob(h, "cfg", &s_cfg, &len) != ESP_OK || len != sizeof(s_cfg)) {
        memset(&s_cfg, 0, sizeof(s_cfg));
    }
    if (s_cfg.provisioned) {
        /* Boot counter keeps radio sequence numbers increasing across reboots. */
        s_cfg.boot_count++;
        radio_key_from(s_cfg.wifi_pass, s_cfg.ssid, s_cfg.radio_key);   /* migrates older keys */
        nvs_set_blob(h, "cfg", &s_cfg, sizeof(s_cfg));
        nvs_commit(h);
    }
    nvs_close(h);
}

const cv_config_t *config_get(void) { return &s_cfg; }

/* All Cvismo devices join the same Wi-Fi, so the node radio key comes from it.
   Stretched with PBKDF2: a captured radio packet must not be a cheap way to guess
   the Wi-Fi password. All devices must run the same release. */
static void radio_key_from(const char *wifi_pass, const char *ssid, uint8_t out[32])
{
    char salt[48];
    int n = snprintf(salt, sizeof(salt), "cvismo-radio:%s", ssid);
    mbedtls_pkcs5_pbkdf2_hmac_ext(MBEDTLS_MD_SHA256, (const uint8_t *)wifi_pass, strlen(wifi_pass),
                                  (const uint8_t *)salt, n, PBKDF2_ROUNDS, 32, out);
}

static esp_err_t store(const cv_config_t *c)
{
    nvs_handle_t h;
    esp_err_t err = nvs_open("cvismo", NVS_READWRITE, &h);
    if (err != ESP_OK) return err;
    err = nvs_set_blob(h, "cfg", c, sizeof(*c));
    if (err == ESP_OK) err = nvs_commit(h);
    nvs_close(h);
    if (err == ESP_OK) s_cfg = *c;
    return err;
}

esp_err_t config_set_wifi(const char *ssid, const char *wifi_pass)
{
    cv_config_t c = s_cfg;
    strlcpy(c.ssid, ssid, sizeof(c.ssid));
    strlcpy(c.wifi_pass, wifi_pass, sizeof(c.wifi_pass));
    radio_key_from(wifi_pass, ssid, c.radio_key);
    return store(&c);
}

esp_err_t config_provision(uint8_t role, uint8_t node_id, const char *ssid,
                           const char *wifi_pass, const char *admin_pass)
{
    cv_config_t c = {0};
    c.provisioned = true;
    c.role = role;
    c.node_id = node_id;
    strlcpy(c.ssid, ssid, sizeof(c.ssid));
    strlcpy(c.wifi_pass, wifi_pass, sizeof(c.wifi_pass));
    esp_fill_random(c.salt, sizeof(c.salt));
    derive(admin_pass, c.salt, c.admin_hash);
    radio_key_from(wifi_pass, ssid, c.radio_key);
    return store(&c);
}

bool config_check_password(const char *password)
{
    uint8_t hash[32], diff = 0;
    derive(password, s_cfg.salt, hash);
    for (int i = 0; i < 32; i++) diff |= hash[i] ^ s_cfg.admin_hash[i];
    return diff == 0;
}

void config_factory_reset(void)
{
    nvs_flash_erase_partition("nvs");
    nvs_flash_erase_partition("store");
}

esp_err_t config_save_blob(const char *key, const void *data, size_t len)
{
    nvs_handle_t h;
    esp_err_t err = nvs_open_from_partition("store", "blobs", NVS_READWRITE, &h);
    if (err != ESP_OK) return err;
    err = nvs_set_blob(h, key, data, len);
    if (err == ESP_OK) err = nvs_commit(h);
    nvs_close(h);
    return err;
}

esp_err_t config_load_blob(const char *key, void *data, size_t *len)
{
    nvs_handle_t h;
    esp_err_t err = nvs_open_from_partition("store", "blobs", NVS_READONLY, &h);
    if (err != ESP_OK) return err;
    err = nvs_get_blob(h, key, data, len);
    nvs_close(h);
    return err;
}
