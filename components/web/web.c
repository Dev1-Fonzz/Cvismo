/* SPDX-License-Identifier: MIT */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "web.h"
#include "web_internal.h"
#include "config.h"
#include "env.h"

#define ASSET(sym, file) \
    extern const char sym##_start[] asm("_binary_" file "_start"); \
    extern const char sym##_end[] asm("_binary_" file "_end");
/* Every embedded page file: symbol, embedded name, path, type. */
#define JS "application/javascript"
#define ASSETS(X) \
    X(html,     "index_html",   "/",             "text/html; charset=utf-8") \
    X(css,      "style_css",    "/style.css",    "text/css") \
    X(i18n,     "i18n_js",      "/i18n.js",      JS) \
    X(analysis, "analysis_js",  "/analysis.js",  JS) \
    X(charts,   "charts_js",    "/charts.js",    JS) \
    X(model,    "model_js",     "/model.js",     JS) \
    X(firmware, "firmware_js",  "/firmware.js",  JS) \
    X(fw,       "fw_js",        "/fw.js",        JS) \
    X(experiments, "experiments_js", "/experiments.js", JS) \
    X(app,      "app_js",       "/app.js",       JS) \
    X(views,    "views_js",     "/views.js",     JS) \
    X(sessions, "sessions_js",  "/sessions.js",  JS) \
    X(lab,      "lab_js",       "/lab.js",       JS) \
    X(sandbox,  "sandbox_js",   "/sandbox.js",   JS) \
    X(boot,     "boot_js",      "/boot.js",      JS)

#define DECLARE(sym, file, path, type) ASSET(sym, file)
ASSETS(DECLARE)

typedef struct { const char *start, *end, *path, *type; } asset_t;

static esp_err_t serve(httpd_req_t *req)
{
    const asset_t *a = req->user_ctx;
    httpd_resp_set_type(req, a->type);
    httpd_resp_set_hdr(req, "Cache-Control", "no-cache");
    httpd_resp_set_hdr(req, "X-Content-Type-Options", "nosniff");
    /* The only outside address the page may contact is the release manifest the owner set. */
    static char csp[320], origin[200];
    web_manifest_origin(origin, sizeof(origin));
    snprintf(csp, sizeof(csp), "default-src 'self'; connect-src 'self' %s; frame-ancestors 'self'", origin);
    httpd_resp_set_hdr(req, "Content-Security-Policy", csp);
    /* EMBED_TXTFILES appends a NUL byte. */
    return httpd_resp_send(req, a->start, a->end - a->start - 1);
}

/* Phones probe odd addresses after joining the setup AP; send them to the form. */
static esp_err_t to_setup(httpd_req_t *req, httpd_err_code_t err)
{
    if (config_get()->provisioned) return httpd_resp_send_err(req, HTTPD_404_NOT_FOUND, NULL);
    httpd_resp_set_status(req, "302 Found");
    httpd_resp_set_hdr(req, "Location", "http://192.168.4.1/");
    return httpd_resp_send(req, NULL, 0);
}

cJSON *web_read_json(httpd_req_t *req, int max_len)
{
    int len = req->content_len;
    if (len <= 0 || len > max_len) return NULL;
    char *buf = malloc(len + 1);
    if (!buf) return NULL;
    int got = 0;
    while (got < len) {
        int r = httpd_req_recv(req, buf + got, len - got);
        if (r <= 0) {
            free(buf);
            return NULL;
        }
        got += r;
    }
    buf[len] = 0;
    cJSON *json = json_shallow(buf) ? cJSON_Parse(buf) : NULL;
    free(buf);
    return json;
}

esp_err_t web_send_json(httpd_req_t *req, cJSON *json)
{
    char *text = cJSON_PrintUnformatted(json);
    cJSON_Delete(json);
    if (!text) return web_error(req, "500 Internal Server Error", "Memori tidak cukup");
    httpd_resp_set_type(req, "application/json");
    httpd_resp_set_hdr(req, "Cache-Control", "no-store");
    esp_err_t err = httpd_resp_sendstr(req, text);
    free(text);
    return err;
}

esp_err_t web_error(httpd_req_t *req, const char *status, const char *message)
{
    cJSON *j = cJSON_CreateObject();
    cJSON_AddStringToObject(j, "error", message);
    httpd_resp_set_status(req, status);
    return web_send_json(req, j);
}

void web_start(void)
{
#define ENTRY(sym, file, path, type) { sym##_start, sym##_end, path, type },
    static asset_t assets[] = { ASSETS(ENTRY) };
    const int count = sizeof(assets) / sizeof(assets[0]);

    web_diag_boot();
    httpd_config_t cfg = HTTPD_DEFAULT_CONFIG();
    cfg.max_uri_handlers = 56;
    cfg.stack_size = 10240;          /* signature check runs on this task */
    cfg.lru_purge_enable = true;
    httpd_handle_t server = NULL;
    ESP_ERROR_CHECK(httpd_start(&server, &cfg));
    for (int i = 0; i < count; i++) {
        httpd_uri_t u = { .uri = assets[i].path, .method = HTTP_GET, .handler = serve, .user_ctx = &assets[i] };
        httpd_register_uri_handler(server, &u);
    }
    api_register(server);
    httpd_register_err_handler(server, HTTPD_404_NOT_FOUND, to_setup);
}
