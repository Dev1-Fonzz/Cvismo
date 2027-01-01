/* SPDX-License-Identifier: MIT */
#include "csi.h"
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
    int8_t rssi, noise;
    bool first_invalid;
    uint8_t iq[HUB_IQ];
} frame_t;

#define QUEUE_LEN 16
static QueueHandle_t s_queue;
static int s_peak;

void csi_queue_stats(int *waiting, int *peak, int *size)
{
    *waiting = s_queue ? uxQueueMessagesWaiting(s_queue) : 0;
    *peak = s_peak;
    *size = QUEUE_LEN;
}

/* Runs in the Wi-Fi task: copy and leave. */
static void on_csi(void *ctx, wifi_csi_info_t *info)
{
    uint8_t bssid[6];
    if (!info || !info->buf) return;
    if (!net_router_bssid(bssid) || memcmp(info->mac, bssid, 6) != 0) return;
    if (info->len < HUB_IQ) {
        hub_count_loss(false);
        return;
    }
    frame_t f = { .t_us = esp_timer_get_time(), .rssi = info->rx_ctrl.rssi,
                  .noise = info->rx_ctrl.noise_floor, .first_invalid = info->first_word_invalid };
    memcpy(f.iq, info->buf, HUB_IQ);
    if (xQueueSend(s_queue, &f, 0) != pdTRUE) hub_count_loss(true);
    int waiting = uxQueueMessagesWaiting(s_queue);
    if (waiting > s_peak) s_peak = waiting;
}

static void dsp_task(void *arg)
{
    frame_t f;
    for (;;) {
        if (xQueueReceive(s_queue, &f, portMAX_DELAY) == pdTRUE) {
            hub_feed(f.t_us, f.rssi, f.noise, f.iq, f.first_invalid);
        }
    }
}

void csi_start(void)
{
    s_queue = xQueueCreate(QUEUE_LEN, sizeof(frame_t));
    /* Keep signal processing off the core that runs Wi-Fi. */
    xTaskCreatePinnedToCore(dsp_task, "dsp", 8192, NULL, 5, NULL, portNUM_PROCESSORS - 1);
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
