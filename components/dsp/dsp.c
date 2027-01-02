/* SPDX-License-Identifier: MIT */
#include "dsp.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

#define PI_F 3.14159265f
#define BREATH_MIN_CONF 0.52f  /* pure noise peaks near 0.43 */
#define FALL_QUIET_SAMPLES (8 * DSP_RATE_HZ)
#define ACCEPT_CHANGE_S 300   /* a static change this old becomes the new normal */

void dsp_init(dsp_t *d)
{
    memset(d, 0, sizeof(*d));
}

void dsp_restart(dsp_t *d, bool keep_baseline)
{
    dsp_baseline_t base = d->base;
    int calib = d->calib_left;
    float strict = d->strict;
    uint32_t outliers = d->outliers;
    memset(d, 0, sizeof(*d));
    d->strict = strict;
    d->outliers = outliers;
    if (keep_baseline) d->base = base;
    if (calib) dsp_calibrate(d, calib / DSP_RATE_HZ);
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
    d->base.valid = 1;
    d->base.version = DSP_BASE_VERSION;
    d->change_s = 0;
}

/* Subcarriers in frequency order: -26..-1 sit at 38..63, +2..+26 at 2..26. */
#define USED 51
static int used_index(int i) { return i < 26 ? 38 + i : i - 24; }
static int used_freq(int i)  { return i < 26 ? i - 26 : i - 24; }

/* Unwrap phase across subcarriers and remove the slope and offset added by
   the receiver's timing and carrier errors; what remains is the channel. */
static void clean_phase(const float *in, float out[DSP_SUBCARRIERS])
{
    float v[USED], mx = 0, my = 0, sxy = 0, sxx = 0, shift = 0;
    for (int i = 0; i < USED; i++) {
        float p = in[used_index(i)] + shift;
        if (i) {
            while (p - v[i - 1] > PI_F) { p -= 2 * PI_F; shift -= 2 * PI_F; }
            while (p - v[i - 1] < -PI_F) { p += 2 * PI_F; shift += 2 * PI_F; }
        }
        v[i] = p;
        mx += used_freq(i);
        my += p;
    }
    mx /= USED;
    my /= USED;
    for (int i = 0; i < USED; i++) {
        sxy += (used_freq(i) - mx) * (v[i] - my);
        sxx += (used_freq(i) - mx) * (used_freq(i) - mx);
    }
    float slope = sxy / sxx;
    memset(out, 0, DSP_SUBCARRIERS * sizeof(float));
    for (int i = 0; i < USED; i++) out[used_index(i)] = v[i] - my - slope * (used_freq(i) - mx);
}

/* Inverse transform of the channel gives echo power against delay (50 ns bins). */
static float delay_spread_ns(const float *amp, const float *phase)
{
    float power[64], peak = 0;
    for (int t = 0; t < 64; t++) {
        float re = 0, im = 0;
        for (int i = 0; i < USED; i++) {
            float a = phase[used_index(i)] + 2 * PI_F * used_freq(i) * (t - 32) / 64.0f;
            re += amp[used_index(i)] * cosf(a);
            im += amp[used_index(i)] * sinf(a);
        }
        power[t] = re * re + im * im;
        if (power[t] > peak) peak = power[t];
    }
    float sum = 0, mean = 0, spread = 0;
    for (int t = 0; t < 64; t++) {
        if (power[t] < peak * 0.06f) power[t] = 0;   /* below window sidelobes */
        sum += power[t];
        mean += power[t] * t;
    }
    if (sum <= 0) return 0;
    mean /= sum;
    for (int t = 0; t < 64; t++) spread += power[t] * (t - mean) * (t - mean);
    return sqrtf(spread / sum) * 50.0f;
}

/* Rician K from the variation of received power over the last 30 s. */
static float k_factor_db(const dsp_t *d)
{
    float gamma = 0;
    for (int g = 0; g < DSP_GROUPS; g++) {
        float m = 0, v = 0;
        for (int i = 0; i < d->count; i++) m += d->hist[g][i] * d->hist[g][i];
        m /= d->count;
        for (int i = 0; i < d->count; i++) {
            float e = d->hist[g][i] * d->hist[g][i] - m;
            v += e * e;
        }
        gamma += v / d->count / (m * m + 1e-9f);
    }
    gamma /= DSP_GROUPS;
    if (gamma >= 0.99f) return -20;
    float r = sqrtf(1 - gamma);
    float k = r / (1 - r + 1e-4f);
    float db = 10 * log10f(k + 0.01f);
    return db > 30 ? 30 : db;
}

