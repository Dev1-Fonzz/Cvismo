#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "web_internal.h"
#include "config.h"
#include "net.h"
#include "hub.h"
#include "radio.h"
#include "esp_system.h"
#include "esp_timer.h"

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
    if (!cfg->provisioned || !auth_ok(req)) return web_send_json(req, j);

    char ip[16];
    net_ip_string(ip, sizeof(ip));
    cJSON_AddStringToObject(j, "role", cfg->role == CV_ROLE_GATEWAY ? "gateway" : "node");
    cJSON_AddNumberToObject(j, "nodeId", cfg->node_id);
    cJSON_AddStringToObject(j, "ip", ip);
    cJSON_AddBoolToObject(j, "wifi", net_connected());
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
        cJSON_AddNumberToObject(o, "bpm", l->bpm);
        cJSON_AddNumberToObject(o, "confidence", l->conf);
        cJSON_AddNumberToObject(o, "attenDb", l->atten_db);
        cJSON_AddNumberToObject(o, "rssi", l->rssi);
        cJSON_AddItemToArray(arr, o);
    }
    float spec[DSP_GROUPS];
    hub_get_spectrum(spec);
    cJSON_AddItemToObject(j, "spectrum", cJSON_CreateFloatArray(spec, DSP_GROUPS));
    float phys[4];
    hub_get_physics(phys);
    cJSON_AddItemToObject(j, "physics", cJSON_CreateFloatArray(phys, 4));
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
    esp_err_t err = valid ? config_provision(role, node, ssid, wpass, admin) : ESP_FAIL;
    cJSON_Delete(b);
    if (!valid) return web_error(req, "400 Bad Request", "Semak semula input (kata laluan minimum 8 aksara)");
    if (err != ESP_OK) return web_error(req, "500 Internal Server Error", "Gagal menyimpan");
    ok(req);
    vTaskDelay(pdMS_TO_TICKS(800));
    esp_restart();
    return ESP_OK;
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

void api_register(httpd_handle_t server)
{
    const httpd_uri_t routes[] = {
        { .uri = "/api/status",    .method = HTTP_GET,    .handler = status_get },
        { .uri = "/api/setup",     .method = HTTP_POST,   .handler = setup_post },
        { .uri = "/api/login",     .method = HTTP_POST,   .handler = auth_login },
        { .uri = "/api/logout",    .method = HTTP_POST,   .handler = auth_logout },
        { .uri = "/api/events",    .method = HTTP_GET,    .handler = events_get },
        { .uri = "/api/devices",   .method = HTTP_GET,    .handler = devices_get },
        { .uri = "/api/devices",   .method = HTTP_POST,   .handler = devices_post },
    };
    for (size_t i = 0; i < sizeof(routes) / sizeof(routes[0]); i++) httpd_register_uri_handler(server, &routes[i]);
}
