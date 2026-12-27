/*
 * frame60.h - 60 pictures a second in a mission (frame60.c).
 */
#ifndef DS2_FRAME60_H
#define DS2_FRAME60_H

#include <stdint.h>

/* game.frame_rate: 30 as on the console, or 60. Read at each picture. */
extern int ds2_frame_rate;

/* Around the mission's frame function (0x00023800, `frame` its object). */
void ds2_frame_begin(uint32_t frame);
void ds2_frame_end(void);
/* A logic step is about to run with the index the loop gave it: the index to
 * give it instead. */
uint32_t ds2_step_index(uint32_t index);
/* A logic step is done, the loop's `count` of the picture's steps before it:
 * the count to go on with (1 ends the loop). */
uint32_t ds2_step_done(uint32_t count);
/* The seconds of the last picture's logic, where the main loop has 1/30. */
float ds2_picture_seconds(float seconds);

#endif
