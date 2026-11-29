/* Race frame loop (Control). */
#ifndef SR_RACE_H
#define SR_RACE_H

#include <stdint.h>

/* &6F77C: reset the world lists, move every car one step, then draw the
 * player's view into the next screen bank. The lap and timer logic between
 * frames is in race_run.
 */
void race_frame(void);

/* &6F0EC: run `frames` frames of the race: keys, control bits, track
 * animations, lap times, checkpoints and laps, then race_frame. `play` is 0
 * while paused. The players' control bits come from race_input.
 */
void race_run(int32_t frames, int32_t r1, int32_t play);

extern int32_t race_input[2];

#endif
