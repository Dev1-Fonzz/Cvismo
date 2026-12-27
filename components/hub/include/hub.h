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
    int64_t updated_us;
} hub_link_t;

#define HUB_EVENTS 32
typedef struct { uint32_t uptime_s; uint8_t node, type; } hub_event_t;   /* type: 0 empty, 1 presence, 2 fall */

void hub_init(void);
/* Oldest first; returns the number of events. */
int  hub_events(hub_event_t out[HUB_EVENTS]);
void hub_feed(int64_t t_us, int rssi, const float amp[DSP_SUBCARRIERS]);
void hub_remote(int node_id, const hub_link_t *link);
void hub_get_links(hub_link_t out[HUB_LINKS]);
void hub_get_spectrum(float out[DSP_GROUPS]);
/* loss (dB), band selectivity, fluctuation rate (Hz), path change from empty room */
void hub_get_physics(float out[4]);
