#ifndef MOTORLIB_H
#define MOTORLIB_H

#include <avr/io.h>

#define PCA9685_ADDR 0x60   /* I2C address of the motor shield PWM driver */

#define MOTOR1 0x26
#define MOTOR2 0x0E

/* cmd: 0 = forward, 1 = backward, 2 = stop */
void initShield(void);
void motorRun(uint16_t speed, uint16_t motor, uint8_t cmd);
void motordirection(uint8_t cmd);

#endif
