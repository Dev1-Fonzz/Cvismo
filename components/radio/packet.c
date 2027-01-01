/* SPDX-License-Identifier: MIT */
#include "packet.h"
#include <string.h>

#define BODY (PKT_SIZE - PKT_TAG)

static void put16(uint8_t *p, uint16_t v) { p[0] = v; p[1] = v >> 8; }
static uint16_t get16(const uint8_t *p) { return p[0] | (p[1] << 8); }

void pkt_encode(const pkt_report_t *r, pkt_mac_fn mac, uint8_t out[PKT_SIZE])
{
    uint8_t tag[32];
    memset(out, 0, PKT_SIZE);
    out[0] = 'C';
    out[1] = 1;
    out[2] = r->node_id;
    out[3] = r->flags;
    out[4] = r->activity;
    put16(out + 5, r->seq & 0xffff);
    put16(out + 7, r->seq >> 16);
    put16(out + 9, (uint16_t)r->motion_x1000);
    put16(out + 11, (uint16_t)r->atten_x10);
    out[13] = r->bpm_x4;
    out[14] = r->conf_pct;
    out[15] = (uint8_t)r->rssi;
    out[16] = r->entity;
    out[17] = r->fps;
    out[18] = r->retries;
    out[19] = r->failed;
    mac(out, BODY, tag);
    memcpy(out + BODY, tag, PKT_TAG);
}

bool pkt_decode(const uint8_t in[PKT_SIZE], pkt_mac_fn mac, pkt_report_t *r)
{
    uint8_t tag[32], diff = 0;
    if (in[0] != 'C' || in[1] != 1) return false;
    mac(in, BODY, tag);
    for (int i = 0; i < PKT_TAG; i++) diff |= tag[i] ^ in[BODY + i];
    if (diff) return false;
    r->node_id = in[2];
    r->flags = in[3];
    r->activity = in[4];
    r->seq = get16(in + 5) | ((uint32_t)get16(in + 7) << 16);
    r->motion_x1000 = (int16_t)get16(in + 9);
    r->atten_x10 = (int16_t)get16(in + 11);
    r->bpm_x4 = in[13];
    r->conf_pct = in[14];
    r->rssi = (int8_t)in[15];
    r->entity = in[16];
    r->fps = in[17];
    r->retries = in[18];
    r->failed = in[19];
    return true;
}
