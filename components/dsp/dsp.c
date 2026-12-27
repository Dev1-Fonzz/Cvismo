#include "dsp.h"
#include <math.h>
#include <string.h>

#define PI_F 3.14159265f
#define BREATH_MIN_CONF 0.50f  /* pure noise peaks near 0.43 */
#define FALL_QUIET_SAMPLES (8 * DSP_RATE_HZ)
#define AUTO_QUIET_S   60     /* quiet time before calibrating by itself */
#define ACCEPT_CHANGE_S 300   /* a static change this old becomes the new normal */

void dsp_init(dsp_t *d)
{
    memset(d, 0, sizeof(*d));
}

void dsp_calibrate(dsp_t *d, int seconds)
{
    d->calib_left = seconds * DSP_RATE_HZ;
    d->calib_noise_sum = 0;
    d->calib_noise_n = 0;
    d->base.valid = 0;
    memset(d->base.profile, 0, sizeof(d->base.profile));
    d->base.rssi = 0;
}

static float sample_at(const float *ring, int head, int back)
{
    return ring[(head - 1 - back + DSP_HISTORY) % DSP_HISTORY];
}

/* Share of the spectrum [from, to] held by the strongest peak inside [lo, hi]. */
static float periodicity(const float *x, int n, float rate_hz, float from, float to, float step,
                         float lo, float hi, float *peak_hz)
{
    *peak_hz = 0;
    if (n < (int)(rate_hz * 20)) return 0;
    float mean = 0, slope = 0, sxx = 0, mid = (n - 1) / 2.0f;
    for (int i = 0; i < n; i++) mean += x[i];
    mean /= n;
    for (int i = 0; i < n; i++) {
        slope += (i - mid) * (x[i] - mean);
        sxx += (i - mid) * (i - mid);
    }
    slope /= sxx;

    float total = 0, best = 0, best_f = 0, power[220];
    int bins = 0, best_i = 0;
    /* Window once, then one Goertzel pass per frequency (cheap enough for the ESP32). */
    static float v[DSP_HISTORY];
    if (n > DSP_HISTORY) return 0;
    for (int i = 0; i < n; i++) {
        float w = 0.5f - 0.5f * cosf(2 * PI_F * i / (n - 1));
        v[i] = (x[i] - mean - slope * (i - mid)) * w;
    }
    for (float f = from; f <= to && bins < 220; f += step, bins++) {
        float coeff = 2 * cosf(2 * PI_F * f / rate_hz), s1 = 0, s2 = 0;
        for (int i = 0; i < n; i++) {
            float s0 = v[i] + coeff * s1 - s2;
            s2 = s1;
            s1 = s0;
        }
        power[bins] = s1 * s1 + s2 * s2 - coeff * s1 * s2;
        total += power[bins];
        if (f >= lo && f <= hi && power[bins] > best) {
            best = power[bins];
            best_f = f;
            best_i = bins;
        }
    }
    if (total <= 1e-9f) return 0;
    float lobe = best;
    for (int k = 1; k <= 3; k++) {
        if (best_i - k >= 0) lobe += power[best_i - k];
        if (best_i + k < bins) lobe += power[best_i + k];
    }
    *peak_hz = best_f;
    return lobe / total;
}

/* Breathing: 0.1-0.5 Hz (6-30 breaths/min). */
bool dsp_breathing(const float *x, int n, float rate_hz, float *bpm, float *conf)
{
    float hz;
    *conf = periodicity(x, n, rate_hz, 0.05f, 1.0f, 0.01f, 0.1f, 0.5f, &hz);
    *bpm = *conf >= BREATH_MIN_CONF ? hz * 60.0f : 0;
    return *bpm > 0;
}

/* A steady rhythm faster than breathing over 30 s points to a machine, not a body. */
static bool machine_rhythm(const dsp_t *d)
{
    static float x[DSP_HISTORY];
    int top = 0;
    for (int g = 1; g < DSP_GROUPS; g++) if (d->fluct[g] > d->fluct[top]) top = g;
    for (int i = 0; i < DSP_HISTORY; i++) x[i] = sample_at(d->hist[top], d->head, DSP_HISTORY - 1 - i);
    float hz;
    return periodicity(x, DSP_HISTORY, DSP_RATE_HZ, 0.3f, 4.5f, 0.02f, 0.6f, 4.0f, &hz) > 0.75f;
}

/* Take the last 30 s (known quiet) as the empty-room reference. */
static void adopt_baseline(dsp_t *d)
{
    for (int g = 0; g < DSP_GROUPS; g++) {
        float m = 0;
        for (int i = 0; i < DSP_HISTORY; i++) m += sample_at(d->hist[g], d->head, i);
        d->base.profile[g] = m / DSP_HISTORY;
    }
    float r = 0;
    for (int i = 0; i < DSP_HISTORY; i++) r += sample_at(d->rssi_hist, d->head, i);
    d->base.rssi = r / DSP_HISTORY;
    d->base.noise = d->motion;
    d->base.valid = 1;
    d->quiet_s = 0;
    d->change_s = 0;
}

