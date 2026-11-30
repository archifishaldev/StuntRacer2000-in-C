/* hud.h -- race overlay: lap time, laps, position and messages */

#ifndef SR_HUD_H
#define SR_HUD_H

struct sr;

/* &70204: draw the overlay for the frame just drawn (one-player race). */
void hud_draw(struct sr *g);

/* &71388: the start sign by VDU over the frame race_step drew in the bank
 * at &1FF6000, n = 3, 2, 1 or 0 (GO).
 */
void hud_start(struct sr *g, int n);

#endif
