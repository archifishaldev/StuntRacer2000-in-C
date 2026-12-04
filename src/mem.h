/* mem.h -- the game's memory image */

/* The game's memory image.
 *
 * The original files are loaded at their original addresses, as the BASIC
 * front end does. The C code replaces the ARM code but keeps the data where it
 * was, so pointers stored in the data (model tables, grid cells) stay valid and
 * the state can be compared word for word with the original running under
 * Unicorn (tools/difftest.py). Addresses are 26-bit Arc logical addresses.
 */
#ifndef SR_MEM_H
#define SR_MEM_H

#include <stdint.h>
#include "addr.h"
#include "sr.h"
#include "build_map.h"

static inline int32_t rd32(struct sr *g, uint32_t a)
{
  const uint8_t *p;
  uint32_t       v;

  a = build_map_address(g, a);
  p = g->mem + (a & (ARC_MEM_SIZE - 1));
  v = (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
  return (int32_t)v;
}

/* Reads a word known to hold a pointer. */
static inline uint32_t rdptr(struct sr *g, uint32_t a)
{
  return build_map_pointer_from_memory(g, (uint32_t)rd32(g, a));
}

static inline void wr32(struct sr *g, uint32_t a, int32_t v)
{
  uint32_t u = (uint32_t)v;
  uint8_t *p;

  a = build_map_address(g, a);
  p = g->mem + (a & (ARC_MEM_SIZE - 1));
  p[0] = (uint8_t)u;
  p[1] = (uint8_t)(u >> 8);
  p[2] = (uint8_t)(u >> 16);
  p[3] = (uint8_t)(u >> 24);
}

/* Writes a word known to hold a pointer. */
static inline void wrptr(struct sr *g, uint32_t a, uint32_t v)
{
  wr32(g, a, (int32_t)build_map_pointer_to_memory(g, v));
}

/* Writes outside the screen are dropped. */
static inline uint8_t *screen_at(struct sr *g, uint32_t a)
{
  a -= ARC_SCREEN;
  return a < ARC_SCREEN_SIZE ? g->screen + a : &g->sink;
}

static inline uint8_t rd8(struct sr *g, uint32_t a)
{
  a = build_map_address(g, a);
  return g->mem[a & (ARC_MEM_SIZE - 1)];
}

static inline void wr8(struct sr *g, uint32_t a, uint8_t v)
{
  a = build_map_address(g, a);
  g->mem[a & (ARC_MEM_SIZE - 1)] = v;
}

/* A word anywhere: game memory or screen (0 outside both). */
static inline uint32_t arc_load(struct sr *g, uint32_t a)
{
  uint8_t *p;

  if (a < ARC_MEM_SIZE)
    return (uint32_t)rd32(g, a);
  p = screen_at(g, a);
  if (a - ARC_SCREEN > ARC_SCREEN_SIZE - 4)
    return 0;
  return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

static inline void arc_store(struct sr *g, uint32_t a, uint32_t v)
{
  int i;

  if (a < ARC_MEM_SIZE)
  {
    wr32(g, a, (int32_t)v);
    return;
  }
  for (i = 0; i < 4; i++)
    *screen_at(g, a + (uint32_t)i) = (uint8_t)(v >> (8 * i));
}

/* The state's memory image, screen, keys and sound log, for the difftest
 * (tools/difftest.py), which reaches them through ctypes.
 */
uint8_t *sr_mem(struct sr *g);
uint8_t *sr_screen(struct sr *g);
uint8_t *sr_keys(struct sr *g);
int32_t *sr_snd_log(struct sr *g, int32_t **nlog, char **names);

#endif
