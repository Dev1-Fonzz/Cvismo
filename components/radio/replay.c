/* SPDX-License-Identifier: MIT */
#include "replay.h"
#include <string.h>

void replay_init(replay_t *r, const uint32_t stored[REPLAY_SLOTS], replay_save_fn save)
{
    for (int i = 0; i < REPLAY_SLOTS; i++) r->floor[i] = r->last[i] = stored ? stored[i] : 0;
    r->save = save;
}

bool replay_accept(replay_t *r, int node, uint32_t seq)
{
    if (node < 1 || node >= REPLAY_SLOTS || seq <= r->last[node]) return false;
    if (seq > r->floor[node]) {
        uint32_t old = r->floor[node];
        r->floor[node] = seq > UINT32_MAX - REPLAY_RESERVE ? UINT32_MAX : seq + REPLAY_RESERVE;
        if (!r->save || !r->save(r->floor)) {
            r->floor[node] = old;          /* fail closed */
            return false;
        }
    }
    r->last[node] = seq;
    return true;
}