/* Dominant fluctuation frequency f at full frame rate: speed = f * wavelength / 2. */
static float speed_estimate(const dsp_t *d)
{
    if (d->raw_count < DSP_RAW || d->fps < 20) return 0;
    int top = 0;
    float best_var = -1, mean_top = 0;
    for (int g = 0; g < DSP_GROUPS; g++) {
        float m = 0, v = 0;
        for (int i = 0; i < DSP_RAW; i++) m += d->raw[g][i];
        m /= DSP_RAW;
        for (int i = 0; i < DSP_RAW; i++) v += (d->raw[g][i] - m) * (d->raw[g][i] - m);
        if (v > best_var) { best_var = v; top = g; mean_top = m; }
    }
    float best = 0, best_f = 0;
    for (float f = 1.0f; f < d->fps * 0.45f; f += 0.25f) {
        float coeff = 2 * cosf(2 * PI_F * f / d->fps), s1 = 0, s2 = 0;
        for (int i = 0; i < DSP_RAW; i++) {
            float w = 0.5f - 0.5f * cosf(2 * PI_F * i / (DSP_RAW - 1));
            float s0 = (d->raw[top][(d->raw_head + i) % DSP_RAW] - mean_top) * w + coeff * s1 - s2;
            s2 = s1;
            s1 = s0;
        }
        float p = s1 * s1 + s2 * s2 - coeff * s1 * s2;
        if (p > best) { best = p; best_f = f; }
    }
    return best_f * 0.0625f;   /* wavelength at 2.4 GHz is about 12.5 cm */
}

static int by_value(const void *a, const void *b)
{
    float x = *(const float *)a, y = *(const float *)b;
    return (x > y) - (x < y);
}

/* Real receivers are noisy even in a still room, so "quiet" means the motion
   level is steady for a minute, not that it is near zero. */
static bool steady_minute(const dsp_t *d, float *median, float *upper)
{
    if (d->sec_count < DSP_QUIET_WIN) return false;
    float v[DSP_QUIET_WIN];
    memcpy(v, d->sec_motion, sizeof(v));
    qsort(v, DSP_QUIET_WIN, sizeof(float), by_value);
    *median = v[DSP_QUIET_WIN / 2];
    *upper = v[DSP_QUIET_WIN * 9 / 10];
    return *upper < *median * 1.6f && v[DSP_QUIET_WIN - 1] < *median * 2.2f;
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
            float m = 0;
            for (int i = 0; i < win; i++) m += sample_at(d->hist[g], d->head, i);
            d->deviation += fabsf(m / win - d->base.profile[g]);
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
    if (d->count >= DSP_MOTION_WIN) {
        d->sec_motion[d->sec_head] = d->motion;
        d->sec_head = (d->sec_head + 1) % DSP_QUIET_WIN;
        if (d->sec_count < DSP_QUIET_WIN) d->sec_count++;
    }
    float noise = d->base.noise > 0.004f ? d->base.noise : 0.004f;
    const float k = d->strict > 0 ? d->strict : 1;
    /* Too few frames: better to say nothing than to guess. */
    bool starved = d->fps > 0 && d->fps < 8;
    d->moving_s = !starved && d->base.valid && d->motion > noise * 1.35f * k ? d->moving_s + 1 : 0;
    bool moving = d->moving_s >= 2;

    d->breath_bpm = 0;
    d->breath_conf = 0;
    if (d->base.valid && !starved && !moving && d->count >= DSP_HISTORY) {
        static float x[DSP_HISTORY];
        for (int g = 0; g < DSP_GROUPS; g++) {
            float bpm, conf;
            for (int i = 0; i < DSP_HISTORY; i++) x[i] = sample_at(d->hist[g], d->head, DSP_HISTORY - 1 - i);
            if (dsp_breathing(x, DSP_HISTORY, DSP_RATE_HZ, &bpm, &conf) && conf > d->breath_conf) {
                d->breath_bpm = bpm;
                d->breath_conf = conf;
            }
            if (!d->has_phase) continue;
            for (int i = 0; i < DSP_HISTORY; i++) x[i] = sample_at(d->phase_hist[g], d->head, DSP_HISTORY - 1 - i);
            if (dsp_breathing(x, DSP_HISTORY, DSP_RATE_HZ, &bpm, &conf) && conf > d->breath_conf) {
                d->breath_bpm = bpm;
                d->breath_conf = conf;
            }
        }
    }

    bool differs = d->base.valid
                   && (d->deviation > fmaxf(0.02f, noise * 0.6f) * k || fabsf(d->atten_db) > 3.0f * k);
    d->changed_s = differs ? d->changed_s + 1 : 0;
    bool changed = d->changed_s >= 3;

    bool rhythm = moving && d->count >= DSP_HISTORY && d->motion < noise * 9.0f && machine_rhythm(d);
    bool body = d->breath_bpm > 0 || (moving && !rhythm && d->motion > noise * 2.0f * k);
    if (body) d->human_s = 30;
    else if (d->human_s > 0) d->human_s--;

    /* No claims of any kind before there is a reference to compare with. */
    if (!d->base.valid || starved) d->entity = ENT_NONE;
    else if (rhythm) d->entity = ENT_MACHINE;
    else if (body || (d->human_s > 0 && (moving || changed))) d->entity = ENT_HUMAN;
    else if (moving) d->entity = ENT_UNKNOWN;
    else if (changed) d->entity = ENT_CHANGE;
    else d->entity = ENT_NONE;

    /* A fan or a moved chair is not a person. */
    d->presence = d->entity == ENT_HUMAN || d->entity == ENT_UNKNOWN;
    if (!d->presence) d->activity = ACT_EMPTY;
    else if (d->motion > noise * 2.5f * k) d->activity = ACT_WALKING;
    else if (moving) d->activity = ACT_SLOW;
    else d->activity = ACT_STILL;

    d->k_db = k_factor_db(d);
    d->speed_ms = moving && !rhythm ? speed_estimate(d) : 0;
    if (d->has_phase) {
        float amp[DSP_SUBCARRIERS] = {0};
        for (int i = 0; i < USED; i++) amp[used_index(i)] = sample_at(d->hist[i * DSP_GROUPS / USED], d->head, 0);
        d->delay_ns = delay_spread_ns(amp, d->last_phase);
    }

    /* Self-calibration: a steady minute. Also adopt a clearly quieter one, in
       case the first calibration happened while somebody was moving. */
    float median, upper;
    bool steady = d->calib_left == 0 && d->count >= DSP_HISTORY && d->breath_bpm == 0
                  && steady_minute(d, &median, &upper);
    d->change_s = d->entity == ENT_CHANGE ? d->change_s + 1 : 0;
    if (steady && (!d->base.valid || upper < d->base.noise * 0.7f || d->change_s >= ACCEPT_CHANGE_S)) {
        adopt_baseline(d);
        d->base.noise = upper;
        d->auto_saved = true;
    }

    /* Experimental fall heuristic: violent burst, then stillness. */
    if (d->motion > noise * 3.5f && d->base.valid) {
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
        d->base.noise = seconds ? 1.25f * d->calib_noise_sum / seconds : 0;
        d->base.valid = 1;
        d->base.version = DSP_BASE_VERSION;
    }
}

