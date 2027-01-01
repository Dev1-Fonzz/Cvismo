#pragma once
#include <stdint.h>
static inline int esp_flash_get_size(void *c, uint32_t *s) { (void)c; *s = 4194304; return 0; }
