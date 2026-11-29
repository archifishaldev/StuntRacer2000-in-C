/* race.h -- race frame loop (Control) */

#ifndef SR_RACE_H
#define SR_RACE_H

#include <stdint.h>

/* &6F77C: reset the world lists, move every car one step, then draw the
 * player's view into the next screen bank. The lap and timer logic between
 * frames is in race_run.
 */
void race_frame(void);

/* pn% (&6EEC8): the entrant browser's view from the camera car `cam`. */
void race_view(uint32_t cam);

/* &6F0EC: run `frames` frames of the race: keys, control bits, track
 * animations, lap times, checkpoints and laps, then race_frame. `play` is 0
 * while paused. The players' control bits come from race_input.
 */
void race_run(int32_t frames, int32_t r1, int32_t play);

extern int32_t race_input[2];

/* &6FFC0-&709BC: one pass of the race loop: the computer cars' race order,
 * race_run for one frame and the overlay. Returns 0 when the race should stop
 * ([&7504C] is no longer &FF).
 */
int race_loop(void);

/* &6FCD0-&6FFBC: start a race once the files and the front end's settings
 * are in memory (see load.h): the cars on the grid, the first frame and the
 * control streams rewound. Returns 0 if the front end's settings say not to
 * race.
 */
int race_start(void);

/* ud%, &6FE30: the rest of race_start, after it returns 0 for a loaded
 * video (state 4) so the front end can show the video's details first.
 * Returns 1.
 */
int race_resume(void);

/* &71340: a replay back to its start, paused. */
void race_rewind(void);

#endif
