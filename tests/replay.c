/* SPDX-License-Identifier: MIT */
/* Feed a real CSI capture (u32 ms + 128 bytes I/Q per frame) through the DSP. */
#include <math.h>
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include "dsp.h"

int main(int argc, char **argv)
{
    static dsp_t d;
    FILE *f = argc > 1 ? fopen(argv[1], "rb") : NULL;
    if (!f) return 2;
    dsp_init(&d);
    uint8_t rec[132];
    long frames = 0, seconds = 0, ent[5] = {0}, breath = 0, fall = 0, cal_at = -1;
    float bpm_min = 99, bpm_max = 0, motion_sum = 0, k_sum = 0, delay_sum = 0;
    int64_t last_s = -1;
    while (fread(rec, 1, sizeof(rec), f) == sizeof(rec)) {
        uint32_t ms = rec[0] | rec[1] << 8 | rec[2] << 16 | (uint32_t)rec[3] << 24;
        float amp[DSP_SUBCARRIERS], phase[DSP_SUBCARRIERS];
        for (int k = 0; k < DSP_SUBCARRIERS; k++) {
            float im = (int8_t)rec[4 + 2 * k], re = (int8_t)rec[5 + 2 * k];
            amp[k] = hypotf(re, im);
            phase[k] = atan2f(im, re);
        }
        dsp_feed(&d, (int64_t)ms * 1000, -50, amp, phase);
        frames++;
        if (ms / 1000 != last_s) {
            last_s = ms / 1000;
            seconds++;
            ent[d.entity]++;
            motion_sum += d.motion;
            k_sum += d.k_db;
            delay_sum += d.delay_ns;
            fall += d.fall_suspected;
            if (d.base.valid && cal_at < 0) cal_at = seconds;
            if (d.breath_bpm > 0) {
                breath++;
                bpm_min = fminf(bpm_min, d.breath_bpm);
                bpm_max = fmaxf(bpm_max, d.breath_bpm);
            }
        }
    }
    fclose(f);
    printf("frames=%ld seconds=%ld fps=%.1f calibrated_at=%ld noise=%.4f\n", frames, seconds, d.fps, cal_at, d.base.noise);
    printf("entity none=%ld human=%ld machine=%ld change=%ld unknown=%ld\n", ent[0], ent[1], ent[2], ent[3], ent[4]);
    printf("breathing_seconds=%ld range=%.1f-%.1f fall_seconds=%ld motion=%.4f K=%.1f delay=%.0f\n", breath,
           breath ? bpm_min : 0, bpm_max, fall, motion_sum / seconds, k_sum / seconds, delay_sum / seconds);
    return 0;
}
