/* SPDX-License-Identifier: MIT */
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "nrf24.h"
void radio_start(bool gateway);
bool radio_ready(void);

#define RADIO_NODES 7
typedef struct { uint32_t received, lost; uint8_t fps, retries, failed; int age_s; } radio_node_t;
/* Gateway only: share of recent sweeps that found energy on each channel (0-100). */
bool radio_spectrum(uint8_t percent[NRF24_CHANNELS], uint32_t *sweeps);
void radio_nodes(radio_node_t out[RADIO_NODES]);
typedef struct { bool ready; uint8_t channel; uint32_t refused, sent, failed; } radio_status_t;
/* refused: packets with a good tag but an old counter (replay or duplicate). */
void radio_status(radio_status_t *out);
