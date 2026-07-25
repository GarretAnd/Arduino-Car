#ifndef ULTRASONIC_H
#define ULTRASONIC_H

#include <avr/io.h>

/* HC-SR04 forward facing distance sensor.

   Pin assignment (chosen to avoid the motor shield I2C pins PC4/PC5, the
   servo output PD6, and the radio which uses the SPI port PB2-PB5 plus
   PD5 (CE) and PD2 (INT0)):

     TRIG  ->  PD3 (output)
     ECHO  ->  PD4 (input)
*/
#define ULTRASONIC_TRIG_DDR   DDRD
#define ULTRASONIC_TRIG_PORT  PORTD
#define ULTRASONIC_TRIG_PIN   PD3

#define ULTRASONIC_ECHO_DDR   DDRD
#define ULTRASONIC_ECHO_PORT  PORTD
#define ULTRASONIC_ECHO_INPUT PIND
#define ULTRASONIC_ECHO_PIN   PD4

/* Returned when no echo comes back within the sensor's range. */
#define ULTRASONIC_NO_ECHO 400

void ultrasonicInit(void);
uint16_t ultrasonicReadCM(void);

#endif
