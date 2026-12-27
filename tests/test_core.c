/* Host tests for portable code, using synthetic signals (not real CSI). */
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "dsp.h"
#include "packet.h"

static dsp_t d;
static int64_t t;

static float machine; /* steady rhythm, like an oscillating fan */
static float walk;   /* frequency-selective fading that changes as a body moves */

static void run(int seconds, float breath_hz, float jitter)
{
    float amp[DSP_SUBCARRIERS];
    for (int i = 0; i < seconds * 40; i++, t += 25000) {
        float s = t / 1e6f;
        for (int k = 0; k < DSP_SUBCARRIERS; k++) {
            amp[k] = 20 + (k % 7) + jitter * ((rand() % 1000) / 1000.0f - 0.5f);
            if (breath_hz > 0 && k < 14) amp[k] += 0.8f * sinf(6.2831853f * breath_hz * s);
            /* a walking body: speed keeps changing, so there is no steady rhythm */
            amp[k] += walk * sinf(6.2831853f * 1.2f * s + 3.0f * sinf(6.2831853f * 0.11f * s) + k * 0.2f);
            if (machine > 0 && k < 20) amp[k] += machine * sinf(6.2831853f * 1.8f * s);
        }
        dsp_feed(&d, t, -50, amp);
    }
}

static void toy_mac(const uint8_t *p, size_t n, uint8_t out[32])
{
    uint32_t h = 2166136261u;
    for (size_t i = 0; i < n; i++) h = (h ^ p[i]) * 16777619u;
    for (int i = 0; i < 32; i++) out[i] = h >> ((i % 4) * 8);
}

int main(void)
{
    srand(1);
    dsp_init(&d);
    dsp_calibrate(&d, 30);
    run(40, 0, 0.6f);
    assert(d.base.valid && !d.presence && d.breath_bpm == 0);
    printf("empty room ok (noise %.4f)\n", d.base.noise);

    run(45, 0.25f, 0.6f);
    printf("breathing: %.1f bpm conf %.2f\n", d.breath_bpm, d.breath_conf);
    assert(d.presence && d.activity == ACT_STILL);
    assert(fabsf(d.breath_bpm - 15.0f) < 1.5f);

    walk = 6.0f;
    run(5, 0, 0.6f);
    assert(d.presence && d.activity >= ACT_SLOW);
    assert(d.rate_hz > 0.5f && d.selectivity > 0);
    puts("motion ok");

    /* automatic calibration, then entity naming */
    walk = 0;
    dsp_init(&d);
    run(150, 0, 0.6f);
    assert(d.base.valid && d.entity == ENT_NONE && !d.presence);
    puts("auto calibration ok");
    run(45, 0.25f, 0.6f);
    assert(d.entity == ENT_HUMAN && d.presence);
    run(90, 0, 0.6f);
    machine = 1.5f;
    run(60, 0, 0.6f);
    fprintf(stderr, "machine: entity %d motion %.4f noise %.4f\n", d.entity, d.motion, d.base.noise);
    assert(d.entity == ENT_MACHINE && !d.presence);
    machine = 0;
    puts("entity ok");

    pkt_report_t in = { .node_id = 3, .seq = 0x12345678, .motion_x1000 = 250, .atten_x10 = -35, .rssi = -61 }, out;
    uint8_t raw[PKT_SIZE];
    pkt_encode(&in, toy_mac, raw);
    assert(pkt_decode(raw, toy_mac, &out));
    assert(out.node_id == 3 && out.seq == in.seq && out.atten_x10 == -35 && out.rssi == -61);
    raw[9] ^= 1;
    assert(!pkt_decode(raw, toy_mac, &out));
    puts("packet ok");
    return 0;
}
