/* SPDX-License-Identifier: MIT */
#include "config.h"
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include "nvs_flash.h"
#include "nvs.h"
#include "esp_random.h"
#include "mbedtls/md.h"
#include "mbedtls/pkcs5.h"

#define PBKDF2_ROUNDS 4000
/* Releases before 2.0 stored the structure without the last fields. */
#define CONFIG_V1_SIZE offsetof(cv_config_t, radio_channel)
static cv_config_t s_cfg;
static char s_ap_pass[CV_PASS_LEN + 1];
static bool s_counter_ok;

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

static void new_pair_key(cv_config_t *c, uint8_t channel)
{
    memset(c->radio_key, 0, sizeof(c->radio_key));
    esp_fill_random(c->radio_key, PAIR_KEY_LEN);
    c->radio_channel = channel <= RADIO_CH_MAX ? channel : RADIO_CH_DEFAULT;
    c->paired = 1;
}

static void load_ap_password(nvs_handle_t h)
{
    size_t len = sizeof(s_ap_pass);
    if (nvs_get_str(h, "ap", s_ap_pass, &len) == ESP_OK && strlen(s_ap_pass) == CV_PASS_LEN) return;
    uint8_t random[CV_PASS_LEN];
    esp_fill_random(random, sizeof(random));
    pair_password(random, CV_PASS_LEN, s_ap_pass);
    nvs_set_str(h, "ap", s_ap_pass);
    nvs_commit(h);
}

/* Older releases derived the radio key from the Wi-Fi password. Replace it:
   a gateway makes a random key, a node has to be paired again. */
static void migrate(cv_config_t *c)
{
    c->threshold = 100;
    c->radio_channel = RADIO_CH_DEFAULT;
    if (c->role == CV_ROLE_GATEWAY) new_pair_key(c, RADIO_CH_DEFAULT);
    else {
        memset(c->radio_key, 0, sizeof(c->radio_key));
        c->paired = 0;
    }
}

void config_init(void)
{
    ESP_ERROR_CHECK(open_partition("nvs"));
    ESP_ERROR_CHECK(open_partition("store"));
    nvs_handle_t h;
    ESP_ERROR_CHECK(nvs_open("cvismo", NVS_READWRITE, &h));
    load_ap_password(h);
    memset(&s_cfg, 0, sizeof(s_cfg));
    /* 2.x keeps its settings under a new key and leaves the 1.x record alone, so
       rolling back to 1.x finds the device exactly as it was. */
    size_t len = sizeof(s_cfg);
    if (nvs_get_blob(h, "cfg2", &s_cfg, &len) != ESP_OK || len != sizeof(s_cfg)) {
        memset(&s_cfg, 0, sizeof(s_cfg));
        len = CONFIG_V1_SIZE;
        if (nvs_get_blob(h, "cfg", &s_cfg, &len) != ESP_OK || len != CONFIG_V1_SIZE) memset(&s_cfg, 0, sizeof(s_cfg));
        else if (s_cfg.provisioned) migrate(&s_cfg);
    }
    if (!s_cfg.threshold) s_cfg.threshold = 100;
    if (s_cfg.provisioned) {
        /* Boot counter keeps radio sequence numbers increasing across reboots. */
        s_cfg.boot_count++;
        s_counter_ok = nvs_set_blob(h, "cfg2", &s_cfg, sizeof(s_cfg)) == ESP_OK && nvs_commit(h) == ESP_OK;
    }
    nvs_close(h);
}

const cv_config_t *config_get(void) { return &s_cfg; }
const char *config_ap_password(void) { return s_ap_pass; }
bool config_counter_ok(void) { return s_counter_ok; }

static esp_err_t store(const cv_config_t *c)
{
    nvs_handle_t h;
    esp_err_t err = nvs_open("cvismo", NVS_READWRITE, &h);
    if (err != ESP_OK) return err;
    err = nvs_set_blob(h, "cfg2", c, sizeof(*c));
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
    return store(&c);
}

static bool apply_code(cv_config_t *c, const char *code)
{
    uint8_t key[PAIR_KEY_LEN], channel;
    if (!code || !pair_decode(code, key, &channel)) return false;
    memset(c->radio_key, 0, sizeof(c->radio_key));
    memcpy(c->radio_key, key, PAIR_KEY_LEN);
    c->radio_channel = channel;
    c->paired = 1;
    return true;
}

esp_err_t config_provision(uint8_t role, uint8_t node_id, const char *ssid, const char *wifi_pass,
                           const char *admin_pass, const char *pair_code)
{
    cv_config_t c = {0};
    c.provisioned = true;
    c.role = role;
    c.node_id = node_id;
    c.threshold = 100;
    strlcpy(c.ssid, ssid, sizeof(c.ssid));
    strlcpy(c.wifi_pass, wifi_pass, sizeof(c.wifi_pass));
    esp_fill_random(c.salt, sizeof(c.salt));
    derive(admin_pass, c.salt, c.admin_hash);
    if (role == CV_ROLE_GATEWAY) new_pair_key(&c, RADIO_CH_DEFAULT);
    else if (!apply_code(&c, pair_code)) return ESP_ERR_INVALID_ARG;
    return store(&c);
}

esp_err_t config_new_pairing(uint8_t channel)
{
    if (s_cfg.role != CV_ROLE_GATEWAY || channel > RADIO_CH_MAX) return ESP_ERR_INVALID_ARG;
    cv_config_t c = s_cfg;
    new_pair_key(&c, channel);
    return store(&c);
}

esp_err_t config_join(const char *pair_code)
{
    cv_config_t c = s_cfg;
    if (c.role != CV_ROLE_NODE || !apply_code(&c, pair_code)) return ESP_ERR_INVALID_ARG;
    return store(&c);
}

esp_err_t config_set_threshold(uint8_t percent)
{
    if (percent < 70 || percent > 200) return ESP_ERR_INVALID_ARG;
    cv_config_t c = s_cfg;
    c.threshold = percent;
    return store(&c);
}

esp_err_t config_next_counter(void)
{
    cv_config_t c = s_cfg;
    c.boot_count++;
    esp_err_t err = store(&c);
    s_counter_ok = err == ESP_OK;
    return err;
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
