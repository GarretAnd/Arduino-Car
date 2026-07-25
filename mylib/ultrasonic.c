#include <avr/io.h>
#include <util/delay.h>
#include "ultrasonic.h"

/* Sound travels roughly 58 us per centimetre round trip. The echo pulse is
   timed with a busy-wait loop stepping in 1 us increments. */
#define ULTRASONIC_US_PER_CM 58
#define ULTRASONIC_TIMEOUT_US (ULTRASONIC_NO_ECHO * ULTRASONIC_US_PER_CM)

void ultrasonicInit(void) {
	ULTRASONIC_TRIG_DDR |= (1 << ULTRASONIC_TRIG_PIN);
	ULTRASONIC_TRIG_PORT &= ~(1 << ULTRASONIC_TRIG_PIN);

	ULTRASONIC_ECHO_DDR &= ~(1 << ULTRASONIC_ECHO_PIN);
	ULTRASONIC_ECHO_PORT &= ~(1 << ULTRASONIC_ECHO_PIN);   /* no pull-up */
}

uint16_t ultrasonicReadCM(void) {
	uint16_t elapsed = 0;

	/* 10 us trigger pulse starts a measurement */
	ULTRASONIC_TRIG_PORT &= ~(1 << ULTRASONIC_TRIG_PIN);
	_delay_us(2);
	ULTRASONIC_TRIG_PORT |= (1 << ULTRASONIC_TRIG_PIN);
	_delay_us(10);
	ULTRASONIC_TRIG_PORT &= ~(1 << ULTRASONIC_TRIG_PIN);

	while ((ULTRASONIC_ECHO_INPUT & (1 << ULTRASONIC_ECHO_PIN)) == 0) {
		_delay_us(1);
		elapsed++;
		if (elapsed >= ULTRASONIC_TIMEOUT_US) {
			return ULTRASONIC_NO_ECHO;
		}
	}

	elapsed = 0;
	while ((ULTRASONIC_ECHO_INPUT & (1 << ULTRASONIC_ECHO_PIN)) != 0) {
		_delay_us(1);
		elapsed++;
		if (elapsed >= ULTRASONIC_TIMEOUT_US) {
			return ULTRASONIC_NO_ECHO;
		}
	}

	return elapsed / ULTRASONIC_US_PER_CM;
}
