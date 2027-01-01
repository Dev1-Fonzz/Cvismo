/* SPDX-License-Identifier: MIT */
/* Minimal DNS / mDNS responder for one A record. Portable C. */
#pragma once
#include <stdint.h>

/* name == NULL answers any name (captive portal). Returns reply length or 0. */
int dns_answer(const uint8_t *query, int len, uint8_t *out, int out_size,
               const uint8_t ip[4], const char *name);
