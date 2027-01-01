/* SPDX-License-Identifier: MIT */
/* Regression checks on real ESP32 captures (tests/data). The captures carry no
   ground truth, so these check parsing, stability and restraint, NOT accuracy. */
#include <assert.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include "dsp.h"

static void check(const char *path, int expected_frames)
{
    static dsp_t d;
    dsp_init(&d);
    FILE *f = fopen(path, "rb");
    assert(f);
    uint8_t rec[132];
    int frames = 0, calibrated_ms = -1;
    while (fread(rec, 1, sizeof(rec), f) == sizeof(rec)) {
        uint32_t ms = rec[0] | rec[1] << 8 | rec[2] << 16 | (uint32_t)rec[3] << 24;
        float amp[DSP_SUBCARRIERS], phase[DSP_SUBCARRIERS];
        for (int k = 0; k < DSP_SUBCARRIERS; k++) {
            float im = (int8_t)rec[4 + 2 * k], re = (int8_t)rec[5 + 2 * k];
            amp[k] = hypotf(re, im);
            phase[k] = atan2f(im, re);
        }
        /* layout assumed by the DSP: DC and guard subcarriers carry nothing */
        assert(amp[0] == 0);
        for (int k = 27; k < 38; k++) assert(amp[k] == 0);
        dsp_feed(&d, (int64_t)ms * 1000, -50, amp, phase);
        frames++;
        if (!d.base.valid) assert(!d.presence && d.breath_bpm == 0 && !d.fall_suspected);
        else if (calibrated_ms < 0) calibrated_ms = ms;
    }
    fclose(f);
    assert(frames == expected_frames);
    assert(calibrated_ms > 60000 && calibrated_ms < 95000);
    assert(d.base.noise > 0.05f && d.base.noise < 0.25f);
    assert(d.fps > 12 && d.fps < 25);
    assert(d.speed_ms == 0);          /* under 20 frames/s no speed is claimed */
    assert(!d.fall_suspected);
    printf("%s ok: %d frames, calibrated at %.0f s, noise %.3f, %.0f fps\n",
           path, frames, calibrated_ms / 1000.0, d.base.noise, d.fps);
}

int main(void)
{
    check("tests/data/capture-node1.bin", 2133);
    check("tests/data/capture-node2.bin", 1994);
    return 0;
}