bool dsp_feed(dsp_t *d, int64_t t_us, int rssi, const float amp[DSP_SUBCARRIERS],
              const float phase[DSP_SUBCARRIERS])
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
    /* No real subcarrier is four times the frame average: a corrupted frame. */
    for (int i = 2; i < DSP_SUBCARRIERS; i++) {
        if (i > 26 && i < 38) continue;
        if (!(amp[i] <= mean * 4.0f)) { d->outliers++; return false; }
    }

    bool produced = false;
    if (d->acc_n && t_us - d->bin_start_us >= 1000000 / DSP_RATE_HZ) {
        for (int g = 0; g < DSP_GROUPS; g++) d->hist[g][d->head] = d->acc[g] / d->acc_n;
        d->rssi_hist[d->head] = d->acc_rssi / d->acc_n;
        for (int g = 0; g < DSP_GROUPS; g++) d->phase_hist[g][d->head] = d->acc_phase[g] / d->acc_n;
        memset(d->acc_phase, 0, sizeof(d->acc_phase));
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
    for (int g = 0; g < DSP_GROUPS; g++) {
        d->acc[g] += group[g] / n[g];
        d->raw[g][d->raw_head] = group[g] / n[g];
    }
    d->raw_t[d->raw_head] = t_us;
    d->raw_head = (d->raw_head + 1) % DSP_RAW;
    if (d->raw_count < DSP_RAW) d->raw_count++;
    else {
        int64_t span = t_us - d->raw_t[d->raw_head];
        if (span > 0) d->fps = (DSP_RAW - 1) * 1e6f / span;
    }
    if (phase) {
        float clean[DSP_SUBCARRIERS];
        clean_phase(phase, clean);
        for (int i = 0; i < USED; i++) d->acc_phase[i * DSP_GROUPS / USED] += clean[used_index(i)] / (USED / DSP_GROUPS);
        memcpy(d->last_phase, clean, sizeof(clean));
        d->has_phase = true;
    }
    d->acc_rssi += rssi;
    d->acc_n++;
    return produced;
}


static float unit(float v) { return v < 0 ? 0 : v > 1 ? 1 : v; }

int dsp_quality_score(float fps, int rssi, float loss)
{
    if (fps <= 0) return 0;
    return (int)(50 * unit(fps / 20) + 35 * unit((rssi + 85) / 30.0f) + 15 * unit(1 - loss / 20) + 0.5f);
}

float dsp_anomaly(float motion, float noise, float strict)
{
    if (noise <= 0) return 0;
    float n = noise > 0.004f ? noise : 0.004f;
    return motion / (n * 1.35f * (strict > 0 ? strict : 1));
}

int dsp_certainty(float motion, float noise, float strict, int quality)
{
    if (noise <= 0) return 0;
    return (int)(quality * (0.5f + 0.5f * unit(fabsf(dsp_anomaly(motion, noise, strict) - 1))) + 0.5f);
}
