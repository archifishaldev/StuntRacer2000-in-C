/* model.h -- 3D models: rotate, clip, project and draw (Code &24FD0-&2634C) */

#ifndef SR_MODEL_H
#define SR_MODEL_H

#include <stdint.h>

/* &25530: build the view matrix at &25594 from the angles at &255C4-&255CC. */
void model_matrix(void);

/* &25530 for any angles (three words) and matrix (12 words). */
void model_matrix_from(uint32_t angles, uint32_t m);

/* &24E88: rotate the (x, y, z) at out + 12 by the matrix m into out as
 * (x, depth, y).
 */
void model_rotate(uint32_t m, uint32_t out);

/* &25FDC: draw n points at pts with poly_draw, keeping colour and n at
 * pts + &40 and + &44.
 */
void model_poly(uint32_t pts, int32_t colour, int32_t n);

/* &26054: draw the ground quad (colour &DD) unless the view is near level. */
void model_horizon(void);

/* &24FD0: draw the model of the display-list entry at e (x, y, z, type at
 * +&C, distance at +&10).
 */
void model_draw(uint32_t e);

/* &2313C: empty the depth-sorted draw list. */
void model_sort_reset(void);

/* &24A18: draw the sky and every display-list entry in view. screen and the
 * window (w = width - 1, h = height - 1) as for poly_window; a0-a2 are the
 * view angles, cx-cz the camera position and sky the sky pattern (40 bytes).
 */
void model_scene(uint32_t screen,
                 int32_t  a0,
                 int32_t  a1,
                 int32_t  a2,
                 int32_t  cx,
                 int32_t  cy,
                 int32_t  cz,
                 int32_t  sky,
                 int32_t  w,
                 int32_t  h);

#endif
