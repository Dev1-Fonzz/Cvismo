/* SPDX-License-Identifier: MIT
   Replay protection that survives a reboot of the receiver.
   The receiver stores a floor ahead of what it has accepted. After a restart
   nothing at or below the stored floor is accepted, so no old packet can be
   replayed. If the floor cannot be stored, the packet is refused. */
#pragma once
#include <stdbool.h>
#include <stdint.h>

#define REPLAY_SLOTS   7
#define REPLAY_RESERVE 60      /* packets; about a minute of reports per write */

typedef bool (*replay_save_fn)(const uint32_t floor[REPLAY_SLOTS]);
typedef struct { uint32_t floor[REPLAY_SLOTS], last[REPLAY_SLOTS]; replay_save_fn save; } replay_t;

void replay_init(replay_t *r, const uint32_t stored[REPLAY_SLOTS], replay_save_fn save);
bool replay_accept(replay_t *r, int node, uint32_t seq);
