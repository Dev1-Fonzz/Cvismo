/* SPDX-License-Identifier: MIT */
#include "fwimage.h"
#include <stdlib.h>
#include <string.h>

/* Layout: sig[72], length u16 LE, zero u16, "CVS1". */
bool fw_trailer(const uint8_t tail[FW_TRAILER], fw_signature_t *out)
{
    if (memcmp(tail + 76, "CVS1", 4) != 0 || tail[74] || tail[75]) return false;
    uint16_t n = tail[72] | (tail[73] << 8);
    if (n < 8 || n > FW_SIG_MAX) return false;
    memcpy(out->sig, tail, FW_SIG_MAX);
    out->sig_len = n;
    return true;
}

static void parts(const char *v, long n[3], const char **suffix)
{
    for (int i = 0; i < 3; i++) {
        char *end;
        n[i] = strtol(v, &end, 10);
        v = *end == '.' ? end + 1 : end;
    }
    *suffix = v;
}

int fw_version_cmp(const char *a, const char *b)
{
    long x[3], y[3];
    const char *sx, *sy;
    parts(a, x, &sx);
    parts(b, y, &sy);
    for (int i = 0; i < 3; i++)
        if (x[i] != y[i]) return x[i] < y[i] ? -1 : 1;
    if (!*sx || !*sy) return !*sx && !*sy ? 0 : !*sx ? 1 : -1;
    int c = strcmp(sx, sy);
    return c < 0 ? -1 : c > 0;
}
