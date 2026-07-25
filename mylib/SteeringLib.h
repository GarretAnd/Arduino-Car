#ifndef STEERINGLIB_H
#define STEERINGLIB_H

#include <avr/io.h>

/* degree: 0 = full one way, 128 = straight, 256 = full other way */
void steer(uint16_t degree);
void initTimer0Servo(void);
void setPulseLength(uint16_t pulse);

#endif
