#ifndef TXLIB_H
#define TXLIB_H

#include "nrf24l01Plus.h"

void assembleMessage(nRF24L01Message *msg, uint8_t x, uint8_t y, uint8_t *other);

#endif
