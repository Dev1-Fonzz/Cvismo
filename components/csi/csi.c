#include "csi.h"
#include <math.h>
#include <string.h>
#include "esp_wifi.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include "net.h"
#include "hub.h"
#include "dsp.h"

typedef struct {
    int64_t t_us;
    int8_t rssi;
    float amp[DSP_SUBCARRIERS];
} frame_t;

static QueueHandle_t s_queue;

/* Runs in the Wi-Fi task: copy and leave. */
static void on_csi(void *ctx, wifi_csi_info_t *info)
{
    uint8_t bssid[6];
    if (!info || !info->buf || info->len < DSP_SUBCARRIERS * 2) return;
    if (!net_router_bssid(bssid) || memcmp(info->mac, bssid, 6) != 0) return;
    frame_t f = { .t_us = esp_timer_get_time(), .rssi = info->rx_ctrl.rssi };
    for (int i = 0; i < DSP_SUBCARRIERS; i++) {
        float im = info->buf[2 * i], re = info->buf[2 * i + 1];
        f.amp[i] = (i < 2 && info->first_word_invalid) ? 0.0f : sqrtf(re * re + im * im);
    }
    xQueueSend(s_queue, &f, 0);
}

static void dsp_task(void *arg)
{
    frame_t f;
    for (;;) {
        if (xQueueReceive(s_queue, &f, portMAX_DELAY) == pdTRUE) {
            hub_feed(f.t_us, f.rssi, f.amp);
        }
    }
}

void csi_start(void)
{
    s_queue = xQueueCreate(16, sizeof(frame_t));
    xTaskCreate(dsp_task, "dsp", 8192, NULL, 5, NULL);
    wifi_csi_config_t cfg = {
        .lltf_en = true,
        .htltf_en = false,
        .stbc_htltf2_en = false,
        .ltf_merge_en = false,
        .channel_filter_en = false,
        .manu_scale = false,
    };
    ESP_ERROR_CHECK(esp_wifi_set_csi_config(&cfg));
    ESP_ERROR_CHECK(esp_wifi_set_csi_rx_cb(on_csi, NULL));
    ESP_ERROR_CHECK(esp_wifi_set_csi(true));
}
