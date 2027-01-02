/* SPDX-License-Identifier: MIT */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "web_internal.h"
#include "config.h"
#include "env.h"
#include "fwlog.h"
#include "esp_app_desc.h"
#include "net.h"
#include "hub.h"
#include "radio.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "esp_app_desc.h"
#include "esp_chip_info.h"
#include "esp_flash.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#define GUARD(req) do { \
    if (!auth_ok(req)) return web_error(req, "401 Unauthorized", "Sila log masuk"); \
    if ((req)->method != HTTP_GET && !auth_csrf_ok(req)) \
        return web_error(req, "403 Forbidden", "Permintaan ditolak"); \
} while (0)

static esp_err_t ok(httpd_req_t *req) { return httpd_resp_sendstr(req, "{\"ok\":true}"); }

static esp_err_t status_get(httpd_req_t *req)
{
    const cv_config_t *cfg = config_get();
    cJSON *j = cJSON_CreateObject();
    cJSON_AddBoolToObject(j, "provisioned", cfg->provisioned);
    cJSON_AddBoolToObject(j, "authed", cfg->provisioned && auth_ok(req));
    const char *wifi_error = cfg->provisioned ? net_error_text() : NULL;
    if (wifi_error) cJSON_AddStringToObject(j, "wifiError", wifi_error);
    if (!cfg->provisioned || !auth_ok(req)) return web_send_json(req, j);

    char ip[16];
    net_ip_string(ip, sizeof(ip));
    cJSON_AddStringToObject(j, "role", cfg->role == CV_ROLE_GATEWAY ? "gateway" : "node");
    cJSON_AddNumberToObject(j, "nodeId", cfg->node_id);
    cJSON_AddStringToObject(j, "ip", ip);
    cJSON_AddBoolToObject(j, "wifi", net_connected());
    cJSON_AddBoolToObject(j, "recovery", net_recovery_ap());
    cJSON_AddStringToObject(j, "ssid", cfg->ssid);
    cJSON_AddStringToObject(j, "host", net_host_name());
    cJSON_AddNumberToObject(j, "api", 2);
    cJSON_AddNumberToObject(j, "threshold", cfg->threshold);
    int forced, learned;
    hub_get_learning(&forced, &learned);
    cJSON_AddNumberToObject(j, "calibrating", forced);
    cJSON_AddNumberToObject(j, "learned", learned);
    hub_quality_t q;
    hub_get_quality(&q);
    cJSON *quality = cJSON_AddObjectToObject(j, "quality");
    cJSON_AddNumberToObject(quality, "level", q.level);
    cJSON_AddNumberToObject(quality, "fps", q.fps);
    cJSON_AddNumberToObject(quality, "rssi", q.rssi);
    cJSON_AddNumberToObject(quality, "noise", q.noise);
    cJSON_AddNumberToObject(quality, "ageMs", q.age_ms);
    cJSON_AddNumberToObject(quality, "frames", q.frames);
    cJSON_AddNumberToObject(quality, "dropped", q.dropped);
    cJSON_AddNumberToObject(quality, "rejected", q.rejected);
    cJSON_AddNumberToObject(quality, "outliers", q.outliers);
    cJSON_AddNumberToObject(quality, "score", q.score);
    cJSON_AddBoolToObject(j, "radio", radio_ready());
    cJSON_AddNumberToObject(j, "uptime", esp_timer_get_time() / 1000000);
    cJSON_AddNumberToObject(j, "heap", esp_get_free_heap_size());

    hub_link_t links[HUB_LINKS];
    hub_get_links(links);
    cJSON *arr = cJSON_AddArrayToObject(j, "links");
    for (int i = 0; i < HUB_LINKS; i++) {
        if (!links[i].seen) continue;
        const hub_link_t *l = &links[i];
        cJSON *o = cJSON_CreateObject();
        cJSON_AddNumberToObject(o, "id", i);
        cJSON_AddBoolToObject(o, "presence", l->presence);
        cJSON_AddBoolToObject(o, "fall", l->fall);
        cJSON_AddBoolToObject(o, "calibrated", l->calibrated);
        cJSON_AddNumberToObject(o, "activity", l->activity);
        cJSON_AddNumberToObject(o, "entity", l->entity);
        cJSON_AddNumberToObject(o, "motion", l->motion);
        cJSON_AddNumberToObject(o, "noise", l->noise);
        cJSON_AddNumberToObject(o, "bpm", l->bpm);
        cJSON_AddNumberToObject(o, "confidence", l->conf);
        cJSON_AddNumberToObject(o, "attenDb", l->atten_db);
        cJSON_AddNumberToObject(o, "rssi", l->rssi);
        if (i == 0) {
            cJSON_AddNumberToObject(o, "anomaly", l->anomaly);
            cJSON_AddNumberToObject(o, "certainty", l->certainty);
        }
        cJSON_AddItemToArray(arr, o);
    }
    float spec[DSP_GROUPS];
    hub_get_spectrum(spec);
    cJSON_AddItemToObject(j, "spectrum", cJSON_CreateFloatArray(spec, DSP_GROUPS));
    float phys[HUB_PHYSICS];
    hub_get_physics(phys);
    cJSON_AddItemToObject(j, "physics", cJSON_CreateFloatArray(phys, HUB_PHYSICS));
    int hours[24];
    hub_get_hours(hours);
    cJSON_AddItemToObject(j, "hours", cJSON_CreateIntArray(hours, 24));
    return web_send_json(req, j);
}

