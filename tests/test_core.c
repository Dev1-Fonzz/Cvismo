/* SPDX-License-Identifier: MIT */
/* Host tests for portable code, using synthetic signals (not real CSI). */
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "dsp.h"
#include "packet.h"
#include "dns.h"

static dsp_t d;
static int64_t t;

static float chest, echo;  /* phase-only breathing; delayed second path */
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
        /* random timing slope and offset on every frame, as real receivers have */
        float phase[DSP_SUBCARRIERS], tilt = (rand() % 100) / 500.0f, off = (rand() % 628) / 100.0f;
        for (int k = 0; k < DSP_SUBCARRIERS; k++) {
            int f = k < 32 ? k : k - 64;
            float wobble = chest > 0 && k >= 38 && k < 45 ? chest * sinf(6.2831853f * 0.25f * s) : 0;
            float v = off + tilt * f + wobble + 0.02f * ((rand() % 1000) / 1000.0f - 0.5f);
            if (echo > 0) {   /* second path, 6 delay bins later */
                float a = -6.2831853f * f * 6 / 64.0f;
                v += atan2f(echo * sinf(a), 1 + echo * cosf(a));
                amp[k] *= sqrtf(1 + echo * echo + 2 * echo * cosf(a));
            }
            phase[k] = atan2f(sinf(v), cosf(v));
        }
        dsp_feed(&d, t, -50, amp, phase);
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

    /* phase carries breathing even when amplitude does not */
    dsp_init(&d);
    dsp_calibrate(&d, 30);
    run(40, 0, 0.6f);
    assert(!d.presence);
    float direct = d.delay_ns, steady = d.k_db;
    chest = 0.4f;
    run(45, 0, 0.6f);
    fprintf(stderr, "phase breathing %.1f conf %.2f; fps %.0f\n", d.breath_bpm, d.breath_conf, d.fps);
    assert(fabsf(d.breath_bpm - 15.0f) < 1.5f && d.entity == ENT_HUMAN);
    assert(d.fps > 38 && d.fps < 42);
    puts("phase ok");
    chest = 0;
    echo = 0.7f;
    run(35, 0, 0.6f);
    fprintf(stderr, "delay %.0f -> %.0f ns, K %.1f dB\n", direct, d.delay_ns, steady);
    assert(d.delay_ns > direct + 40);
    puts("delay spread ok");
    echo = 0;
    for (int i = 0; i < 40 * 6; i++, t += 25000) {   /* 6 Hz fluctuation = 0.375 m/s */
        float amp[DSP_SUBCARRIERS];
        for (int k = 0; k < DSP_SUBCARRIERS; k++)
            amp[k] = 20 + (k < 14 ? 8 * sinf(6.2831853f * 6 * t / 1e6f) : 0);
        dsp_feed(&d, t, -50, amp, NULL);
    }
    fprintf(stderr, "speed %.2f m/s, K %.1f dB\n", d.speed_ms, d.k_db);
    assert(fabsf(d.speed_ms - 0.375f) < 0.06f && d.k_db < steady);
    puts("speed ok");

    pkt_report_t in = { .node_id = 3, .seq = 0x12345678, .motion_x1000 = 250, .atten_x10 = -35, .rssi = -61 }, out;
    uint8_t raw[PKT_SIZE];
    pkt_encode(&in, toy_mac, raw);
    assert(pkt_decode(raw, toy_mac, &out));
    assert(out.node_id == 3 && out.seq == in.seq && out.atten_x10 == -35 && out.rssi == -61);
    raw[9] ^= 1;
    assert(!pkt_decode(raw, toy_mac, &out));
    puts("packet ok");

    /* query for cvismo.local, type A */
    uint8_t q[] = { 0,7, 0,0, 0,1, 0,0, 0,0, 0,0, 6,'C','v','i','s','m','o', 5,'l','o','c','a','l', 0, 0,1, 0,1 };
    uint8_t r[128], ip[4] = { 192, 168, 1, 20 };
    int len = dns_answer(q, sizeof(q), r, sizeof(r), ip, "cvismo.local");
    assert(len == (int)sizeof(q) + 16 && r[2] == 0x84 && r[7] == 1 && memcmp(r + len - 4, ip, 4) == 0);
    assert(dns_answer(q, sizeof(q), r, sizeof(r), ip, "printer.local") == 0);
    assert(dns_answer(q, sizeof(q), r, sizeof(r), ip, NULL) == len);
    for (int cut = 0; cut < (int)sizeof(q); cut++) assert(dns_answer(q, cut, r, sizeof(r), ip, NULL) == 0);
    q[2] = 0x80;   /* a response, not a query */
    assert(dns_answer(q, sizeof(q), r, sizeof(r), ip, NULL) == 0);
    puts("dns ok");
    return 0;
}
