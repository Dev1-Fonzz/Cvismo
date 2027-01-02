/* SPDX-License-Identifier: MIT */
#include "hub.h"
#include <math.h>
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

static uint16_t s_hour_seen[24], s_hour_present[24];
static uint32_t s_hour_id[24], s_last_second;
static int s_snr, s_rssi, s_noise;
static hub_frame_t s_frames[HUB_FRAMES];
static uint32_t s_seq, s_dropped, s_rejected;
static int64_t s_last_frame_us, s_saved_us;
#define SAVE_EVERY_US (600LL * 1000000)     /* spare the flash */

static bool s_online[HUB_LINKS];

static void push_event(uint32_t now, int node, int type)
{
    s_events[s_event_head] = (hub_event_t){ now, node, type };
    s_event_head = (s_event_head + 1) % HUB_EVENTS;
    if (s_event_count < HUB_EVENTS) s_event_count++;
}

/* Call with the lock held: counts one sample per second into hourly buckets. */
static void count_second(void)
{
    uint32_t now = esp_timer_get_time() / 1000000;
    if (now == s_last_second) return;
    s_last_second = now;
    uint32_t hour = now / 3600;
    int slot = hour % 24;
    if (s_hour_id[slot] != hour) {
        s_hour_id[slot] = hour;
        s_hour_seen[slot] = s_hour_present[slot] = 0;
    }
    for (int i = 1; i < HUB_LINKS; i++) {
        if (s_online[i] && now - s_links[i].updated_us / 1000000 > 10) {
            s_online[i] = false;
            push_event(now, i, 4);
        }
    }
    bool present = false;
    for (int i = 0; i < HUB_LINKS; i++)
        present |= s_links[i].seen && s_links[i].presence && now - s_links[i].updated_us / 1000000 < 5;
    s_hour_seen[slot]++;
    s_hour_present[slot] += present;
}

#define LOCK()   xSemaphoreTake(s_lock, portMAX_DELAY)
#define UNLOCK() xSemaphoreGive(s_lock)

void hub_init(void)
{
    s_lock = xSemaphoreCreateMutex();
    dsp_init(&s_dsp);
    s_dsp.strict = config_get()->threshold / 100.0f;
    size_t len = sizeof(s_dsp.base);
    if (config_load_blob("base", &s_dsp.base, &len) != ESP_OK || len != sizeof(s_dsp.base)
        || s_dsp.base.version != DSP_BASE_VERSION) {
        memset(&s_dsp.base, 0, sizeof(s_dsp.base));
    }
}

void hub_set_threshold(int percent)
{
    LOCK();
    s_dsp.strict = percent / 100.0f;
    UNLOCK();
}

