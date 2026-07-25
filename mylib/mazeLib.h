#ifndef MAZELIB_H
#define MAZELIB_H

#include <avr/io.h>

/* Distance (cm) at or below which the car considers the path blocked. */
#define MAZE_WALL_DISTANCE_CM 20

/* Constant speed used in maze mode (motor library range is 500-4000). */
#define MAZE_SPEED 1200

void mazeInit(void);
void mazeStep(void);

#endif
