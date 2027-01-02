/* SPDX-License-Identifier: MIT
   Runs the real api.c, auth.c and env.c against a fake HTTP server: every route's
   authorisation, the login lockout and input validation. Not a network test. */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include "web_internal.h"
#include "config.h"
#include "net.h"
#include "hub.h"
#include "radio.h"
#include "env.h"
#include "fwlog.h"

static httpd_uri_t routes[48];
static int route_count, provisions, wifi_changes, calibrations;
static int64_t now_us = 1000000;
static cv_config_t cfg = { .provisioned = true, .ssid = "Rumah" };
static struct { char key[12]; char data[ENV_MAX_BYTES + 1]; size_t len; } blobs[8];
static int pairings, joins, threshold_set;
static char joined_code[48];
static size_t blob_find(const char *k, bool make)
{
    size_t i = 0;
    while (i < 8 && blobs[i].key[0] && strcmp(blobs[i].key, k)) i++;
    assert(i < 8);
    if (make) snprintf(blobs[i].key, sizeof(blobs[i].key), "%s", k);
    return i;
}

/* ---- fake platform ---- */
int64_t esp_timer_get_time(void) { return now_us; }
uint32_t esp_random(void) { static uint32_t x = 2463534242u; x ^= x << 13; x ^= x >> 17; x ^= x << 5; return x; }
size_t httpd_req_get_hdr_value_len(httpd_req_t *r, const char *n) { return r->csrf && !strcasecmp(n, "X-Cvismo") ? 1 : 0; }
esp_err_t httpd_req_get_cookie_val(httpd_req_t *r, const char *n, char *out, size_t *len)
{
    if (!r->cookie || strcmp(n, "sid")) return ESP_FAIL;
    snprintf(out, *len, "%s", r->cookie);
    return ESP_OK;
}
esp_err_t httpd_resp_set_hdr(httpd_req_t *r, const char *n, const char *v)
{
    if (!strcmp(n, "Set-Cookie")) snprintf(r->set_cookie, sizeof(r->set_cookie), "%s", v);
    return ESP_OK;
}
esp_err_t httpd_resp_set_type(httpd_req_t *r, const char *t) { (void)r; (void)t; return ESP_OK; }
esp_err_t httpd_resp_sendstr_chunk(httpd_req_t *r, const char *s)
{
    if (s) r->out_len += snprintf(r->out + r->out_len, sizeof(r->out) - r->out_len, "%s", s);
    return ESP_OK;
}
esp_err_t httpd_resp_sendstr(httpd_req_t *r, const char *s) { return httpd_resp_sendstr_chunk(r, s); }
esp_err_t httpd_req_get_url_query_str(httpd_req_t *r, char *out, size_t len)
{
    if (!r->query) return ESP_FAIL;
    snprintf(out, len, "%s", r->query);
    return ESP_OK;
}
esp_err_t httpd_query_key_value(const char *q, const char *key, char *out, size_t len)
{
    size_t k = strlen(key);
    if (strncmp(q, key, k) || q[k] != '=') return ESP_FAIL;
    snprintf(out, len, "%s", q + k + 1);
    return ESP_OK;
}
esp_err_t httpd_register_uri_handler(httpd_handle_t s, const httpd_uri_t *u) { (void)s; routes[route_count++] = *u; return ESP_OK; }

cJSON *web_read_json(httpd_req_t *r, int max)
{
    if (!r->body || (int)strlen(r->body) > max || !json_shallow(r->body)) return NULL;
    return cJSON_Parse(r->body);
}
esp_err_t web_send_json(httpd_req_t *r, cJSON *j)
{
    char *t = cJSON_PrintUnformatted(j);
    cJSON_Delete(j);
    httpd_resp_sendstr(r, t);
    free(t);
    return ESP_OK;
}
esp_err_t web_error(httpd_req_t *r, const char *status, const char *message)
{
    snprintf(r->status, sizeof(r->status), "%s", status);
    return httpd_resp_sendstr(r, message);
}
esp_err_t web_ota_post(httpd_req_t *r) { return auth_ok(r) && auth_csrf_ok(r) ? ESP_OK : web_error(r, "401", ""); }
void web_add_diagnostics(cJSON *j) { (void)j; }

