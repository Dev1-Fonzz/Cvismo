/* SPDX-License-Identifier: MIT
   TEST ONLY. Runs the real web server, storage and DSP in QEMU and replays
   frames captured by others (tests/data). No Wi-Fi, no radio. */
#include <stdio.h>
#include <string.h>
#include "config.h"
#include "hub.h"
#include "web.h"
#include "fwlog.h"
#include <stdlib.h>
#include "esp_eth.h"
#include "esp_event.h"
#include "esp_heap_caps.h"
#include "esp_netif.h"
#include "esp_ota_ops.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

extern const uint8_t capture_start[] asm("_binary_capture_node1_bin_start");
extern const uint8_t capture_end[] asm("_binary_capture_node1_bin_end");

static void start_ethernet(void)
{
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    esp_netif_config_t cfg = ESP_NETIF_DEFAULT_ETH();
    esp_netif_t *netif = esp_netif_new(&cfg);
    eth_mac_config_t mac_cfg = ETH_MAC_DEFAULT_CONFIG();
    eth_phy_config_t phy_cfg = ETH_PHY_DEFAULT_CONFIG();
    phy_cfg.autonego_timeout_ms = 100;
    esp_eth_mac_t *mac = esp_eth_mac_new_openeth(&mac_cfg);
    esp_eth_phy_t *phy = esp_eth_phy_new_dp83848(&phy_cfg);
    esp_eth_config_t eth = ETH_DEFAULT_CONFIG(mac, phy);
    esp_eth_handle_t handle = NULL;
    ESP_ERROR_CHECK(esp_eth_driver_install(&eth, &handle));
    ESP_ERROR_CHECK(esp_netif_attach(netif, esp_eth_new_netif_glue(handle)));
    ESP_ERROR_CHECK(esp_eth_start(handle));
}

/* Records are uint32 milliseconds followed by 128 I/Q bytes. */
static void replay_task(void *arg)
{
    const uint8_t *p = capture_start;
    /* One report from node 1, then silence: the dashboard must drop the node. */
    static const hub_link_t node = { .rssi = -60, .motion = 0.1f };
    hub_remote(1, &node);
    for (;;) {
        if (p + 132 > capture_end) p = capture_start;
        hub_feed(esp_timer_get_time(), -55, -96, p + 4, false);
        p += 132;
        vTaskDelay(pdMS_TO_TICKS(50));
    }
}

static void report_task(void *arg)
{
    for (;;) {
        printf("QEMU heap=%u min=%u\n", (unsigned)esp_get_free_heap_size(), (unsigned)esp_get_minimum_free_heap_size());
        vTaskDelay(pdMS_TO_TICKS(5000));
    }
}

void app_main(void)
{
    config_init();
    fwlog_boot(esp_ota_get_running_partition()->label);
#ifdef QEMU_CRASH
    printf("QEMU crashing on purpose\n");
    abort();
#endif
    hub_init();
    start_ethernet();
    web_start();
    xTaskCreatePinnedToCore(replay_task, "replay", 6144, NULL, 4, NULL, 1);
    xTaskCreate(report_task, "report", 3072, NULL, 1, NULL);
    printf("QEMU ready slot=%s\n", esp_ota_get_running_partition()->label);
    vTaskDelay(pdMS_TO_TICKS(30000));
    esp_ota_mark_app_valid_cancel_rollback();
    fwlog_confirm(esp_ota_get_running_partition()->label);
    printf("QEMU image confirmed\n");
}
