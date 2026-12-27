#include "hub.h"
#include <string.h>
#include "config.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"

static dsp_t s_dsp;
static hub_link_t s_links[HUB_LINKS];
static SemaphoreHandle_t s_lock;

static hub_event_t s_events[HUB_EVENTS];
static int s_event_head, s_event_count;
static bool s_was_present[HUB_LINKS], s_was_fall[HUB_LINKS];
static uint32_t s_changed_at[HUB_LINKS];

/* Call with the lock held. Presence changes are debounced by 5 s. */
static void note_events(int node, bool presence, bool fall)
{
    uint32_t now = esp_timer_get_time() / 1000000;
    int type = -1;
    if (fall && !s_was_fall[node]) type = 2;
    else if (presence != s_was_present[node] && now - s_changed_at[node] >= 5) {
        type = presence;
        s_was_present[node] = presence;
        s_changed_at[node] = now;
    }
    s_was_fall[node] = fall;
    if (type < 0) return;
    s_events[s_event_head] = (hub_event_t){ now, node, type };
    s_event_head = (s_event_head + 1) % HUB_EVENTS;
    if (s_event_count < HUB_EVENTS) s_event_count++;
}

#define LOCK()   xSemaphoreTake(s_lock, portMAX_DELAY)
#define UNLOCK() xSemaphoreGive(s_lock)

void hub_init(void)
{
    s_lock = xSemaphoreCreateMutex();
    dsp_init(&s_dsp);
    size_t len = sizeof(s_dsp.base);
    if (config_load_blob("base", &s_dsp.base, &len) != ESP_OK || len != sizeof(s_dsp.base)) {
        memset(&s_dsp.base, 0, sizeof(s_dsp.base));
    }
}

void hub_feed(int64_t t_us, int rssi, const float amp[DSP_SUBCARRIERS])
{
    bool save_base = false;
    LOCK();
    if (dsp_feed(&s_dsp, t_us, rssi, amp)) {
        save_base = s_dsp.auto_saved;
        s_dsp.auto_saved = false;
        s_links[0] = (hub_link_t){
            .seen = true, .presence = s_dsp.presence, .fall = s_dsp.fall_suspected,
            .calibrated = s_dsp.base.valid, .activity = s_dsp.activity, .entity = s_dsp.entity,
            .motion = s_dsp.motion, .bpm = s_dsp.breath_bpm, .conf = s_dsp.breath_conf,
            .atten_db = s_dsp.atten_db, .rssi = s_dsp.rssi, .updated_us = esp_timer_get_time(),
        };
        note_events(0, s_dsp.presence, s_dsp.fall_suspected);
    }
    dsp_baseline_t base = s_dsp.base;
    UNLOCK();
    /* Flash writes happen outside the lock. */
    if (save_base) config_save_blob("base", &base, sizeof(base));
}

void hub_remote(int node_id, const hub_link_t *link)
{
    if (node_id < 1 || node_id >= HUB_LINKS) return;
    LOCK();
    s_links[node_id] = *link;
    s_links[node_id].seen = true;
    s_links[node_id].updated_us = esp_timer_get_time();
    note_events(node_id, link->presence, link->fall);
    UNLOCK();
}

void hub_get_links(hub_link_t out[HUB_LINKS])
{
    int64_t now = esp_timer_get_time();
    LOCK();
    memcpy(out, s_links, sizeof(s_links));
    UNLOCK();
    for (int i = 0; i < HUB_LINKS; i++) {
        if (out[i].seen && now - out[i].updated_us > 5000000) out[i].seen = false;
    }
}

void hub_get_spectrum(float out[DSP_GROUPS])
{
    LOCK();
    for (int g = 0; g < DSP_GROUPS; g++) {
        out[g] = s_dsp.count ? s_dsp.hist[g][(s_dsp.head - 1 + DSP_HISTORY) % DSP_HISTORY] : 0;
    }
    UNLOCK();
}

void hub_get_physics(float out[4])
{
    LOCK();
    out[0] = s_dsp.atten_db;
    out[1] = s_dsp.selectivity;
    out[2] = s_dsp.rate_hz;
    out[3] = s_dsp.deviation;
    UNLOCK();
}

int hub_events(hub_event_t out[HUB_EVENTS])
{
    LOCK();
    int n = s_event_count;
    for (int i = 0; i < n; i++) out[i] = s_events[(s_event_head - n + i + HUB_EVENTS) % HUB_EVENTS];
    UNLOCK();
    return n;
}
