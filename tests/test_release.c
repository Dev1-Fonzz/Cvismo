/* SPDX-License-Identifier: MIT
   Pairing codes, replay protection across reboots, firmware trailer and
   versions, detection threshold, spike rejection and scores. */
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "dsp.h"
#include "fwimage.h"
#include "pair.h"
#include "replay.h"

static uint32_t flash[REPLAY_SLOTS];
static int writes, broken;
static bool save(const uint32_t floor[REPLAY_SLOTS])
{
    if (broken) return false;
    memcpy(flash, floor, sizeof(flash));
    writes++;
    return true;
}

static void pairing(void)
{
    uint8_t key[PAIR_KEY_LEN], out[PAIR_KEY_LEN], ch;
    char code[PAIR_CODE_LEN];
    srand(1);
    for (int round = 0; round < 2000; round++) {
        for (int i = 0; i < PAIR_KEY_LEN; i++) key[i] = rand();
        pair_encode(key, round % (RADIO_CH_MAX + 1), code);
        assert(strlen(code) == PAIR_CODE_LEN - 1);
        assert(pair_decode(code, out, &ch) && ch == round % (RADIO_CH_MAX + 1) && !memcmp(key, out, PAIR_KEY_LEN));
        for (char *c = code; *c; c++) if (*c >= 'A') *c += 32;        /* typed in lower case */
        assert(pair_decode(code, out, &ch) && !memcmp(key, out, PAIR_KEY_LEN));
    }
    /* every single wrong character is caught */
    pair_encode(key, 76, code);
    for (int i = 0; code[i]; i++) {
        if (code[i] == '-') continue;
        char bad[PAIR_CODE_LEN];
        for (const char *c = "0123456789ABCDEFGHJKMNPQRSTVWXYZ"; *c; c++) {
            if (*c == code[i]) continue;
            memcpy(bad, code, sizeof(bad));
            bad[i] = *c;
            assert(!pair_decode(bad, out, &ch));
        }
    }
    assert(!pair_decode("", out, &ch) && !pair_decode("ABC", out, &ch) && !pair_decode("!!!!!!", out, &ch));
    uint8_t random[10] = {0, 30, 31, 255, 7, 8, 9, 100, 200, 1};
    char pass[11];
    pair_password(random, 10, pass);
    assert(strlen(pass) == 10 && !strpbrk(pass, "01ilo"));
    puts("pairing codes ok");
}

static void replays(void)
{
    replay_t r;
    replay_init(&r, NULL, save);
    assert(replay_accept(&r, 1, 10) && !replay_accept(&r, 1, 10) && !replay_accept(&r, 1, 9));
    assert(replay_accept(&r, 2, 5) && !replay_accept(&r, 0, 1) && !replay_accept(&r, REPLAY_SLOTS, 1));
    int before = writes;
    for (uint32_t s = 11; s <= 70; s++) assert(replay_accept(&r, 1, s));
    assert(writes == before);                                   /* flash is not written per packet */
    assert(replay_accept(&r, 1, 71) && writes == before + 1);

    replay_t after;                                             /* receiver reboots */
    replay_init(&after, flash, save);
    for (uint32_t s = 1; s <= 71; s++) assert(!replay_accept(&after, 1, s));   /* nothing old is accepted */
    assert(replay_accept(&after, 1, 1u << 16));                 /* sender rebooted too */

    broken = 1;                                                 /* storage fails */
    assert(!replay_accept(&after, 1, (1u << 16) + 1000) && !replay_accept(&after, 3, 1));
    broken = 0;
    assert(replay_accept(&after, 1, (1u << 16) + 1000));
    assert(replay_accept(&after, 3, UINT32_MAX - 1) && after.floor[3] == UINT32_MAX);
    puts("replay protection across reboot and storage failure ok");
}

static void firmware(void)
{
    uint8_t tail[FW_TRAILER] = {0};
    fw_signature_t s;
    assert(!fw_trailer(tail, &s));
    memset(tail, 0x30, 70);
    tail[72] = 70;
    memcpy(tail + 76, "CVS1", 4);
    assert(fw_trailer(tail, &s) && s.sig_len == 70);
    tail[72] = FW_SIG_MAX + 1; assert(!fw_trailer(tail, &s));
    tail[72] = 7;              assert(!fw_trailer(tail, &s));
    tail[72] = 70; tail[73] = 1; assert(!fw_trailer(tail, &s));
    tail[73] = 0; tail[74] = 1;  assert(!fw_trailer(tail, &s));

    assert(fw_version_cmp("2.0.0", "2.0.0") == 0);
    assert(fw_version_cmp("1.9.9", "2.0.0") < 0 && fw_version_cmp("2.10.0", "2.9.0") > 0);
    assert(fw_version_cmp("2.0.1", "2.0.0") > 0);
    assert(fw_version_cmp("2.0.0-rc1", "2.0.0") < 0 && fw_version_cmp("2.0.0", "2.0.0-rc1") > 0);
    assert(fw_version_cmp("2.0.0-rc1", "2.0.0-rc2") < 0);
    puts("firmware trailer and version order ok");
}

static void intelligence(void)
{
    assert(dsp_quality_score(0, -50, 0) == 0);
    assert(dsp_quality_score(25, -50, 0) == 100);
    assert(dsp_quality_score(10, -70, 10) > 0 && dsp_quality_score(10, -70, 10) < 60);
    assert(dsp_anomaly(0.027f, 0.02f, 0) > 0.99f && dsp_anomaly(0.027f, 0.02f, 0) < 1.01f);
    assert(dsp_anomaly(0.027f, 0.02f, 2.0f) < 0.51f && dsp_anomaly(1, 0, 1) == 0);
    assert(dsp_certainty(0.027f, 0.02f, 1, 100) == 50);       /* exactly at the threshold */
    assert(dsp_certainty(0.0f, 0.02f, 1, 100) == 100);
    assert(dsp_certainty(0.0f, 0.02f, 1, 40) == 40 && dsp_certainty(0.5f, 0, 1, 100) == 0);

    static dsp_t d;
    dsp_init(&d);
    d.strict = 1.5f;
    float amp[DSP_SUBCARRIERS], phase[DSP_SUBCARRIERS] = {0};
    for (int i = 0; i < DSP_SUBCARRIERS; i++) amp[i] = 20;
    for (int n = 0; n < 100; n++) dsp_feed(&d, n * 50000, -50, amp, phase);
    assert(d.outliers == 0);
    amp[10] = 4000;                                            /* corrupted frame */
    for (int n = 100; n < 105; n++) dsp_feed(&d, n * 50000, -50, amp, phase);
    assert(d.outliers == 5);
    assert(d.strict == 1.5f);
    dsp_restart(&d, false);
    assert(d.strict == 1.5f && d.outliers == 5);
    puts("threshold, spike rejection and scores ok");
}

int main(void)
{
    pairing();
    replays();
    firmware();
    intelligence();
    return 0;
}
