/* SPDX-License-Identifier: MIT */
/* Portable signal processing. No ESP-IDF dependencies, so it is tested on the host. */
#pragma once
#include <stdbool.h>
#include <stdint.h>

#define DSP_SUBCARRIERS 64
#define DSP_GROUPS      8
#define DSP_RATE_HZ     10
#define DSP_HISTORY     300      /* 30 s at 10 Hz */
#define DSP_MOTION_WIN  20       /* 2 s */
#define DSP_RAW         64       /* frames kept at full rate for speed estimation */

typedef enum { ACT_EMPTY, ACT_STILL, ACT_SLOW, ACT_WALKING } dsp_activity_t;

/* What is causing the signal change. CHANGE = static difference: object/door moved, or a very still body. */
typedef enum { ENT_NONE, ENT_HUMAN, ENT_MACHINE, ENT_CHANGE, ENT_UNKNOWN } dsp_entity_t;

typedef struct {
    float profile[DSP_GROUPS];   /* empty-room spectral shape */
    float rssi;
    float noise;                 /* empty-room motion level */
    uint8_t valid, version;    /* noise = upper (p90) motion level of a quiet room */
} dsp_baseline_t;

#define DSP_BASE_VERSION 2
#define DSP_QUIET_WIN    60   /* seconds examined for self-calibration */

typedef struct {
    float hist[DSP_GROUPS][DSP_HISTORY];
    float rssi_hist[DSP_HISTORY];
    float phase_hist[DSP_GROUPS][DSP_HISTORY];
    float acc_phase[DSP_GROUPS];
    float raw[DSP_GROUPS][DSP_RAW];
    int64_t raw_t[DSP_RAW];
    int raw_head, raw_count;
    float last_phase[DSP_SUBCARRIERS];
    /* physics outputs */
    float delay_ns;   /* RMS spread of echo arrival times (coarse: 20 MHz) */
    float k_db;       /* steady path power vs fluctuating scatter */
    float speed_ms;   /* from Doppler-like fluctuation, rough */
    float fps;        /* CSI frames per second */
    bool has_phase;
    int head, count;
    float acc[DSP_GROUPS], acc_rssi;
    int acc_n;
    int64_t bin_start_us;
    dsp_baseline_t base;
    int calib_left;
    float calib_noise_sum;
    int calib_noise_n;
    int fall_timer;
    /* automatic calibration and entity memory (seconds) */
    float sec_motion[DSP_QUIET_WIN];
    int sec_count, sec_head;
    int moving_s, changed_s, change_s, human_s;
    dsp_entity_t entity;
    bool auto_saved;           /* a new baseline is waiting to be stored */
    float strict;              /* detection threshold factor; 0 means 1 (default) */
    uint32_t outliers;         /* frames refused as physically implausible */
    /* outputs, refreshed once per second */
    float fluct[DSP_GROUPS], rate_hz, selectivity;
    float motion, deviation, atten_db, breath_bpm, breath_conf, rssi;
    bool presence, fall_suspected;
    dsp_activity_t activity;
} dsp_t;

void dsp_init(dsp_t *d);
/* Drop buffered signal (after a gap). keep_baseline = false forces relearning. */
void dsp_restart(dsp_t *d, bool keep_baseline);
/* phase may be NULL. Returns true each time a new 10 Hz sample was produced. */
bool dsp_feed(dsp_t *d, int64_t t_us, int rssi, const float amp[DSP_SUBCARRIERS],
              const float phase[DSP_SUBCARRIERS]);
void dsp_calibrate(dsp_t *d, int seconds);   /* forced calibration, used by tests */
bool dsp_breathing(const float *x, int n, float rate_hz, float *bpm, float *conf);

/* Explainable scores, 0-100. loss = share of frames dropped or rejected, percent. */
int dsp_quality_score(float fps, int rssi, float loss);
/* motion relative to the detection threshold: 1.0 is exactly at it. */
float dsp_anomaly(float motion, float noise, float strict);
/* How much to trust the present / absent decision: reading quality and distance from the threshold. */
int dsp_certainty(float motion, float noise, float strict, int quality);