void hub_feed(int64_t t_us, int rssi, int noise_floor, const uint8_t iq[HUB_IQ], bool first_invalid)
{
    static float amp[DSP_SUBCARRIERS], phase[DSP_SUBCARRIERS];   /* only the DSP task calls this */
    for (int i = 0; i < DSP_SUBCARRIERS; i++) {
        float im = (int8_t)iq[2 * i], re = (int8_t)iq[2 * i + 1];
        bool bad = first_invalid && i < 2;
        amp[i] = bad ? 0 : sqrtf(re * re + im * im);
        phase[i] = bad ? 0 : atan2f(im, re);
    }
    bool save_base = false;
    LOCK();
    hub_frame_t *f = &s_frames[s_seq % HUB_FRAMES];
    *f = (hub_frame_t){ .seq = s_seq, .ms = t_us / 1000, .rssi = rssi, .noise = noise_floor };
    memcpy(f->iq, iq, HUB_IQ);
    s_seq++;
    if (s_last_frame_us && t_us - s_last_frame_us > 3000000) dsp_restart(&s_dsp, true);
    s_last_frame_us = t_us;
    s_rssi = rssi;
    s_noise = noise_floor;
    bool was_forced = s_dsp.calib_left > 0;
    if (dsp_feed(&s_dsp, t_us, rssi, amp, phase)) {
        const float loss = s_seq ? 100.0f * (s_dropped + s_rejected + s_dsp.outliers) / (s_seq + s_dropped + s_rejected) : 0;
        const int quality = dsp_quality_score(s_dsp.fps, rssi, loss);
        /* A user calibration is stored at once; automatic ones at most every 10 minutes. */
        bool forced_done = was_forced && s_dsp.calib_left == 0;
        save_base = forced_done || (s_dsp.auto_saved && (!s_saved_us || t_us - s_saved_us >= SAVE_EVERY_US));
        if (save_base) {
            s_saved_us = t_us;
            s_dsp.auto_saved = false;
        }
        s_links[0] = (hub_link_t){
            .seen = true, .presence = s_dsp.presence, .fall = s_dsp.fall_suspected,
            .calibrated = s_dsp.base.valid, .activity = s_dsp.activity, .entity = s_dsp.entity,
            .motion = s_dsp.motion, .bpm = s_dsp.breath_bpm, .conf = s_dsp.breath_conf,
            .noise = s_dsp.base.valid ? s_dsp.base.noise : 0, .atten_db = s_dsp.atten_db, .rssi = s_dsp.rssi, .updated_us = esp_timer_get_time(),
            .anomaly = s_dsp.base.valid ? dsp_anomaly(s_dsp.motion, s_dsp.base.noise, s_dsp.strict) : 0,
            .certainty = s_dsp.base.valid ? dsp_certainty(s_dsp.motion, s_dsp.base.noise, s_dsp.strict, quality) : 0,
        };
        note_events(0, s_dsp.presence, s_dsp.fall_suspected);
        s_snr = rssi - noise_floor;
        count_second();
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
    if (!s_online[node_id]) {
        s_online[node_id] = true;
        push_event(s_links[node_id].updated_us / 1000000, node_id, 3);
    }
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

void hub_get_physics(float out[HUB_PHYSICS])
{
    LOCK();
    const float v[HUB_PHYSICS] = { s_dsp.atten_db, s_dsp.selectivity, s_dsp.rate_hz, s_dsp.deviation,
                                   s_dsp.delay_ns, s_dsp.k_db, s_dsp.speed_ms, s_dsp.fps, s_snr };
    memcpy(out, v, sizeof(v));
    UNLOCK();
}

void hub_get_hours(int out[24])
{
    uint32_t hour = esp_timer_get_time() / 3600000000LL;
    LOCK();
    for (int i = 0; i < 24; i++) {
        uint32_t h = hour - 23 + i;
        int slot = h % 24;
        bool valid = hour + i >= 23 && s_hour_id[slot] == h && s_hour_seen[slot];
        out[i] = valid ? s_hour_present[slot] * 100 / s_hour_seen[slot] : -1;
    }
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

bool hub_frame_after(uint32_t since, hub_frame_t *out)
{
    LOCK();
    uint32_t oldest = s_seq > HUB_FRAMES ? s_seq - HUB_FRAMES : 0;
    if (since < oldest || since > s_seq) since = oldest;
    bool have = since < s_seq;
    if (have) *out = s_frames[since % HUB_FRAMES];
    UNLOCK();
    return have;
}

void hub_count_loss(bool dropped)
{
    if (dropped) s_dropped++;
    else s_rejected++;
}

void hub_get_quality(hub_quality_t *q)
{
    LOCK();
    int age = s_last_frame_us ? (esp_timer_get_time() - s_last_frame_us) / 1000 : -1;
    *q = (hub_quality_t){ .fps = s_dsp.fps, .rssi = s_rssi, .noise = s_noise, .age_ms = age,
                          .frames = s_seq, .dropped = s_dropped, .rejected = s_rejected, .outliers = s_dsp.outliers };
    const uint32_t bad = s_dropped + s_rejected + s_dsp.outliers, all = s_seq + s_dropped + s_rejected;
    if (age >= 0 && age <= 3000) q->score = dsp_quality_score(s_dsp.fps, s_rssi, all ? 100.0f * bad / all : 0);
    UNLOCK();
    if (age < 0 || age > 3000) q->level = 0;
    else if (q->rssi < -75 || (q->fps > 0 && q->fps < 8)) q->level = 1;
    else if (q->rssi < -67 || q->fps < 15) q->level = 2;
    else q->level = 3;
}

void hub_invalidate(void)
{
    LOCK();
    dsp_restart(&s_dsp, false);
    s_links[0].seen = false;
    UNLOCK();
}

void hub_forget_baseline(void)
{
    hub_invalidate();
    LOCK();
    dsp_baseline_t empty = s_dsp.base;
    UNLOCK();
    config_save_blob("base", &empty, sizeof(empty));
}

void hub_calibrate(int seconds)
{
    LOCK();
    dsp_calibrate(&s_dsp, seconds);
    UNLOCK();
}

void hub_get_learning(int *forced_left, int *learned)
{
    LOCK();
    *forced_left = s_dsp.calib_left / DSP_RATE_HZ;
    *learned = s_dsp.sec_count;
    UNLOCK();
}
