#pragma once
typedef struct { int cores, revision; } esp_chip_info_t;
static inline void esp_chip_info(esp_chip_info_t *c) { c->cores = 2; c->revision = 100; }
#define CONFIG_IDF_TARGET "esp32"
#define CONFIG_ESP_DEFAULT_CPU_FREQ_MHZ 240
