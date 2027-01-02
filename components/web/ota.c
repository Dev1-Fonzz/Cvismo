/* SPDX-License-Identifier: MIT
   Firmware update from the dashboard. An image is accepted only when it is a
   Cvismo image for this chip, not older than the running one (unless asked),
   and, when the running build carries a public key, signed with the matching
   private key. It is written to the other slot; the bootloader returns to the
   old firmware if the new one does not stay up. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "web.h"
#include "web_internal.h"
#include "fwimage.h"
#include "fwlog.h"
#include "esp_app_desc.h"
#include "esp_app_format.h"
#include "esp_ota_ops.h"
#include "esp_system.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "mbedtls/md.h"
#include "mbedtls/pk.h"
#include "mbedtls/sha256.h"
#include "sdkconfig.h"

#define CHUNK  2048
#define HEADER (sizeof(esp_image_header_t) + sizeof(esp_image_segment_header_t) + sizeof(esp_app_desc_t))

#ifdef CVISMO_HAS_OTA_KEY
extern const char key_start[] asm("_binary_ota_public_pem_start");
extern const char key_end[] asm("_binary_ota_public_pem_end");
#endif

bool web_ota_key_id(char out[17])
{
    out[0] = 0;
#ifdef CVISMO_HAS_OTA_KEY
    uint8_t digest[32];
    mbedtls_sha256((const uint8_t *)key_start, key_end - key_start - 1, digest, 0);
    for (int i = 0; i < 8; i++) snprintf(out + 2 * i, 3, "%02x", digest[i]);
    return true;
#else
    return false;
#endif
}

static bool signature_ok(const uint8_t digest[32], const uint8_t tail[FW_TRAILER])
{
#ifdef CVISMO_HAS_OTA_KEY
    fw_signature_t s;
    if (!fw_trailer(tail, &s)) return false;
    mbedtls_pk_context key;
    mbedtls_pk_init(&key);
    bool ok = mbedtls_pk_parse_public_key(&key, (const uint8_t *)key_start, key_end - key_start) == 0
              && mbedtls_pk_verify(&key, MBEDTLS_MD_SHA256, digest, 32, s.sig, s.sig_len) == 0;
    mbedtls_pk_free(&key);
    return ok;
#else
    (void)digest; (void)tail;
    return true;
#endif
}

/* Returns why the header is not acceptable, or NULL. */
static const char *image_problem(const uint8_t *data, bool allow_downgrade, char version[33])
{
    esp_image_header_t head;
    esp_app_desc_t desc;
    memcpy(&head, data, sizeof(head));
    memcpy(&desc, data + sizeof(head) + sizeof(esp_image_segment_header_t), sizeof(desc));
    if (head.magic != ESP_IMAGE_HEADER_MAGIC || head.chip_id != CONFIG_IDF_FIRMWARE_CHIP_ID
        || desc.magic_word != ESP_APP_DESC_MAGIC_WORD
        || strncmp(desc.project_name, "cvismo", sizeof(desc.project_name)) != 0)
        return "Bukan firmware Cvismo untuk cip ini (guna fail cvismo-ota)";
    memcpy(version, desc.version, 32);
    version[32] = 0;
    if (!allow_downgrade && fw_version_cmp(version, esp_app_get_description()->version) < 0)
        return "Versi lebih lama. Tandakan benarkan turun versi jika sengaja.";
    return NULL;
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
    const int total = req->content_len;
    if (!slot || total < (int)(HEADER + FW_TRAILER) || total > (int)slot->size)
        return web_error(req, "400 Bad Request", "Saiz fail tidak sah");
    uint8_t *buf = malloc(CHUNK);
    if (!buf) return web_error(req, "500 Internal Server Error", "Memori tidak cukup");

    char header[16] = "", version[33] = "?";
    const bool allow = httpd_req_get_hdr_value_str(req, "X-Allow-Downgrade", header, sizeof(header)) == ESP_OK
                       && header[0] == '1';
    uint32_t when = 0;
    if (httpd_req_get_hdr_value_str(req, "X-Time", header, sizeof(header)) == ESP_OK)
        when = strtoul(header, NULL, 10);

    mbedtls_sha256_context sha;
    mbedtls_sha256_init(&sha);
    mbedtls_sha256_starts(&sha, 0);
    uint8_t tail[FW_TRAILER] = {0}, digest[32];
    const int signed_len = total - FW_TRAILER;
    esp_ota_handle_t handle = 0;
    const char *problem = NULL;
    int done = 0;
    bool lost = false;
    while (done < total) {
        int n = total - done < CHUNK ? total - done : CHUNK;
        if (!read_full(req, buf, n)) { lost = true; if (!problem) problem = "Muat naik terputus"; break; }
        if (!problem && done == 0) {
            problem = image_problem(buf, allow, version);
            if (!problem && esp_ota_begin(slot, total, &handle) != ESP_OK) problem = "Gagal memulakan kemas kini";
        }
        if (!problem) {
            int hashed = signed_len - done < 0 ? 0 : signed_len - done < n ? signed_len - done : n;
            mbedtls_sha256_update(&sha, buf, hashed);
            if (hashed < n) memcpy(tail + (done + hashed - signed_len), buf + hashed, n - hashed);
            if (esp_ota_write(handle, buf, n) != ESP_OK) problem = "Gagal menulis flash";
        }
        done += n;                 /* keep reading after a refusal so the reply arrives */
    }
    free(buf);
    mbedtls_sha256_finish(&sha, digest);
    mbedtls_sha256_free(&sha);

    if (!problem && !signature_ok(digest, tail)) problem = "Tandatangan firmware tidak sah atau tiada";
    if (problem) {
        if (handle) esp_ota_abort(handle);
    } else if (esp_ota_end(handle) != ESP_OK || esp_ota_set_boot_partition(slot) != ESP_OK) {
        problem = "Fail rosak, firmware lama dikekalkan";
    }
    if (problem) {
        fwlog_add(version, slot->label, FW_REJECTED, problem, when);
        return lost ? ESP_FAIL : web_error(req, "400 Bad Request", problem);
    }
    fwlog_add(version, slot->label, FW_PENDING, "", when);
    httpd_resp_sendstr(req, "{\"ok\":true}");
    vTaskDelay(pdMS_TO_TICKS(1000));
    esp_restart();
    return ESP_OK;
}
