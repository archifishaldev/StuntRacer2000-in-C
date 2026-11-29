/* world.h -- track world: collision probe and display-list insert */

#ifndef SR_WORLD_H
#define SR_WORLD_H

#include <stdint.h>

struct sr;

#define TRACK 0x5444Cu    /* track buffer */
#define MODELS 0x2B8CCu   /* 256 model pointers */
#define SIN 0x51F44u    /* sine, 4096 = 1.0, &5A0 entries per turn, indexed by byte offset */
#define COS 0x524E4u

/* Collision results, written by world_probe (&23CB4). */
#define PROBE_Z 0x23CA0u  /* minus the probe height */
#define PROBE_TYPE 0x23CA4u /* 1 = nothing, 0 = surface, negative = special */
#define PROBE_H 0x23CA8u  /* surface height */
#define PROBE_N 0x23CACu  /* handler calls + 1 */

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
