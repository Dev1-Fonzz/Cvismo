/* SPDX-License-Identifier: MIT */
#include <stdio.h>
#include <string.h>
#include "web_internal.h"
#include "config.h"
#include "esp_random.h"
#include "esp_timer.h"

#define SESSION_US (12LL * 3600 * 1000000)
static char s_token[33];
static int64_t s_expires, s_locked_until;
static int s_failures;

bool auth_csrf_ok(httpd_req_t *req)
{
    return httpd_req_get_hdr_value_len(req, "X-Cvismo") > 0;
}

bool auth_ok(httpd_req_t *req)
{
    char value[40];
    size_t len = sizeof(value);
    if (!s_token[0] || esp_timer_get_time() > s_expires) return false;
    if (httpd_req_get_cookie_val(req, "sid", value, &len) != ESP_OK) return false;
    if (strlen(value) != 32) return false;
    unsigned diff = 0;                        /* same time wherever the mismatch is */
    for (int i = 0; i < 32; i++) diff |= (unsigned char)(value[i] ^ s_token[i]);
    return diff == 0;
}

esp_err_t auth_login(httpd_req_t *req)
{
    if (!auth_csrf_ok(req)) return web_error(req, "403 Forbidden", "Permintaan ditolak");
    if (esp_timer_get_time() < s_locked_until)
        return web_error(req, "429 Too Many Requests", "Terlalu banyak cubaan. Tunggu 60 saat.");
    cJSON *body = web_read_json(req, 256);
    const cJSON *pw = cJSON_GetObjectItem(body, "password");
    bool ok = cJSON_IsString(pw) && config_get()->provisioned && config_check_password(pw->valuestring);
    cJSON_Delete(body);
    if (!ok) {
        if (++s_failures >= 5) {
            s_locked_until = esp_timer_get_time() + 60LL * 1000000;
            s_failures = 0;
        }
        return web_error(req, "401 Unauthorized", "Kata laluan salah");
    }
    s_failures = 0;
    for (int i = 0; i < 4; i++) snprintf(s_token + i * 8, 9, "%08lx", (unsigned long)esp_random());
    s_expires = esp_timer_get_time() + SESSION_US;
    static char cookie[96];
    snprintf(cookie, sizeof(cookie), "sid=%s; HttpOnly; SameSite=Strict; Path=/", s_token);
    httpd_resp_set_hdr(req, "Set-Cookie", cookie);
    return httpd_resp_sendstr(req, "{\"ok\":true}");
}

esp_err_t auth_logout(httpd_req_t *req)
{
    if (auth_csrf_ok(req) && auth_ok(req)) s_token[0] = 0;
    return httpd_resp_sendstr(req, "{\"ok\":true}");
}
