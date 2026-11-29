/* hud.h -- race overlay: lap time, laps, position and messages */

#ifndef SR_HUD_H
#define SR_HUD_H

struct sr;

/* &70204: draw the overlay for the frame just drawn (one-player race). */
void hud_draw(struct sr *g);

#endif
