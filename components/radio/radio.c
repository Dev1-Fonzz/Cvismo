/* SPDX-License-Identifier: MIT */
#include "radio.h"
#include <math.h>
#include <string.h>
#include "config.h"
#include "hub.h"
#include "nrf24.h"
#include "packet.h"
#include "replay.h"
#include "esp_random.h"
#include "esp_timer.h"
#include "mbedtls/md.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static volatile bool s_ready, s_gateway;
static volatile uint32_t s_refused, s_sent, s_send_failed;
static float s_occupancy[NRF24_CHANNELS];
static uint32_t s_sweeps;
static radio_node_t s_nodes[RADIO_NODES];
static int64_t s_heard[RADIO_NODES];

/* A sweep takes about 30 ms, shorter than a node keeps retrying. */
static void sweep(void)
{
    uint8_t hit[NRF24_CHANNELS];
    nrf24_sweep(hit);
    float weight = s_sweeps < 50 ? 1.0f / (s_sweeps + 1) : 0.02f;
    for (int i = 0; i < NRF24_CHANNELS; i++) s_occupancy[i] += weight * (hit[i] - s_occupancy[i]);
    s_sweeps++;
}

bool radio_spectrum(uint8_t percent[NRF24_CHANNELS], uint32_t *sweeps)
{
    if (!s_ready || !s_gateway) return false;
    for (int i = 0; i < NRF24_CHANNELS; i++) percent[i] = s_occupancy[i] * 100 + 0.5f;
    *sweeps = s_sweeps;
    return true;
}

void radio_nodes(radio_node_t out[RADIO_NODES])
{
    int64_t now = esp_timer_get_time();
    for (int i = 0; i < RADIO_NODES; i++) {
        out[i] = s_nodes[i];
        out[i].age_s = s_heard[i] ? (now - s_heard[i]) / 1000000 : -1;
    }
}

static void mac_fn(const uint8_t *data, size_t len, uint8_t out[32])
{
    mbedtls_md_hmac(mbedtls_md_info_from_type(MBEDTLS_MD_SHA256),
                    config_get()->radio_key, 32, data, len, out);
}

static bool save_floors(const uint32_t floor[REPLAY_SLOTS])
{
    return config_save_blob("replay", floor, REPLAY_SLOTS * sizeof(uint32_t)) == ESP_OK;
}

static void gateway_task(void *arg)
{
    static replay_t guard;
    uint32_t stored[REPLAY_SLOTS] = {0};
    size_t len = sizeof(stored);
    if (config_load_blob("replay", stored, &len) != ESP_OK || len != sizeof(stored)) memset(stored, 0, sizeof(stored));
    replay_init(&guard, stored, save_floors);
    static uint32_t last_seq[HUB_LINKS];
    uint8_t raw[PKT_SIZE];
    for (int tick = 0;; tick++) {
        if (tick % 25 == 0) sweep();
        while (nrf24_receive(raw)) {
            pkt_report_t r;
            if (!pkt_decode(raw, mac_fn, &r) || r.node_id < 1 || r.node_id >= HUB_LINKS) continue;
            if (!replay_accept(&guard, r.node_id, r.seq)) { s_refused++; continue; }
            radio_node_t *n = &s_nodes[r.node_id];
            /* The high half of seq is the boot count: only count gaps within one boot. */
            if (last_seq[r.node_id] >> 16 == r.seq >> 16) n->lost += r.seq - last_seq[r.node_id] - 1;
            n->received++;
            n->fps = r.fps;
            n->retries = r.retries;
            n->failed = r.failed;
            s_heard[r.node_id] = esp_timer_get_time();
            last_seq[r.node_id] = r.seq;
            hub_link_t l = {
                .presence = r.flags & 1, .fall = r.flags & 2, .calibrated = r.flags & 4,
                .activity = r.activity, .entity = r.entity, .motion = r.motion_x1000 / 1000.0f,
                .bpm = r.bpm_x4 / 4.0f, .conf = r.conf_pct / 100.0f,
                .atten_db = r.atten_x10 / 10.0f, .rssi = r.rssi,
            };
            hub_remote(r.node_id, &l);
        }
        vTaskDelay(pdMS_TO_TICKS(10));
    }
}

static void node_task(void *arg)
{
    const cv_config_t *cfg = config_get();
    uint32_t seq = (uint32_t)cfg->boot_count << 16;
    hub_link_t links[HUB_LINKS];
    uint8_t raw[PKT_SIZE];
    uint8_t failed = 0, retries = 0;
    for (;;) {
        hub_get_links(links);
        const hub_link_t *l = &links[0];
        if ((seq & 0xffff) == 0xffff) {       /* counter space used up: take a new one */
            if (config_next_counter() == ESP_OK) seq = (uint32_t)cfg->boot_count << 16;
        }
        if (l->seen && config_counter_ok() && (seq & 0xffff) != 0xffff) {
            pkt_report_t r = {
                .node_id = cfg->node_id, .seq = ++seq, .activity = l->activity, .entity = l->entity,
                .flags = (l->presence ? 1 : 0) | (l->fall ? 2 : 0) | (l->calibrated ? 4 : 0),
                .motion_x1000 = fminf(l->motion * 1000, 32000),
                .atten_x10 = fmaxf(fminf(l->atten_db * 10, 1000), -1000),
                .bpm_x4 = l->bpm * 4, .conf_pct = l->conf * 100, .rssi = l->rssi,
                .retries = retries, .failed = failed,
            };
            hub_quality_t q;
            hub_get_quality(&q);
            r.fps = fminf(q.fps, 255);
            pkt_encode(&r, mac_fn, raw);
            if (nrf24_send(raw)) s_sent++;
            else {
                s_send_failed++;
                if (failed < 255) failed++;
            }
            retries = nrf24_retries();
        }
        /* Jitter keeps several nodes from colliding repeatedly. */
        vTaskDelay(pdMS_TO_TICKS(900 + esp_random() % 200));
    }
}

void radio_status(radio_status_t *out)
{
    *out = (radio_status_t){ .ready = s_ready, .channel = config_get()->radio_channel,
                             .refused = s_refused, .sent = s_sent, .failed = s_send_failed };
}

void radio_start(bool gateway)
{
    s_gateway = gateway;
    nrf24_set_channel(config_get()->radio_channel);
    s_ready = nrf24_init(gateway);
    if (s_ready && !gateway && !config_get()->paired) return;   /* nothing to send with */
    if (s_ready) xTaskCreate(gateway ? gateway_task : node_task, "radio", 4096, NULL, 4, NULL);
}

bool radio_ready(void) { return s_ready; }