static const char *text_field(const cJSON *body, const char *name, size_t min, size_t max)
{
    const cJSON *v = cJSON_GetObjectItem(body, name);
    if (!cJSON_IsString(v)) return NULL;
    size_t n = strlen(v->valuestring);
    return n >= min && n <= max ? v->valuestring : NULL;
}

static bool int_field(const cJSON *body, const char *name, int min, int max, int *out)
{
    const cJSON *v = cJSON_GetObjectItem(body, name);
    if (!cJSON_IsNumber(v) || v->valuedouble < min || v->valuedouble > max) return false;
    *out = v->valueint;
    return true;
}

static esp_err_t setup_post(httpd_req_t *req)
{
    if (config_get()->provisioned) return web_error(req, "409 Conflict", "Peranti sudah disediakan");
    if (!auth_csrf_ok(req)) return web_error(req, "403 Forbidden", "Permintaan ditolak");
    cJSON *b = web_read_json(req, 512);
    const char *ssid = text_field(b, "ssid", 1, 32);
    const char *wpass = text_field(b, "wifiPassword", 8, 63);
    const char *admin = text_field(b, "adminPassword", 8, 64);
    int role = 0, node = 0;
    bool valid = ssid && wpass && admin && int_field(b, "role", 0, 1, &role)
                 && int_field(b, "nodeId", 0, HUB_LINKS - 1, &node)
                 && (role == CV_ROLE_GATEWAY ? node == 0 : node >= 1);
    const char *code = text_field(b, "pairCode", 29, 40);
    esp_err_t err = valid ? config_provision(role, node, ssid, wpass, admin, code) : ESP_FAIL;
    cJSON_Delete(b);
    if (!valid) return web_error(req, "400 Bad Request", "Semak semula input (kata laluan minimum 8 aksara)");
    if (err == ESP_ERR_INVALID_ARG) return web_error(req, "400 Bad Request", "Kod pasangan tidak sah");
    if (err != ESP_OK) return web_error(req, "500 Internal Server Error", "Gagal menyimpan");
    ok(req);
    vTaskDelay(pdMS_TO_TICKS(800));
    esp_restart();
    return ESP_OK;
}

/* Nearby networks. Open before setup; needs a session afterwards. */
static esp_err_t scan_get(httpd_req_t *req)
{
    if (config_get()->provisioned && !auth_ok(req)) return web_error(req, "401 Unauthorized", "Sila log masuk");
    static net_ap_t found[NET_MAX_SSIDS];
    int n = net_wifi_list(found);
    cJSON *arr = cJSON_CreateArray();
    for (int i = 0; i < n; i++) {
        cJSON *o = cJSON_CreateObject();
        cJSON_AddStringToObject(o, "ssid", found[i].ssid);
        cJSON_AddNumberToObject(o, "rssi", found[i].rssi);
        cJSON_AddNumberToObject(o, "channel", found[i].channel);
        cJSON_AddBoolToObject(o, "secure", found[i].secure);
        cJSON_AddItemToArray(arr, o);
    }
    return web_send_json(req, arr);
}