const cv_config_t *config_get(void) { return &cfg; }
bool config_check_password(const char *p) { return !strcmp(p, "rahsia-admin"); }
esp_err_t config_provision(uint8_t a, uint8_t b, const char *c, const char *d, const char *e, const char *f)
{ (void)a; (void)b; (void)c; (void)d; (void)e; (void)f; provisions++; return ESP_OK; }
esp_err_t config_set_wifi(const char *s, const char *p) { (void)s; (void)p; wifi_changes++; return ESP_OK; }
const char *config_ap_password(void) { return "ABCD234567"; }
esp_err_t config_new_pairing(uint8_t ch) { cfg.radio_channel = ch; pairings++; return ESP_OK; }
esp_err_t config_join(const char *code)
{
    uint8_t key[PAIR_KEY_LEN], ch;
    if (!pair_decode(code, key, &ch)) return ESP_ERR_INVALID_ARG;
    snprintf(joined_code, sizeof(joined_code), "%s", code);
    joins++;
    return ESP_OK;
}
esp_err_t config_set_threshold(uint8_t pct) { cfg.threshold = pct; return ESP_OK; }
esp_err_t config_save_blob(const char *k, const void *d, size_t n)
{ size_t i = blob_find(k, true); assert(n <= sizeof(blobs[i].data)); memcpy(blobs[i].data, d, n); blobs[i].len = n; return ESP_OK; }
esp_err_t config_load_blob(const char *k, void *d, size_t *n)
{
    size_t i = blob_find(k, false);
    if (!blobs[i].len || blobs[i].len > *n) return ESP_FAIL;
    memcpy(d, blobs[i].data, blobs[i].len);
    *n = blobs[i].len;
    return ESP_OK;
}
void hub_set_threshold(int pct) { threshold_set = pct; }
void radio_status(radio_status_t *o) { memset(o, 0, sizeof(*o)); }
void web_add_firmware(cJSON *j) { cJSON_AddStringToObject(j, "slot", "ota_0"); }
bool web_ota_key_id(char out[17]) { snprintf(out, 17, "0123456789abcdef"); return true; }

bool net_connected(void) { return true; }
const char *net_error_text(void) { return NULL; }
bool net_recovery_ap(void) { return false; }
const char *net_host_name(void) { return "cvismo"; }
void net_ip_string(char *o, int n) { snprintf(o, n, "192.168.1.2"); }
int net_wifi_list(net_ap_t o[NET_MAX_SSIDS]) { (void)o; return 0; }
void net_scan_start(void) {}
bool net_scanning(void) { return false; }
int net_devices(net_device_t o[NET_MAX_DEVICES]) { (void)o; return 0; }
void net_stats(net_stats_t *o) { memset(o, 0, sizeof(*o)); }
void hub_get_links(hub_link_t o[HUB_LINKS]) { memset(o, 0, sizeof(hub_link_t) * HUB_LINKS); }
void hub_get_spectrum(float o[DSP_GROUPS]) { memset(o, 0, sizeof(float) * DSP_GROUPS); }
void hub_get_physics(float o[HUB_PHYSICS]) { memset(o, 0, sizeof(float) * HUB_PHYSICS); }
void hub_get_hours(int o[24]) { memset(o, 0, sizeof(int) * 24); }
void hub_get_quality(hub_quality_t *q) { memset(q, 0, sizeof(*q)); }
void hub_get_learning(int *a, int *b) { *a = *b = 0; }
int hub_events(hub_event_t o[HUB_EVENTS]) { (void)o; return 0; }
bool hub_frame_after(uint32_t since, hub_frame_t *o)
{ if (since >= 3) return false; memset(o, 0, sizeof(*o)); o->seq = since; o->iq[0] = 0xAB; return true; }
void hub_calibrate(int s) { (void)s; calibrations++; }
void hub_forget_baseline(void) {}
bool radio_ready(void) { return false; }
bool radio_spectrum(uint8_t p[NRF24_CHANNELS], uint32_t *s) { (void)p; (void)s; return false; }
void radio_nodes(radio_node_t o[RADIO_NODES]) { for (int i = 0; i < RADIO_NODES; i++) o[i].age_s = -1; }

/* ---- tests ---- */
static httpd_req_t req;
static httpd_req_t *call(int method, const char *uri, const char *body, const char *cookie, int csrf)
{
    for (int i = 0; i < route_count; i++) {
        if (routes[i].method != method || strcmp(routes[i].uri, uri)) continue;
        memset(&req, 0, sizeof(req));
        req.method = method;
        req.body = body;
        req.content_len = body ? strlen(body) : 0;
        req.cookie = cookie;
        req.csrf = csrf;
        routes[i].handler(&req);
        return &req;
    }
    assert(!"route missing");
    return NULL;
}
static int status(const httpd_req_t *r) { return r->status[0] ? atoi(r->status) : 200; }

