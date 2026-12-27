#pragma once
#include <stdbool.h>
#include <stdint.h>

bool nrf24_init(bool receiver);
bool nrf24_send(const uint8_t data[32]);
bool nrf24_receive(uint8_t data[32]);