static void analyse(dsp_t *d)
{
    float motion = 0;
    int win = d->count < DSP_MOTION_WIN ? d->count : DSP_MOTION_WIN;
    for (int g = 0; g < DSP_GROUPS; g++) {
        float m = 0, v = 0;
        for (int i = 0; i < win; i++) m += sample_at(d->hist[g], d->head, i);
        m /= win;
        for (int i = 0; i < win; i++) {
            float e = sample_at(d->hist[g], d->head, i) - m;
            v += e * e;
        }
        d->fluct[g] = sqrtf(v / win);
        motion += d->fluct[g];
    }
    d->motion = motion / DSP_GROUPS;

    /* Fluctuation rate: mean crossings of the liveliest band (a rough speed cue). */
    int top = 0;
    for (int g = 1; g < DSP_GROUPS; g++) if (d->fluct[g] > d->fluct[top]) top = g;
    float mean = 0;
    int crossings = 0;
    for (int i = 0; i < win; i++) mean += sample_at(d->hist[top], d->head, i);
    mean /= win;
    for (int i = 1; i < win; i++)
        crossings += (sample_at(d->hist[top], d->head, i) > mean) != (sample_at(d->hist[top], d->head, i - 1) > mean);
    d->rate_hz = crossings * DSP_RATE_HZ / (2.0f * win);

    float rssi = 0;
    for (int i = 0; i < win; i++) rssi += sample_at(d->rssi_hist, d->head, i);
    d->rssi = rssi / win;

    d->deviation = 0;
    d->atten_db = 0;
    d->selectivity = 0;
    if (d->base.valid) {
        for (int g = 0; g < DSP_GROUPS; g++) {
            d->deviation += fabsf(sample_at(d->hist[g], d->head, 0) - d->base.profile[g]);
        }
        d->deviation /= DSP_GROUPS;
        d->atten_db = d->base.rssi - d->rssi;
        /* Selectivity: how unevenly the bands changed (multipath effect). */
        float diff[DSP_GROUPS], avg = 0, var = 0;
        for (int g = 0; g < DSP_GROUPS; g++) {
            diff[g] = sample_at(d->hist[g], d->head, 0) - d->base.profile[g];
            avg += diff[g] / DSP_GROUPS;
        }
        for (int g = 0; g < DSP_GROUPS; g++) var += (diff[g] - avg) * (diff[g] - avg);
        d->selectivity = sqrtf(var / DSP_GROUPS);
    }

    /* Thresholds scale with the measured empty-room noise. */
    /* Quietest level seen so far; creeps up so it can follow a changing environment. */
    if (d->count >= DSP_MOTION_WIN) {
        float up = d->floor * 1.002f;
        d->floor = d->floor > 0 && up < d->motion ? up : d->motion;
    }
    float measured = d->base.valid ? d->base.noise : d->floor * 1.3f;
    float noise = measured > 0.005f ? measured : (d->base.valid || d->count >= 100 ? 0.005f : 0.03f);
    bool moving = d->motion > noise * 2.0f;

    d->breath_bpm = 0;
    d->breath_conf = 0;
    if (!moving && d->count >= DSP_HISTORY) {
        static float x[DSP_HISTORY];
        for (int g = 0; g < DSP_GROUPS; g++) {
            float bpm, conf;
            for (int i = 0; i < DSP_HISTORY; i++) x[i] = sample_at(d->hist[g], d->head, DSP_HISTORY - 1 - i);
            if (dsp_breathing(x, DSP_HISTORY, DSP_RATE_HZ, &bpm, &conf) && conf > d->breath_conf) {
                d->breath_bpm = bpm;
                d->breath_conf = conf;
            }
        }
    }

    bool changed = d->base.valid && (d->deviation > noise * 4.0f || fabsf(d->atten_db) > 3.0f);
    bool rhythm = moving && d->count >= DSP_HISTORY && d->motion < noise * 9.0f && machine_rhythm(d);
    bool body = d->breath_bpm > 0 || (moving && !rhythm && d->motion > noise * 5.0f);
    if (body) d->human_s = 30;
    else if (d->human_s > 0) d->human_s--;

    if (rhythm) d->entity = ENT_MACHINE;
    else if (body || (d->human_s > 0 && (moving || changed))) d->entity = ENT_HUMAN;
    else if (moving) d->entity = ENT_UNKNOWN;
    else if (changed) d->entity = ENT_CHANGE;
    else d->entity = ENT_NONE;

    /* A fan or a moved chair is not a person. */
    d->presence = d->entity == ENT_HUMAN || d->entity == ENT_UNKNOWN;
    if (!d->presence) d->activity = ACT_EMPTY;
    else if (d->motion > noise * 5.0f) d->activity = ACT_WALKING;
    else if (moving) d->activity = ACT_SLOW;
    else d->activity = ACT_STILL;

    /* Self-calibration: after a long quiet spell, or when a static change has settled. */
    bool quiet = d->breath_bpm == 0 && d->motion < d->floor * 1.6f;
    d->quiet_s = quiet && !d->base.valid ? d->quiet_s + 1 : 0;
    d->change_s = d->entity == ENT_CHANGE ? d->change_s + 1 : 0;
    if (d->count >= DSP_HISTORY && d->calib_left == 0
        && (d->quiet_s >= AUTO_QUIET_S || d->change_s >= ACCEPT_CHANGE_S)) {
        adopt_baseline(d);
        d->auto_saved = true;
    }

    /* Experimental fall heuristic: violent burst, then stillness. */
    if (d->motion > noise * 9.0f) {
        d->fall_timer = FALL_QUIET_SAMPLES;
        d->fall_suspected = false;
    } else if (d->fall_timer > 0) {
        if (moving && d->fall_timer < FALL_QUIET_SAMPLES - 3 * DSP_RATE_HZ) d->fall_timer = 0;
        else {
            d->fall_timer -= DSP_RATE_HZ;
            if (d->fall_timer <= 0 && d->presence) d->fall_suspected = true;
        }
    }
    if (d->activity == ACT_WALKING) d->fall_suspected = false;

    /* Slow drift tracking, only while the room looks empty. */
    if (d->base.valid && d->entity == ENT_NONE) {
        for (int g = 0; g < DSP_GROUPS; g++) {
            d->base.profile[g] += 0.002f * (sample_at(d->hist[g], d->head, 0) - d->base.profile[g]);
        }
        d->base.rssi += 0.002f * (d->rssi - d->base.rssi);
    }
}

