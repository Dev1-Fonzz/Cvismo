/* SPDX-License-Identifier: MIT
   Firmware update from the dashboard: writes the other OTA slot, checks that the
   image is Cvismo for this chip, then reboots. The bootloader returns to the old
   firmware if the new one does not stay up. */
#include <stdlib.h>
#include <string.h>
#include "web.h"
#include "web_internal.h"
#include "esp_app_desc.h"
#include "esp_app_format.h"
#include "esp_ota_ops.h"
#include "esp_system.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "sdkconfig.h"

#define CHUNK  2048
#define HEADER (sizeof(esp_image_header_t) + sizeof(esp_image_segment_header_t) + sizeof(esp_app_desc_t))

static bool image_ok(const uint8_t *data)
{
    esp_image_header_t head;
    esp_app_desc_t desc;
    memcpy(&head, data, sizeof(head));
    memcpy(&desc, data + sizeof(head) + sizeof(esp_image_segment_header_t), sizeof(desc));
    return head.magic == ESP_IMAGE_HEADER_MAGIC && head.chip_id == CONFIG_IDF_FIRMWARE_CHIP_ID
        && desc.magic_word == ESP_APP_DESC_MAGIC_WORD
        && strncmp(desc.project_name, "cvismo", sizeof(desc.project_name)) == 0;
}

/* Read exactly len bytes, tolerating a few slow periods. */
static bool read_full(httpd_req_t *req, uint8_t *buf, int len)
{
    int got = 0, stalls = 0;
    while (got < len) {
        int r = httpd_req_recv(req, (char *)buf + got, len - got);
        if (r == HTTPD_SOCK_ERR_TIMEOUT && ++stalls < 5) continue;
        if (r <= 0) return false;
        got += r;
        stalls = 0;
    }
    return true;
}

esp_err_t web_ota_post(httpd_req_t *req)
{
    if (!auth_ok(req)) return web_error(req, "401 Unauthorized", "Sila log masuk");
    if (!auth_csrf_ok(req)) return web_error(req, "403 Forbidden", "Permintaan ditolak");
    const esp_partition_t *slot = esp_ota_get_next_update_partition(NULL);
    int left = req->content_len;
    if (!slot || left < (int)HEADER || left > (int)slot->size)
        return web_error(req, "400 Bad Request", "Saiz fail tidak sah");
    uint8_t *buf = malloc(CHUNK);
    if (!buf) return web_error(req, "500 Internal Server Error", "Memori tidak cukup");

    esp_ota_handle_t handle = 0;
    const char *problem = NULL;
    bool first = true;
    while (left > 0 && !problem) {
        int n = left < CHUNK ? left : CHUNK;
        if (!read_full(req, buf, n)) problem = "Muat naik terputus";
        else if (first && !image_ok(buf)) problem = "Bukan firmware Cvismo untuk cip ini (guna fail cvismo-ota)";
        else if (first && esp_ota_begin(slot, req->content_len, &handle) != ESP_OK) problem = "Gagal memulakan kemas kini";
        else if (esp_ota_write(handle, buf, n) != ESP_OK) problem = "Gagal menulis flash";
        first = false;
        left -= n;
    }
    free(buf);
    if (problem) {
        if (handle) esp_ota_abort(handle);
        return web_error(req, "400 Bad Request", problem);
    }
    if (esp_ota_end(handle) != ESP_OK || esp_ota_set_boot_partition(slot) != ESP_OK)
        return web_error(req, "400 Bad Request", "Fail rosak, firmware lama dikekalkan");
    httpd_resp_sendstr(req, "{\"ok\":true}");
    vTaskDelay(pdMS_TO_TICKS(1000));
    esp_restart();
    return ESP_OK;
}
