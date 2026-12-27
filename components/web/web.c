#include <stdlib.h>
#include <string.h>
#include "web.h"
#include "web_internal.h"

#define ASSET(sym, file) \
    extern const char sym##_start[] asm("_binary_" file "_start"); \
    extern const char sym##_end[] asm("_binary_" file "_end");
ASSET(html, "index_html")
ASSET(css, "style_css")
ASSET(js, "app_js")
ASSET(scene, "scene_js")

typedef struct { const char *start, *end, *type; } asset_t;

static esp_err_t serve(httpd_req_t *req)
{
    const asset_t *a = req->user_ctx;
    httpd_resp_set_type(req, a->type);
    httpd_resp_set_hdr(req, "Cache-Control", "no-cache");
    httpd_resp_set_hdr(req, "X-Content-Type-Options", "nosniff");
    httpd_resp_set_hdr(req, "Content-Security-Policy", "default-src 'self'; frame-ancestors 'self'");
    /* EMBED_TXTFILES appends a NUL byte. */
    return httpd_resp_send(req, a->start, a->end - a->start - 1);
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
    cJSON *json = cJSON_Parse(buf);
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
    static asset_t assets[4];
    assets[0] = (asset_t){ html_start, html_end, "text/html; charset=utf-8" };
    assets[1] = (asset_t){ css_start, css_end, "text/css" };
    assets[2] = (asset_t){ js_start, js_end, "application/javascript" };
    assets[3] = (asset_t){ scene_start, scene_end, "application/javascript" };
    const char *paths[4] = { "/", "/style.css", "/app.js", "/scene.js" };

    httpd_config_t cfg = HTTPD_DEFAULT_CONFIG();
    cfg.max_uri_handlers = 24;
    cfg.stack_size = 8192;
    cfg.lru_purge_enable = true;
    httpd_handle_t server = NULL;
    ESP_ERROR_CHECK(httpd_start(&server, &cfg));
    for (int i = 0; i < 4; i++) {
        httpd_uri_t u = { .uri = paths[i], .method = HTTP_GET, .handler = serve, .user_ctx = &assets[i] };
        httpd_register_uri_handler(server, &u);
    }
    api_register(server);
}
