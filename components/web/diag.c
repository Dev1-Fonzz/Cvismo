/* SPDX-License-Identifier: MIT
   Run-time health read from FreeRTOS and the OTA partition table. */
#include "web_internal.h"
#include <string.h>
#include "config.h"
#include "esp_app_desc.h"
#include "esp_system.h"
#include "nvs.h"
#include <string.h>
#include "csi.h"
#include "esp_ota_ops.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#define MAX_TASKS 32

/* CPU load per core since the previous call, from the idle tasks' run time. */
static void add_tasks(cJSON *j)
{
    static TaskStatus_t tasks[MAX_TASKS];
    static uint32_t last_total, last_idle[2];
    configRUN_TIME_COUNTER_TYPE total = 0;
    UBaseType_t n = uxTaskGetSystemState(tasks, MAX_TASKS, &total);
    cJSON *load = cJSON_AddArrayToObject(j, "cpu");
    for (int core = 0; core < portNUM_PROCESSORS; core++) {
        for (UBaseType_t i = 0; i < n; i++) {
            const char *name = tasks[i].pcTaskName;
            if (strncmp(name, "IDLE", 4) != 0 || name[4] != '0' + core) continue;
            uint32_t idle = tasks[i].ulRunTimeCounter, span = (uint32_t)total - last_total;
            float percent = span ? 100.0f - 100.0f * (uint32_t)(idle - last_idle[core]) / span : 0;
            last_idle[core] = idle;
            cJSON_AddItemToArray(load, cJSON_CreateNumber(percent < 0 ? 0 : percent > 100 ? 100 : (int)(percent + 0.5f)));
        }
    }
    last_total = total;
    cJSON *list = cJSON_AddArrayToObject(j, "tasks");
    static const char *const OURS[] = { "dsp", "radio", "httpd", "mdns", "wifi" };
    for (UBaseType_t i = 0; i < n; i++) {
        for (size_t k = 0; k < sizeof(OURS) / sizeof(OURS[0]); k++) {
            if (strcmp(tasks[i].pcTaskName, OURS[k]) != 0) continue;
            cJSON *t = cJSON_CreateObject();
            cJSON_AddStringToObject(t, "name", OURS[k]);
            cJSON_AddNumberToObject(t, "stackFree", tasks[i].usStackHighWaterMark);
            cJSON_AddItemToArray(list, t);
        }
    }
}

/* Restarts by cause since the last factory reset. */
#define CAUSES 5
static const char *const CAUSE_NAMES[CAUSES] = { "power", "software", "panic", "watchdog", "brownout" };
static uint16_t s_resets[CAUSES];

void web_diag_boot(void)
{
    size_t len = sizeof(s_resets);
    if (config_load_blob("resets", s_resets, &len) != ESP_OK || len != sizeof(s_resets)) memset(s_resets, 0, sizeof(s_resets));
    int i;
    switch (esp_reset_reason()) {
    case ESP_RST_POWERON: i = 0; break;
    case ESP_RST_SW: i = 1; break;
    case ESP_RST_PANIC: i = 2; break;
    case ESP_RST_INT_WDT: case ESP_RST_TASK_WDT: case ESP_RST_WDT: i = 3; break;
    case ESP_RST_BROWNOUT: i = 4; break;
    default: return;
    }
    if (s_resets[i] < UINT16_MAX) s_resets[i]++;
    config_save_blob("resets", s_resets, sizeof(s_resets));
}

void web_add_firmware(cJSON *j)
{
    const esp_partition_t *running = esp_ota_get_running_partition(), *next = esp_ota_get_next_update_partition(NULL);
    esp_ota_img_states_t state = ESP_OTA_IMG_UNDEFINED;
    if (running) {
        esp_ota_get_state_partition(running, &state);
        cJSON_AddStringToObject(j, "slot", running->label);
    }
    cJSON_AddStringToObject(j, "otaState", state == ESP_OTA_IMG_PENDING_VERIFY ? "pending" :
                            state == ESP_OTA_IMG_VALID ? "valid" : "factory");
    cJSON_AddNumberToObject(j, "maxSize", next ? next->size : 0);
    const esp_partition_t *bad = esp_ota_get_last_invalid_partition();
    esp_app_desc_t desc;
    if (bad && esp_ota_get_partition_description(bad, &desc) == ESP_OK)
        cJSON_AddStringToObject(j, "invalidVersion", desc.version);
}

void web_add_diagnostics(cJSON *j)
{
    cJSON *resets = cJSON_AddObjectToObject(j, "resets");
    for (int i = 0; i < CAUSES; i++) cJSON_AddNumberToObject(resets, CAUSE_NAMES[i], s_resets[i]);
    nvs_stats_t stats;
    if (nvs_get_stats("store", &stats) == ESP_OK) {
        cJSON *store = cJSON_AddObjectToObject(j, "store");
        cJSON_AddNumberToObject(store, "used", stats.used_entries);
        cJSON_AddNumberToObject(store, "total", stats.total_entries);
    }
    add_tasks(j);
    int waiting, peak, size;
    csi_queue_stats(&waiting, &peak, &size);
    cJSON *queue = cJSON_AddObjectToObject(j, "queue");
    cJSON_AddNumberToObject(queue, "waiting", waiting);
    cJSON_AddNumberToObject(queue, "peak", peak);
    cJSON_AddNumberToObject(queue, "size", size);
    web_add_firmware(j);
}