int main(void)
{
    api_register(NULL);
    /* every route except these needs a session */
    for (int i = 0; i < route_count; i++) {
        const char *u = routes[i].uri;
        if (!strcmp(u, "/api/status") || !strcmp(u, "/api/login") || !strcmp(u, "/api/logout") || !strcmp(u, "/api/setup")) continue;
        int s = status(call(routes[i].method, u, "{}", NULL, 1));
        assert(s == 401);
        assert(status(call(routes[i].method, u, "{}", "00000000000000000000000000000000", 1)) == 401);
    }
    assert(strstr(call(HTTP_GET, "/api/status", NULL, NULL, 0)->out, "\"ssid\"") == NULL);
    assert(status(call(HTTP_POST, "/api/setup", "{}", NULL, 1)) == 409);      /* already set up */

    assert(status(call(HTTP_POST, "/api/login", "{\"password\":\"rahsia-admin\"}", NULL, 0)) == 403);
    for (int i = 0; i < 5; i++) assert(status(call(HTTP_POST, "/api/login", "{\"password\":\"salah\"}", NULL, 1)) == 401);
    assert(status(call(HTTP_POST, "/api/login", "{\"password\":\"rahsia-admin\"}", NULL, 1)) == 429);
    now_us += 61LL * 1000000;
    httpd_req_t *r = call(HTTP_POST, "/api/login", "{\"password\":\"rahsia-admin\"}", NULL, 1);
    assert(status(r) == 200 && strstr(r->set_cookie, "HttpOnly") && strstr(r->set_cookie, "SameSite=Strict"));
    char sid[33];
    memcpy(sid, r->set_cookie + 4, 32);
    sid[32] = 0;
    puts("login, lockout and session ok");

    assert(status(call(HTTP_GET, "/api/status", NULL, sid, 0)) == 200);
    r = call(HTTP_GET, "/api/csi", NULL, sid, 0);
    assert(strstr(r->out, "\"next\":3") && strstr(r->out, "\"ab00"));
    assert(status(call(HTTP_POST, "/api/calibrate", NULL, sid, 0)) == 403 && calibrations == 0);   /* no CSRF header */
    assert(status(call(HTTP_POST, "/api/calibrate", NULL, sid, 1)) == 200 && calibrations == 1);
    assert(status(call(HTTP_POST, "/api/wifi", "{\"ssid\":\"x\",\"wifiPassword\":\"pendek\"}", sid, 1)) == 400);
    assert(status(call(HTTP_POST, "/api/wifi", "{\"ssid\":5}", sid, 1)) == 400 && wifi_changes == 0);
    assert(status(call(HTTP_POST, "/api/wifi", "{\"ssid\":\"x\",\"wifiPassword\":\"cukup-panjang\"}", sid, 1)) == 200 && wifi_changes == 1);
    puts("authorisation and input validation ok");

    const char *env = "{\"version\":1,\"name\":\"Bilik\",\"secret\":\"dibuang\",\"room\":{\"w\":4,\"d\":5,\"h\":2.7},"
        "\"objects\":[{\"id\":1,\"type\":\"router\",\"name\":\"R\",\"node\":0,\"x\":1,\"y\":0.8,\"z\":1,\"w\":0.2,\"h\":0.1,\"d\":0.15,\"ry\":0}]}";
    assert(strcmp(call(HTTP_GET, "/api/env", NULL, sid, 0)->out, "null") == 0);
    assert(status(call(HTTP_POST, "/api/env", env, sid, 1)) == 200);
    r = call(HTTP_GET, "/api/env", NULL, sid, 0);
    assert(strstr(r->out, "\"router\"") && !strstr(r->out, "dibuang"));
    assert(status(call(HTTP_POST, "/api/env", "{\"version\":2}", sid, 1)) == 400);
    assert(!env_sanitise("{\"version\":1,\"name\":\"x\",\"room\":{\"w\":999,\"d\":5,\"h\":2},\"objects\":[]}"));
    assert(!env_sanitise("{\"version\":1,\"name\":\"x\",\"room\":{\"w\":4,\"d\":5,\"h\":2},\"objects\":[{\"type\":\"manusia\"}]}"));
    char deep[600];
    memset(deep, '[', 500);
    deep[500] = 0;
    assert(!json_shallow(deep) && json_shallow("{\"a\":\"[[[[[[[[[[\"}"));
    assert(status(call(HTTP_POST, "/api/login", deep, NULL, 1)) != 200);
    puts("environment storage and JSON depth ok");

    /* pairing, threshold and firmware routes */
    cfg.role = CV_ROLE_GATEWAY;
    cfg.radio_channel = 76;
    for (int i = 0; i < 16; i++) cfg.radio_key[i] = i * 7 + 1;
    r = call(HTTP_GET, "/api/pair", NULL, sid, 0);
    assert(strstr(r->out, "\"code\":\"") && strstr(r->out, "ABCD234567"));
    char code[PAIR_CODE_LEN], body[96];
    pair_encode(cfg.radio_key, 76, code);
    assert(strstr(r->out, code));
    assert(status(call(HTTP_POST, "/api/pair", "{\"channel\":90}", sid, 1)) == 400 && pairings == 0);
    assert(status(call(HTTP_POST, "/api/pair", "{\"channel\":40}", sid, 0)) == 403 && pairings == 0);
    assert(status(call(HTTP_POST, "/api/pair", "{\"channel\":40}", sid, 1)) == 200 && pairings == 1);
    cfg.role = CV_ROLE_NODE;
    assert(strstr(call(HTTP_GET, "/api/pair", NULL, sid, 0)->out, "\"code\"") == NULL);   /* a node never reveals a code */
    assert(status(call(HTTP_POST, "/api/pair", "{\"code\":\"AAAAAA-AAAAAA-AAAAAA-AAAAAA-AAAAA\"}", sid, 1)) == 400 && joins == 0);
    snprintf(body, sizeof(body), "{\"code\":\"%s\"}", code);
    assert(status(call(HTTP_POST, "/api/pair", body, sid, 1)) == 200 && joins == 1 && !strcmp(joined_code, code));
    cfg.role = CV_ROLE_GATEWAY;
    assert(status(call(HTTP_POST, "/api/settings", "{\"threshold\":10}", sid, 1)) == 400 && threshold_set == 0);
    assert(status(call(HTTP_POST, "/api/settings", "{\"threshold\":\"150\"}", sid, 1)) == 400);
    assert(status(call(HTTP_POST, "/api/settings", "{\"threshold\":150}", sid, 1)) == 200 && threshold_set == 150 && cfg.threshold == 150);
    static const char *const BAD[] = { "http://example.org/m.json", "https://", "https:///x", "https://a b", "https://a;b",
                                       "https://a\\r\\nSet-Cookie:x", "javascript:alert(1)" };
    for (size_t i = 0; i < sizeof(BAD) / sizeof(*BAD); i++) {
        char bad[128];
        snprintf(bad, sizeof(bad), "{\"manifestUrl\":\"%s\"}", BAD[i]);
        assert(status(call(HTTP_POST, "/api/firmware", bad, sid, 1)) == 400);
    }
    char origin[200];
    web_manifest_origin(origin, sizeof(origin));
    assert(!origin[0]);
    assert(status(call(HTTP_POST, "/api/firmware", "{\"manifestUrl\":\"https://example.org/r/manifest.json?x=1\"}", sid, 1)) == 200);
    web_manifest_origin(origin, sizeof(origin));
    assert(!strcmp(origin, "https://example.org"));
    for (int i = 0; i < FWLOG_MAX + 3; i++) fwlog_add("2.0.0", "ota_1", FW_REJECTED, "ujian", i);
    fwlog_add("2.0.1", "ota_1", FW_PENDING, "", 99);
    fwlog_boot("ota_0");                                  /* came back on the old slot */
    r = call(HTTP_GET, "/api/firmware", NULL, sid, 0);
    assert(strstr(r->out, "\"signatureRequired\":true") && strstr(r->out, "\"rolledback\"") && strstr(r->out, "example.org"));
    fw_entry_t entries[FWLOG_MAX];
    assert(fwlog_read(entries) == FWLOG_MAX && entries[FWLOG_MAX - 1].result == FW_ROLLED_BACK);
    fwlog_add("2.0.2", "ota_1", FW_PENDING, "", 100);
    fwlog_boot("ota_1");
    fwlog_confirm("ota_1");
    assert(fwlog_read(entries) == FWLOG_MAX && entries[FWLOG_MAX - 1].result == FW_CONFIRMED);
    assert(status(call(HTTP_POST, "/api/firmware", "{\"manifestUrl\":\"\"}", sid, 1)) == 200);
    puts("pairing, settings and firmware routes ok");

    call(HTTP_POST, "/api/logout", NULL, sid, 1);
    assert(status(call(HTTP_GET, "/api/system", NULL, sid, 0)) == 401);
    call(HTTP_POST, "/api/login", "{\"password\":\"rahsia-admin\"}", NULL, 1);
    memcpy(sid, req.set_cookie + 4, 32);
    now_us += 13LL * 3600 * 1000000;
    assert(status(call(HTTP_GET, "/api/system", NULL, sid, 0)) == 401);
    puts("logout and session expiry ok");
    (void)provisions;
    return 0;
}
