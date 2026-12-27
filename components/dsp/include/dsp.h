/* Portable signal processing. No ESP-IDF dependencies, so it is tested on the host. */
#pragma once
#include <stdbool.h>
#include <stdint.h>

#define DSP_SUBCARRIERS 64
#define DSP_GROUPS      8
#define DSP_RATE_HZ     10
#define DSP_HISTORY     300      /* 30 s at 10 Hz */
#define DSP_MOTION_WIN  20       /* 2 s */

typedef enum { ACT_EMPTY, ACT_STILL, ACT_SLOW, ACT_WALKING } dsp_activity_t;

/* What is causing the signal change. CHANGE = static difference: object/door moved, or a very still body. */
typedef enum { ENT_NONE, ENT_HUMAN, ENT_MACHINE, ENT_CHANGE, ENT_UNKNOWN } dsp_entity_t;

typedef struct {
    float profile[DSP_GROUPS];   /* empty-room spectral shape */
    float rssi;
    float noise;                 /* empty-room motion level */
    uint8_t valid;
} dsp_baseline_t;

typedef struct {
    float hist[DSP_GROUPS][DSP_HISTORY];
    float rssi_hist[DSP_HISTORY];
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
    float floor;
    int quiet_s, change_s, human_s;
    dsp_entity_t entity;
    bool auto_saved;           /* a new baseline is waiting to be stored */
    /* outputs, refreshed once per second */
    float fluct[DSP_GROUPS], rate_hz, selectivity;
    float motion, deviation, atten_db, breath_bpm, breath_conf, rssi;
    bool presence, fall_suspected;
    dsp_activity_t activity;
} dsp_t;

void dsp_init(dsp_t *d);
/* Returns true each time a new 10 Hz sample was produced. */
bool dsp_feed(dsp_t *d, int64_t t_us, int rssi, const float amp[DSP_SUBCARRIERS]);
void dsp_calibrate(dsp_t *d, int seconds);   /* forced calibration, used by tests */
bool dsp_breathing(const float *x, int n, float rate_hz, float *bpm, float *conf);