static void calibrate_step(dsp_t *d)
{
    if (d->calib_left <= 0) return;
    for (int g = 0; g < DSP_GROUPS; g++) d->base.profile[g] += sample_at(d->hist[g], d->head, 0);
    d->base.rssi += sample_at(d->rssi_hist, d->head, 0);
    d->calib_noise_n++;
    if (d->count >= DSP_MOTION_WIN && d->calib_noise_n % DSP_RATE_HZ == 0) d->calib_noise_sum += d->motion;
    if (--d->calib_left == 0) {
        for (int g = 0; g < DSP_GROUPS; g++) d->base.profile[g] /= d->calib_noise_n;
        d->base.rssi /= d->calib_noise_n;
        int seconds = d->calib_noise_n / DSP_RATE_HZ;
        d->base.noise = seconds ? d->calib_noise_sum / seconds : 0;
        d->base.valid = 1;
    }
}

bool dsp_feed(dsp_t *d, int64_t t_us, int rssi, const float amp[DSP_SUBCARRIERS])
{
    /* Usable LLTF subcarriers: 1..26 and 38..63 (DC and guard bands skipped). */
    float mean = 0;
    int used = 0;
    for (int i = 2; i < DSP_SUBCARRIERS; i++) {
        if (i > 26 && i < 38) continue;
        mean += amp[i];
        used++;
    }
    mean /= used;
    if (mean < 0.5f) return false;

    bool produced = false;
    if (d->acc_n && t_us - d->bin_start_us >= 1000000 / DSP_RATE_HZ) {
        for (int g = 0; g < DSP_GROUPS; g++) d->hist[g][d->head] = d->acc[g] / d->acc_n;
        d->rssi_hist[d->head] = d->acc_rssi / d->acc_n;
        d->head = (d->head + 1) % DSP_HISTORY;
        if (d->count < DSP_HISTORY) d->count++;
        memset(d->acc, 0, sizeof(d->acc));
        d->acc_rssi = 0;
        d->acc_n = 0;
        if (d->head % DSP_RATE_HZ == 0) analyse(d);
        calibrate_step(d);
        produced = true;
    }
    if (!d->acc_n) d->bin_start_us = t_us;

    /* Normalising by the frame mean removes automatic gain control steps. */
    int k = 0;
    float group[DSP_GROUPS] = {0};
    int n[DSP_GROUPS] = {0};
    for (int i = 2; i < DSP_SUBCARRIERS; i++) {
        if (i > 26 && i < 38) continue;
        int g = k++ * DSP_GROUPS / used;
        group[g] += amp[i] / mean;
        n[g]++;
    }
    for (int g = 0; g < DSP_GROUPS; g++) d->acc[g] += group[g] / n[g];
    d->acc_rssi += rssi;
    d->acc_n++;
    return produced;
}

