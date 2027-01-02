/* SPDX-License-Identifier: MIT */
#pragma once
#include <stdbool.h>
#include "cJSON.h"
#include "esp_http_server.h"

bool auth_ok(httpd_req_t *req);
/* Rejects cross-site requests: browsers cannot add this header cross-origin without CORS. */
bool auth_csrf_ok(httpd_req_t *req);
esp_err_t auth_login(httpd_req_t *req);
esp_err_t auth_logout(httpd_req_t *req);

cJSON *web_read_json(httpd_req_t *req, int max_len);
esp_err_t web_send_json(httpd_req_t *req, cJSON *json);
esp_err_t web_error(httpd_req_t *req, const char *status, const char *message);

void api_register(httpd_handle_t server);

esp_err_t web_ota_post(httpd_req_t *req);
/* Identifier of the key the running build trusts; false when it has none. */
bool web_ota_key_id(char out[17]);
void web_add_firmware(cJSON *json);
void web_diag_boot(void);
/* "https://host" of the configured release manifest, or empty. */
void web_manifest_origin(char *out, size_t len);
void web_add_diagnostics(cJSON *json);
