#include "radio.h"
#include <math.h>
#include "config.h"
#include "hub.h"
#include "nrf24.h"
#include "packet.h"
#include "esp_random.h"
#include "mbedtls/md.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static volatile bool s_ready;

static void mac_fn(const uint8_t *data, size_t len, uint8_t out[32])
{
    mbedtls_md_hmac(mbedtls_md_info_from_type(MBEDTLS_MD_SHA256),
                    config_get()->radio_key, 32, data, len, out);
}

static void gateway_task(void *arg)
{
    static uint32_t last_seq[HUB_LINKS];
    uint8_t raw[PKT_SIZE];
    for (;;) {
        while (nrf24_receive(raw)) {
            pkt_report_t r;
            if (!pkt_decode(raw, mac_fn, &r) || r.node_id < 1 || r.node_id >= HUB_LINKS) continue;
            if (r.seq <= last_seq[r.node_id]) continue;   /* replay or duplicate */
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
    for (;;) {
        hub_get_links(links);
        const hub_link_t *l = &links[0];
        if (l->seen) {
            pkt_report_t r = {
                .node_id = cfg->node_id, .seq = ++seq, .activity = l->activity, .entity = l->entity,
                .flags = (l->presence ? 1 : 0) | (l->fall ? 2 : 0) | (l->calibrated ? 4 : 0),
                .motion_x1000 = fminf(l->motion * 1000, 32000),
                .atten_x10 = fmaxf(fminf(l->atten_db * 10, 1000), -1000),
                .bpm_x4 = l->bpm * 4, .conf_pct = l->conf * 100, .rssi = l->rssi,
            };
            pkt_encode(&r, mac_fn, raw);
            nrf24_send(raw);
        }
        /* Jitter keeps several nodes from colliding repeatedly. */
        vTaskDelay(pdMS_TO_TICKS(900 + esp_random() % 200));
    }
}

void radio_start(bool gateway)
{
    s_ready = nrf24_init(gateway);
    if (s_ready) xTaskCreate(gateway ? gateway_task : node_task, "radio", 4096, NULL, 4, NULL);
}

bool radio_ready(void) { return s_ready; }