/* Raw frames for live graphs and recording, streamed so no large buffer is needed. */
static esp_err_t csi_get(httpd_req_t *req)
{
    GUARD(req);
    char query[32], value[16];
    uint32_t since = 0;
    if (httpd_req_get_url_query_str(req, query, sizeof(query)) == ESP_OK
        && httpd_query_key_value(query, "since", value, sizeof(value)) == ESP_OK)
        since = strtoul(value, NULL, 10);
    httpd_resp_set_type(req, "application/json");
    httpd_resp_set_hdr(req, "Cache-Control", "no-store");
    httpd_resp_sendstr_chunk(req, "{\"frames\":[");
    static const char HEX[] = "0123456789abcdef";
    hub_frame_t f;
    char row[2 * HUB_IQ + 64];
    for (int n = 0; n < HUB_FRAMES && hub_frame_after(since, &f); n++) {
        int len = snprintf(row, sizeof(row), "%s[%lu,%lu,%d,%d,\"", n ? "," : "",
                           (unsigned long)f.seq, (unsigned long)f.ms, f.rssi, f.noise);
        for (int i = 0; i < HUB_IQ; i++) {
            row[len++] = HEX[f.iq[i] >> 4];
            row[len++] = HEX[f.iq[i] & 15];
        }
        memcpy(row + len, "\"]", 3);
        if (httpd_resp_sendstr_chunk(req, row) != ESP_OK) return ESP_FAIL;
        since = f.seq + 1;
    }
    snprintf(row, sizeof(row), "],\"next\":%lu}", (unsigned long)since);
    httpd_resp_sendstr_chunk(req, row);
    return httpd_resp_sendstr_chunk(req, NULL);
}

static esp_err_t calibrate_post(httpd_req_t *req)
{
    GUARD(req);
    hub_calibrate(60);
    return ok(req);
}

static esp_err_t wifi_post(httpd_req_t *req)
{
    GUARD(req);
    cJSON *b = web_read_json(req, 256);
    const char *ssid = text_field(b, "ssid", 1, 32);
    const char *pass = text_field(b, "wifiPassword", 8, 63);
    bool valid = ssid && pass;
    esp_err_t err = valid ? config_set_wifi(ssid, pass) : ESP_FAIL;
    cJSON_Delete(b);
    if (!valid) return web_error(req, "400 Bad Request", "Semak nama dan kata laluan WiFi (minimum 8 aksara)");
    if (err != ESP_OK) return web_error(req, "500 Internal Server Error", "Gagal menyimpan");
    hub_forget_baseline();
    ok(req);
    vTaskDelay(pdMS_TO_TICKS(800));
    esp_restart();
    return ESP_OK;
}

static const char *reset_text(void)
{
    switch (esp_reset_reason()) {
    case ESP_RST_POWERON: return "Dihidupkan";
    case ESP_RST_SW: return "Dimulakan semula";
    case ESP_RST_PANIC: return "Ralat perisian";
    case ESP_RST_INT_WDT: case ESP_RST_TASK_WDT: case ESP_RST_WDT: return "Watchdog";
    case ESP_RST_BROWNOUT: return "Voltan jatuh";
    default: return "Lain";
    }
}

