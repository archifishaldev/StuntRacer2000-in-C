/* poly.h -- 2D drawing into the 4 bpp screen (Poly_Code) */

/* Poly_Code: 2D drawing into the 4 bpp screen (mode 9, 160 bytes a row).
 *
 * Coordinates are relative to the centre of the view window. A colour is one
 * byte: the low nibble goes to even pixels and the high nibble to odd pixels,
 * and polygons swap the two on every other row, which gives a dither.
 */
#ifndef SR_POLY_H
#define SR_POLY_H

#include <stdint.h>

struct sr;

/* &C480: set the screen address and the window size (width - 1, height - 1). */
void poly_window(struct sr *g, uint32_t screen, int32_t w, int32_t h);

/* &C6B0: fill the polygon of n points (x, y words) at pts, or draw a line when
 * n is 2. The points are moved to window coordinates in place and the first
 * point is copied after the last.
 */
void poly_draw(struct sr *g, uint32_t pts, int32_t colour, int32_t n);

/* &C5EC: plot one byte (two pixels) at x, y. */
void poly_plot(struct sr *g, int32_t x, int32_t y, int32_t colour);

/* &C4C4: filled ellipse at x, y, half-height ry, half-width rx. */
void poly_ellipse(struct sr *g,
                  int32_t    x,
                  int32_t    y,
                  int32_t    ry,
                  int32_t    rx,
                  int32_t    colour);

#endif
