/* SPDX-License-Identifier: MIT */
#include "pair.h"
#include <string.h>

/* Crockford-style base32: no I, L, O or U. */
static const char ALPHABET[] = "0123456789ABCDEFGHJKMNPQRSTVWXYZ";
#define RAW 18   /* key, channel, check */

static uint8_t check_byte(const uint8_t *p, size_t n)
{
    uint8_t c = 0x5A;
    for (size_t i = 0; i < n; i++) {
        c ^= p[i];
        for (int b = 0; b < 8; b++) c = c & 0x80 ? (uint8_t)(c << 1) ^ 0x07 : (uint8_t)(c << 1);
    }
    return c;
}

void pair_encode(const uint8_t key[PAIR_KEY_LEN], uint8_t channel, char out[PAIR_CODE_LEN])
{
    uint8_t raw[RAW];
    memcpy(raw, key, PAIR_KEY_LEN);
    raw[16] = channel;
    raw[17] = check_byte(raw, 17);
    uint32_t acc = 0;
    int bits = 0, o = 0, n = 0;
    for (int i = 0; i < RAW || bits > 0;) {
        if (bits < 5 && i < RAW) {
            acc = (acc << 8) | raw[i++];
            bits += 8;
            continue;
        }
        int v = bits >= 5 ? (acc >> (bits - 5)) & 31 : (acc << (5 - bits)) & 31;
        bits = bits >= 5 ? bits - 5 : 0;
        if (n && n % 6 == 0) out[o++] = '-';
        out[o++] = ALPHABET[v];
        n++;
    }
    out[o] = 0;
}

bool pair_decode(const char *code, uint8_t key[PAIR_KEY_LEN], uint8_t *channel)
{
    uint8_t raw[RAW];
    uint32_t acc = 0;
    int bits = 0, n = 0, chars = 0;
    for (; *code; code++) {
        char c = *code;
        if (c == '-' || c == ' ') continue;
        if (c >= 'a' && c <= 'z') c -= 32;
        if (c == 'O') c = '0';
        if (c == 'I' || c == 'L') c = '1';
        const char *p = strchr(ALPHABET, c);
        if (!p || ++chars > 29) return false;
        acc = (acc << 5) | (uint32_t)(p - ALPHABET);
        bits += 5;
        if (bits >= 8) {
            if (n < RAW) raw[n++] = acc >> (bits - 8);
            bits -= 8;
        }
    }
    if (chars != 29 || n != RAW || (acc & ((1u << bits) - 1))) return false;
    if (raw[17] != check_byte(raw, 17) || raw[16] > RADIO_CH_MAX) return false;
    memcpy(key, raw, PAIR_KEY_LEN);
    *channel = raw[16];
    return true;
}

void pair_password(const uint8_t *random, size_t n, char *out)
{
    static const char SAFE[] = "abcdefghjkmnpqrstuvwxyz23456789";   /* 31 characters */
    for (size_t i = 0; i < n; i++) out[i] = SAFE[random[i] % (sizeof(SAFE) - 1)];
    out[n] = 0;
}