/* Hardware facts read from the running chip, and the radio measurements. */
static esp_err_t system_get(httpd_req_t *req)
{
    GUARD(req);
    cJSON *j = cJSON_CreateObject();
    esp_chip_info_t chip;
    esp_chip_info(&chip);
    uint32_t flash = 0;
    esp_flash_get_size(NULL, &flash);
    cJSON_AddStringToObject(j, "version", esp_app_get_description()->version);
    cJSON_AddStringToObject(j, "chip", CONFIG_IDF_TARGET);
    cJSON_AddNumberToObject(j, "cores", chip.cores);
    cJSON_AddNumberToObject(j, "revision", chip.revision);
    cJSON_AddNumberToObject(j, "cpuMhz", CONFIG_ESP_DEFAULT_CPU_FREQ_MHZ);
    cJSON_AddNumberToObject(j, "flash", flash);
    cJSON_AddNumberToObject(j, "minHeap", esp_get_minimum_free_heap_size());
    cJSON_AddStringToObject(j, "reset", reset_text());
    wifi_ap_record_t ap;
    if (esp_wifi_sta_get_ap_info(&ap) == ESP_OK) {
        char bssid[18];
        snprintf(bssid, sizeof(bssid), "%02x:%02x:%02x:%02x:%02x:%02x", ap.bssid[0], ap.bssid[1],
                 ap.bssid[2], ap.bssid[3], ap.bssid[4], ap.bssid[5]);
        cJSON_AddStringToObject(j, "bssid", bssid);
        cJSON_AddNumberToObject(j, "channel", ap.primary);
    }
    uint8_t percent[NRF24_CHANNELS];
    uint32_t sweeps;
    if (radio_spectrum(percent, &sweeps)) {
        cJSON *arr = cJSON_AddArrayToObject(j, "spectrum");
        for (int i = 0; i < NRF24_CHANNELS; i++) cJSON_AddItemToArray(arr, cJSON_CreateNumber(percent[i]));
        cJSON_AddNumberToObject(j, "sweeps", sweeps);
    }
    radio_node_t nodes[RADIO_NODES];
    radio_nodes(nodes);
    cJSON *list = cJSON_AddArrayToObject(j, "nodes");
    for (int i = 1; i < RADIO_NODES; i++) {
        if (nodes[i].age_s < 0) continue;
        cJSON *o = cJSON_CreateObject();
        cJSON_AddNumberToObject(o, "id", i);
        cJSON_AddNumberToObject(o, "received", nodes[i].received);
        cJSON_AddNumberToObject(o, "lost", nodes[i].lost);
        cJSON_AddNumberToObject(o, "fps", nodes[i].fps);
        cJSON_AddNumberToObject(o, "retries", nodes[i].retries);
        cJSON_AddNumberToObject(o, "failed", nodes[i].failed);
        cJSON_AddNumberToObject(o, "age", nodes[i].age_s);
        cJSON_AddItemToArray(list, o);
    }
    net_stats_t ns;
    net_stats(&ns);
    cJSON *net = cJSON_AddObjectToObject(j, "network");
    cJSON_AddStringToObject(net, "gateway", ns.gateway);
    cJSON_AddStringToObject(net, "netmask", ns.netmask);
    cJSON_AddNumberToObject(net, "disconnects", ns.disconnects);
    cJSON_AddNumberToObject(net, "lastReason", ns.last_reason);
    radio_status_t rs;
    radio_status(&rs);
    cJSON *radio = cJSON_AddObjectToObject(j, "radioStatus");
    cJSON_AddBoolToObject(radio, "ready", rs.ready);
    cJSON_AddNumberToObject(radio, "channel", rs.channel);
    cJSON_AddNumberToObject(radio, "sent", rs.sent);
    cJSON_AddNumberToObject(radio, "failed", rs.failed);
    cJSON_AddNumberToObject(radio, "refused", rs.refused);
    web_add_diagnostics(j);
    return web_send_json(req, j);
}

static esp_err_t env_get(httpd_req_t *req)
{
    GUARD(req);
    char *text = malloc(ENV_MAX_BYTES + 1);
    if (!text) return web_error(req, "500 Internal Server Error", "Memori tidak cukup");
    size_t len = ENV_MAX_BYTES;
    if (config_load_blob("env", text, &len) != ESP_OK) len = 0;
    text[len] = 0;
    httpd_resp_set_type(req, "application/json");
    httpd_resp_set_hdr(req, "Cache-Control", "no-store");
    esp_err_t err = httpd_resp_sendstr(req, len ? text : "null");
    free(text);
    return err;
}

/* Written to flash only when the user presses save. */
static esp_err_t env_post(httpd_req_t *req)
{
    GUARD(req);
    cJSON *body = web_read_json(req, ENV_MAX_BYTES);
    char *raw = body ? cJSON_PrintUnformatted(body) : NULL;
    cJSON_Delete(body);
    char *clean = env_sanitise(raw);
    free(raw);
    if (!clean) return web_error(req, "400 Bad Request", "Konfigurasi persekitaran tidak sah atau terlalu besar");
    esp_err_t err = config_save_blob("env", clean, strlen(clean));
    free(clean);
    return err == ESP_OK ? ok(req) : web_error(req, "500 Internal Server Error", "Gagal menyimpan");
}

static esp_err_t events_get(httpd_req_t *req)
{
    GUARD(req);
    hub_event_t ev[HUB_EVENTS];
    int n = hub_events(ev);
    cJSON *j = cJSON_CreateObject();
    cJSON_AddNumberToObject(j, "now", esp_timer_get_time() / 1000000);
    cJSON *arr = cJSON_AddArrayToObject(j, "events");
    for (int i = 0; i < n; i++) {
        int row[3] = { ev[i].uptime_s, ev[i].node, ev[i].type };
        cJSON_AddItemToArray(arr, cJSON_CreateIntArray(row, 3));
    }
    return web_send_json(req, j);
}

