/* SPDX-License-Identifier: MIT
   Pairing code that carries the radio key and channel from the gateway to a
   node, and the random passwords. Portable C, tested on the host. */
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define PAIR_KEY_LEN   16
#define PAIR_CODE_LEN  34     /* 29 characters in groups, with dashes, plus NUL */
#define RADIO_CH_MAX   83     /* 2483 MHz: top of the 2.4 GHz ISM band */
#define RADIO_CH_DEFAULT 76

void pair_encode(const uint8_t key[PAIR_KEY_LEN], uint8_t channel, char out[PAIR_CODE_LEN]);
/* Accepts spaces, dashes and lower case. False on any typing error the check byte catches. */
bool pair_decode(const char *code, uint8_t key[PAIR_KEY_LEN], uint8_t *channel);
/* Maps random bytes to characters that cannot be confused with each other. */
void pair_password(const uint8_t *random, size_t n, char *out);
