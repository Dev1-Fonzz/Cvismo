/* SPDX-License-Identifier: MIT */
/* Thread-safe state shared by CSI, radio and web. */
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "dsp.h"

#define HUB_LINKS 7   /* 0 = gateway, 1..6 = remote nodes */

typedef struct {
    bool seen, presence, fall, calibrated;
    uint8_t activity, entity;
    float motion, bpm, conf, atten_db, rssi;
    float noise;                /* quiet-room motion level; 0 until calibrated or for nodes */
    int64_t updated_us;
    float anomaly;              /* gateway link only */
    uint8_t certainty;
} hub_link_t;

#define HUB_EVENTS 32
typedef struct { uint32_t uptime_s; uint8_t node, type; } hub_event_t;   /* type: 0 empty, 1 presence, 2 fall, 3 node online, 4 node offline */

#define HUB_FRAMES  128
#define HUB_IQ      128     /* 64 subcarriers, I/Q bytes exactly as the radio gave them */
typedef struct { uint32_t seq, ms; int8_t rssi, noise; uint8_t iq[HUB_IQ]; } hub_frame_t;
typedef struct {
    int level;              /* 0 no data, 1 poor, 2 fair, 3 good */
    float fps;
    int rssi, noise, age_ms;
    uint32_t frames, dropped, rejected, outliers;
    int score;
} hub_quality_t;

void hub_init(void);
void hub_set_threshold(int percent);        /* 100 = default, higher = fewer detections */
/* Recording: copy the oldest buffered frame with seq >= since. */
bool hub_frame_after(uint32_t since, hub_frame_t *out);
void hub_count_loss(bool dropped);          /* true = queue full, false = bad frame */
void hub_get_quality(hub_quality_t *out);
void hub_invalidate(void);                  /* router changed: relearn */
void hub_forget_baseline(void);             /* ...and erase the stored one */
void hub_calibrate(int seconds);
/* seconds left of a forced calibration; learned = seconds observed of the 60 needed */
void hub_get_learning(int *forced_left, int *learned);
/* Oldest first; returns the number of events. */
int  hub_events(hub_event_t out[HUB_EVENTS]);
void hub_feed(int64_t t_us, int rssi, int noise_floor, const uint8_t iq[HUB_IQ], bool first_invalid);
void hub_remote(int node_id, const hub_link_t *link);
void hub_get_links(hub_link_t out[HUB_LINKS]);
void hub_get_spectrum(float out[DSP_GROUPS]);
/* loss dB, selectivity, rate Hz, change, delay spread ns, K dB, speed m/s, frames/s, SNR dB */
#define HUB_PHYSICS 9
void hub_get_physics(float out[HUB_PHYSICS]);
/* Share of each of the last 24 hours with somebody present, oldest first; -1 = no data. */
void hub_get_hours(int out[24]);
