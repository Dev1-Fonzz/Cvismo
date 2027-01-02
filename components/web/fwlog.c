/* SPDX-License-Identifier: MIT */
#include "fwlog.h"
#include <string.h>
#include "config.h"

typedef struct { uint8_t count; fw_entry_t e[FWLOG_MAX]; } fwlog_t;

static void load(fwlog_t *l)
{
    size_t len = sizeof(*l);
    if (config_load_blob("fwlog", l, &len) != ESP_OK || len != sizeof(*l) || l->count > FWLOG_MAX)
        memset(l, 0, sizeof(*l));
}

static void copy(char *to, size_t size, const char *from)
{
    size_t n = strnlen(from, size - 1);
    memcpy(to, from, n);
    to[n] = 0;
}

void fwlog_add(const char *version, const char *slot, fw_result_t result, const char *reason, uint32_t when)
{
    static fwlog_t l;
    load(&l);
    if (l.count == FWLOG_MAX) memmove(l.e, l.e + 1, sizeof(fw_entry_t) * --l.count);
    fw_entry_t *e = &l.e[l.count++];
    memset(e, 0, sizeof(*e));
    copy(e->version, sizeof(e->version), version);
    copy(e->slot, sizeof(e->slot), slot);
    copy(e->reason, sizeof(e->reason), reason);
    e->when = when;
    e->result = result;
    config_save_blob("fwlog", &l, sizeof(l));
}

static void settle(const char *running_slot, bool confirmed)
{
    static fwlog_t l;
    load(&l);
    if (!l.count || l.e[l.count - 1].result != FW_PENDING) return;
    fw_entry_t *e = &l.e[l.count - 1];
    bool running = strcmp(e->slot, running_slot) == 0;
    if (confirmed && running) e->result = FW_CONFIRMED;
    else if (!running) {
        e->result = FW_ROLLED_BACK;
        copy(e->reason, sizeof(e->reason), "Firmware baharu tidak bertahan; versi lama dipulihkan");
    } else return;
    config_save_blob("fwlog", &l, sizeof(l));
}

void fwlog_boot(const char *running_slot) { settle(running_slot, false); }
void fwlog_confirm(const char *running_slot) { settle(running_slot, true); }

int fwlog_read(fw_entry_t out[FWLOG_MAX])
{
    static fwlog_t l;
    load(&l);
    memcpy(out, l.e, sizeof(fw_entry_t) * l.count);
    return l.count;
}
