/* SPDX-License-Identifier: MIT */
#include "dns.h"
#include <stdbool.h>
#include <string.h>
#include <strings.h>

int dns_answer(const uint8_t *query, int len, uint8_t *out, int out_size,
               const uint8_t ip[4], const char *name)
{
    if (len < 17 || (query[2] & 0x80) || (query[4] == 0 && query[5] == 0)) return 0;
    /* Read the first question name: length-prefixed labels, no compression. */
    char asked[128];
    int pos = 12, n = 0;
    while (pos < len && query[pos]) {
        int part = query[pos++];
        if (part > 63 || pos + part > len || n + part + 2 > (int)sizeof(asked)) return 0;
        if (n) asked[n++] = '.';
        memcpy(asked + n, query + pos, part);
        n += part;
        pos += part;
    }
    asked[n] = 0;
    if (pos + 5 > len) return 0;
    int type = (query[pos + 1] << 8) | query[pos + 2];
    int question_end = pos + 5;
    if (type != 1 || (name && strcasecmp(asked, name) != 0) || question_end + 16 > out_size) return 0;

    memcpy(out, query, question_end);
    out[2] = 0x84;                 /* response, authoritative */
    out[3] = 0;
    out[4] = 0; out[5] = 1;        /* one question */
    out[6] = 0; out[7] = 1;        /* one answer */
    memset(out + 8, 0, 4);
    out[question_end - 2] &= 0x7f; /* clear the mDNS unicast-reply bit */
    const uint8_t record[12] = { 0xC0, 0x0C, 0, 1, 0, 1, 0, 0, 0, 60, 0, 4 };
    memcpy(out + question_end, record, 12);
    memcpy(out + question_end + 12, ip, 4);
    return question_end + 16;
}