static esp_err_t devices_get(httpd_req_t *req)
{
    GUARD(req);
    static net_device_t found[NET_MAX_DEVICES];
    int n = net_devices(found);
    cJSON *j = cJSON_CreateObject();
    cJSON_AddBoolToObject(j, "scanning", net_scanning());
    cJSON *arr = cJSON_AddArrayToObject(j, "devices");
    for (int i = 0; i < n; i++) {
        char ip[16], mac[18];
        snprintf(ip, sizeof(ip), "%d.%d.%d.%d", found[i].ip[0], found[i].ip[1], found[i].ip[2], found[i].ip[3]);
        const uint8_t *m = found[i].mac;
        snprintf(mac, sizeof(mac), "%02X:%02X:%02X:%02X:%02X:%02X", m[0], m[1], m[2], m[3], m[4], m[5]);
        cJSON *o = cJSON_CreateObject();
        cJSON_AddStringToObject(o, "ip", ip);
        cJSON_AddStringToObject(o, "mac", mac);
        cJSON_AddItemToArray(arr, o);
    }
    return web_send_json(req, j);
}

static esp_err_t devices_post(httpd_req_t *req)
{
    GUARD(req);
    net_scan_start();
    return ok(req);
}

/* ---- pairing, settings and firmware information ---- */
static esp_err_t pair_get(httpd_req_t *req)
{
    GUARD(req);
    const cv_config_t *cfg = config_get();
    cJSON *j = cJSON_CreateObject();
    cJSON_AddStringToObject(j, "role", cfg->role == CV_ROLE_GATEWAY ? "gateway" : "node");
    cJSON_AddBoolToObject(j, "paired", cfg->paired);
    cJSON_AddNumberToObject(j, "channel", cfg->radio_channel);
    cJSON_AddStringToObject(j, "apPassword", config_ap_password());
    if (cfg->role == CV_ROLE_GATEWAY) {
        char code[PAIR_CODE_LEN];
        pair_encode(cfg->radio_key, cfg->radio_channel, code);
        cJSON_AddStringToObject(j, "code", code);
    }
    return web_send_json(req, j);
}

/* Gateway: {"channel": n} makes a new key. Node: {"code": "..."} joins. */
static esp_err_t pair_post(httpd_req_t *req)
{
    GUARD(req);
    cJSON *b = web_read_json(req, 256);
    esp_err_t err = ESP_ERR_INVALID_ARG;
    int channel;
    if (config_get()->role == CV_ROLE_GATEWAY) {
        if (int_field(b, "channel", 0, RADIO_CH_MAX, &channel)) {
            const uint32_t zero[7] = {0};          /* a new key makes every old packet useless */
            err = config_new_pairing(channel);
            if (err == ESP_OK) err = config_save_blob("replay", zero, sizeof(zero));
        }
    } else {
        const char *code = text_field(b, "code", 29, 40);
        if (code) err = config_join(code);
    }
    cJSON_Delete(b);
    if (err == ESP_ERR_INVALID_ARG) return web_error(req, "400 Bad Request", "Kod pasangan tidak sah");
    if (err != ESP_OK) return web_error(req, "500 Internal Server Error", "Gagal menyimpan");
    ok(req);
    vTaskDelay(pdMS_TO_TICKS(800));
    esp_restart();
    return ESP_OK;
}

static esp_err_t settings_post(httpd_req_t *req)
{
    GUARD(req);
    cJSON *b = web_read_json(req, 128);
    int threshold;
    bool valid = int_field(b, "threshold", 70, 200, &threshold);
    cJSON_Delete(b);
    if (!valid) return web_error(req, "400 Bad Request", "Nilai ambang di luar julat");
    if (config_set_threshold(threshold) != ESP_OK) return web_error(req, "500 Internal Server Error", "Gagal menyimpan");
    hub_set_threshold(threshold);
    return ok(req);
}

#define MANIFEST_MAX 200
/* Only a plain https address is stored: it also goes into a response header. */
static bool manifest_valid(const char *url)
{
    if (!*url) return true;
    if (strncmp(url, "https://", 8) != 0 || !url[8] || url[8] == '/') return false;
    for (const char *c = url; *c; c++)
        if (*c <= ' ' || *c > '~' || strchr("\"'<>;,\\`", *c)) return false;
    return true;
}

static void manifest_load(char out[MANIFEST_MAX + 1])
{
    size_t len = MANIFEST_MAX;
    if (config_load_blob("manifest", out, &len) != ESP_OK) len = 0;
    out[len] = 0;
    if (!manifest_valid(out)) out[0] = 0;
}

