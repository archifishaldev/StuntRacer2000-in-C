/* world.h -- track world: collision probe and display-list insert */

#ifndef SR_WORLD_H
#define SR_WORLD_H

#include <stdint.h>

#include "addr.h"

struct sr;

/* Collision results, written by world_probe (&23CB4). */

void world_probe(struct sr *g, int32_t x, int32_t y, int32_t z);
void world_insert(struct sr *g,
                  int32_t    a0,
                  int32_t    a1,
                  int32_t    a2,
                  int32_t    x,
                  int32_t    y,
                  int32_t    z,
                  int32_t    d1,
                  int32_t    d2,
                  int32_t    d3,
                  int32_t    type,
                  uint32_t   ret);
/* &2B4B0, &2B64C, &2B594: move the animated track parts one frame. */
void world_animate(struct sr *g);

/* &25B74 (gl%, Code vector 56): View Track's plan of the track, every
 * object's upward faces (normal word > &1000) drawn flat with the height
 * leaning them right and down by z / 8, x and y less (x0, y0), shifted
 * right by zoom. `marker` plots a point at each object's origin; `small`
 * = 1 draws the faces marked &FF as small triangles. View Track passes
 * A% = 0, B% = zoom, C% = x0, D% = y0, F% = 0 and G%.
 */
void world_map(struct sr *g,
               int32_t    r0,
               int32_t    zoom,
               int32_t    x0,
               int32_t    y0,
               int32_t    marker,
               int32_t    small);

#endif
