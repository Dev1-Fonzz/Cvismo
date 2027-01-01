#pragma once
#include <stdint.h>
typedef enum { ESP_RST_POWERON = 1, ESP_RST_SW, ESP_RST_PANIC, ESP_RST_INT_WDT, ESP_RST_TASK_WDT, ESP_RST_WDT, ESP_RST_BROWNOUT } esp_reset_reason_t;
static inline esp_reset_reason_t esp_reset_reason(void) { return ESP_RST_POWERON; }
static inline void esp_restart(void) {}
static inline uint32_t esp_get_free_heap_size(void) { return 150000; }
static inline uint32_t esp_get_minimum_free_heap_size(void) { return 120000; }
