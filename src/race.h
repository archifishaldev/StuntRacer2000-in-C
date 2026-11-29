/* Race frame loop (Control). */
#ifndef SR_RACE_H
#define SR_RACE_H

/* &6F77C: reset the world lists, move every car one step, then draw the
 * player's view into the next screen bank. The lap and timer logic between
 * frames (&6F100) is not here yet.
 */
void race_frame(void);

#endif
