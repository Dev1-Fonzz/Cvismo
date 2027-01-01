/* Host stand-in for the ESP-IDF HTTP server: just enough to drive the handlers. */
#pragma once
#include <stddef.h>
#include "esp_err.h"
typedef void *httpd_handle_t;
typedef int httpd_method_t;
#define HTTP_GET 1
#define HTTP_POST 3
#define HTTPD_404_NOT_FOUND 404
typedef int httpd_err_code_t;
typedef struct httpd_req {
    int method;
    size_t content_len;
    void *user_ctx;
    /* test inputs */
    const char *body, *cookie, *query;
    int csrf;
    /* captured response */
    char status[48], set_cookie[128], out[65536];
    size_t out_len;
} httpd_req_t;
typedef struct { const char *uri; httpd_method_t method; esp_err_t (*handler)(httpd_req_t *); void *user_ctx; } httpd_uri_t;
size_t httpd_req_get_hdr_value_len(httpd_req_t *r, const char *name);
esp_err_t httpd_req_get_cookie_val(httpd_req_t *r, const char *name, char *out, size_t *len);
esp_err_t httpd_resp_set_hdr(httpd_req_t *r, const char *name, const char *value);
esp_err_t httpd_resp_set_type(httpd_req_t *r, const char *type);
esp_err_t httpd_resp_sendstr(httpd_req_t *r, const char *s);
esp_err_t httpd_resp_sendstr_chunk(httpd_req_t *r, const char *s);
esp_err_t httpd_req_get_url_query_str(httpd_req_t *r, char *out, size_t len);
esp_err_t httpd_query_key_value(const char *query, const char *key, char *out, size_t len);
esp_err_t httpd_register_uri_handler(httpd_handle_t s, const httpd_uri_t *u);
