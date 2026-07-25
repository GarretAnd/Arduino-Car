#include <avr/io.h>
#include <util/delay.h>
#include "motorlib.h"
#include "SteeringLib.h"
#include "ultrasonic.h"
#include "mazeLib.h"

#define STEER_STRAIGHT 128
#define STEER_LEFT     0
#define STEER_RIGHT    256

#define MOTOR_FORWARD  0
#define MOTOR_BACKWARD 1
#define MOTOR_STOP     2

typedef enum {MAZE_DRIVE, MAZE_TURN} maze_state_t;

static maze_state_t state = MAZE_DRIVE;

static void driveBoth(uint16_t speed, uint8_t cmd) {
	motorRun(speed, MOTOR1, cmd);
	motorRun(speed, MOTOR2, cmd);
}

void mazeInit(void) {
	ultrasonicInit();
	state = MAZE_DRIVE;
	driveBoth(0, MOTOR_STOP);
	steer(STEER_STRAIGHT);
}

/* One iteration of a left-hand-rule wall follower: drive forward while the
   path ahead is clear, otherwise stop and pulse forward with the wheels
   turned to a single consistent side until the way ahead opens up again. */
void mazeStep(void) {
	uint16_t distance = ultrasonicReadCM();

	if (distance > MAZE_WALL_DISTANCE_CM) {
		if (state != MAZE_DRIVE) {
			driveBoth(0, MOTOR_STOP);
			state = MAZE_DRIVE;
		}
		steer(STEER_STRAIGHT);
		driveBoth(MAZE_SPEED, MOTOR_FORWARD);
		return;
	}

	if (state != MAZE_TURN) {
		driveBoth(0, MOTOR_STOP);
		_delay_ms(100);
		state = MAZE_TURN;
	}

	/* wall ahead: keep the wall on the left by turning to the same side */
	steer(STEER_RIGHT);
	driveBoth(MAZE_SPEED, MOTOR_FORWARD);
	_delay_ms(150);
	driveBoth(0, MOTOR_STOP);
	_delay_ms(50);
}
