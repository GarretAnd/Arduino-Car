#ifndef RXLIB_H
#define RXLIB_H

#include "nrf24l01Plus.h"

void disAssembleMessage(nRF24L01Message *msg, uint8_t *x, uint8_t *y, uint8_t *other);

#endif
