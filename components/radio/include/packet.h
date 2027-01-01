/* SPDX-License-Identifier: MIT */
/* 32-byte node report. Portable C; the MAC function is injected. */
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define PKT_SIZE 32
#define PKT_TAG  8

typedef struct {
    uint8_t node_id, flags, activity, entity;   /* flags: 1 presence, 2 fall, 4 calibrated */
    uint32_t seq;
    int16_t motion_x1000, atten_x10;
    uint8_t bpm_x4, conf_pct;
    int8_t rssi;
    uint8_t fps, retries, failed;   /* link health: CSI rate, last retries, total send failures */
} pkt_report_t;

typedef void (*pkt_mac_fn)(const uint8_t *data, size_t len, uint8_t out[32]);

void pkt_encode(const pkt_report_t *r, pkt_mac_fn mac, uint8_t out[PKT_SIZE]);
bool pkt_decode(const uint8_t in[PKT_SIZE], pkt_mac_fn mac, pkt_report_t *r);