void web_manifest_origin(char *out, size_t len)
{
    char url[MANIFEST_MAX + 1];
    manifest_load(url);
    out[0] = 0;
    if (!*url) return;
    size_t n = 8 + strcspn(url + 8, "/?#");
    if (n >= len) return;
    memcpy(out, url, n);
    out[n] = 0;
}

static esp_err_t firmware_get(httpd_req_t *req)
{
    GUARD(req);
    cJSON *j = cJSON_CreateObject();
    const esp_app_desc_t *app = esp_app_get_description();
    cJSON_AddStringToObject(j, "version", app->version);
    cJSON_AddStringToObject(j, "idf", app->idf_ver);
    char id[17], url[MANIFEST_MAX + 1];
    cJSON_AddBoolToObject(j, "signatureRequired", web_ota_key_id(id));
    cJSON_AddStringToObject(j, "keyId", id);
    manifest_load(url);
    cJSON_AddStringToObject(j, "manifestUrl", url);
    web_add_firmware(j);
    static fw_entry_t entries[FWLOG_MAX];
    int n = fwlog_read(entries);
    static const char *const RESULTS[] = { "", "pending", "confirmed", "rejected", "rolledback" };
    cJSON *list = cJSON_AddArrayToObject(j, "history");
    for (int i = 0; i < n; i++) {
        cJSON *o = cJSON_CreateObject();
        cJSON_AddStringToObject(o, "version", entries[i].version);
        cJSON_AddStringToObject(o, "result", RESULTS[entries[i].result <= 4 ? entries[i].result : 0]);
        cJSON_AddStringToObject(o, "reason", entries[i].reason);
        cJSON_AddNumberToObject(o, "time", entries[i].when);
        cJSON_AddItemToArray(list, o);
    }
    return web_send_json(req, j);
}

static esp_err_t firmware_post(httpd_req_t *req)
{
    GUARD(req);
    cJSON *b = web_read_json(req, 300);
    const char *url = text_field(b, "manifestUrl", 0, MANIFEST_MAX);
    bool valid = url && manifest_valid(url);
    esp_err_t err = valid ? config_save_blob("manifest", url, strlen(url) + 1) : ESP_FAIL;
    cJSON_Delete(b);
    if (!valid) return web_error(req, "400 Bad Request", "Alamat mesti bermula dengan https://");
    return err == ESP_OK ? ok(req) : web_error(req, "500 Internal Server Error", "Gagal menyimpan");
}

void api_register(httpd_handle_t server)
{
    const httpd_uri_t routes[] = {
        { .uri = "/api/status",    .method = HTTP_GET,    .handler = status_get },
        { .uri = "/api/setup",     .method = HTTP_POST,   .handler = setup_post },
        { .uri = "/api/login",     .method = HTTP_POST,   .handler = auth_login },
        { .uri = "/api/logout",    .method = HTTP_POST,   .handler = auth_logout },
        { .uri = "/api/scan",      .method = HTTP_GET,    .handler = scan_get },
        { .uri = "/api/csi",       .method = HTTP_GET,    .handler = csi_get },
        { .uri = "/api/system",    .method = HTTP_GET,    .handler = system_get },
        { .uri = "/api/ota",       .method = HTTP_POST,   .handler = web_ota_post },
        { .uri = "/api/calibrate", .method = HTTP_POST,   .handler = calibrate_post },
        { .uri = "/api/wifi",      .method = HTTP_POST,   .handler = wifi_post },
        { .uri = "/api/env",       .method = HTTP_GET,    .handler = env_get },
        { .uri = "/api/pair",      .method = HTTP_GET,    .handler = pair_get },
        { .uri = "/api/pair",      .method = HTTP_POST,   .handler = pair_post },
        { .uri = "/api/settings",  .method = HTTP_POST,   .handler = settings_post },
        { .uri = "/api/firmware",  .method = HTTP_GET,    .handler = firmware_get },
        { .uri = "/api/firmware",  .method = HTTP_POST,   .handler = firmware_post },
        { .uri = "/api/env",       .method = HTTP_POST,   .handler = env_post },
        { .uri = "/api/events",    .method = HTTP_GET,    .handler = events_get },
        { .uri = "/api/devices",   .method = HTTP_GET,    .handler = devices_get },
        { .uri = "/api/devices",   .method = HTTP_POST,   .handler = devices_post },
    };
    for (size_t i = 0; i < sizeof(routes) / sizeof(routes[0]); i++) httpd_register_uri_handler(server, &routes[i]);
}
