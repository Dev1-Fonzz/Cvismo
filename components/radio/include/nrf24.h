/* SPDX-License-Identifier: MIT */
#pragma once
#include <stdbool.h>
#include <stdint.h>

void nrf24_set_channel(uint8_t channel);   /* before nrf24_init */
bool nrf24_init(bool receiver);
bool nrf24_send(const uint8_t data[32]);
bool nrf24_receive(uint8_t data[32]);
/* One pass over channels 0..125 (2400-2525 MHz); hit[i] is set when more than
   about -64 dBm is present. Returns to the report channel afterwards. */
#define NRF24_CHANNELS 126
void nrf24_sweep(uint8_t hit[NRF24_CHANNELS]);
int  nrf24_retries(void);                  /* retransmissions of the last send */
