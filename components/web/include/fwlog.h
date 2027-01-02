/* SPDX-License-Identifier: MIT
   Firmware installation history, kept in the "store" partition. */
#pragma once
#include <stdint.h>

#define FWLOG_MAX 10
typedef enum { FW_PENDING = 1, FW_CONFIRMED, FW_REJECTED, FW_ROLLED_BACK } fw_result_t;
typedef struct { char version[24], slot[8], reason[64]; uint32_t when; uint8_t result; } fw_entry_t;

void fwlog_add(const char *version, const char *slot, fw_result_t result, const char *reason, uint32_t when);
void fwlog_boot(const char *running_slot);      /* a pending image that is not running was rolled back */
void fwlog_confirm(const char *running_slot);
int  fwlog_read(fw_entry_t out[FWLOG_MAX]);     /* oldest first */
