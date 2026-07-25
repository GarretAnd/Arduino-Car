#ifndef USARTE85_H
#define USARTE85_H

#include <avr/io.h>

#ifndef F_CPU
#define F_CPU 16000000UL
#endif

#ifndef BAUD
#define BAUD 9600
#endif
#define MYUBRR ((F_CPU / (16UL * BAUD)) - 1)

void USART_Init(void);
void transmitByte(uint8_t data);
void tfp_putchar(char c);
uint8_t receiveByte(void);

#endif
