#ifndef JOYSTICKLIB_H
#define JOYSTICKLIB_H

#include <avr/io.h>

uint16_t *joystickValues(uint16_t final[]);
void ADC_Init(void);
uint16_t gitADCValueC(void);

#endif
