/* 3D models: rotate, clip, project and draw (Code, &24FD0-&2634C). */
#ifndef SR_MODEL_H
#define SR_MODEL_H

#include <stdint.h>

/* &25530: build the view matrix at &25594 from the angles at &255C4-&255CC. */
void model_matrix(void);

/* &26054: draw the ground quad (colour &DD) unless the view is near level. */
void model_horizon(void);

/* &24FD0: draw the model of the display-list entry at e (x, y, z, type at
 * +&C, distance at +&10).
 */
void model_draw(uint32_t e);

#endif
