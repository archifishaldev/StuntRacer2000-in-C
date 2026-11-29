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

#define ARC_MEM_SIZE 0x80000u

extern uint8_t arc_mem[ARC_MEM_SIZE];

static inline int32_t rd32(uint32_t a)
{
  const uint8_t *p = arc_mem + (a & (ARC_MEM_SIZE - 1));

  return (int32_t)((uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24);
}

static inline void wr32(uint32_t a, int32_t v)
{
  uint8_t *p = arc_mem + (a & (ARC_MEM_SIZE - 1));
  uint32_t u = (uint32_t)v;

  p[0] = (uint8_t)u;
  p[1] = (uint8_t)(u >> 8);
  p[2] = (uint8_t)(u >> 16);
  p[3] = (uint8_t)(u >> 24);
}

/* Screen memory: two mode 9 banks of &A000 bytes at the top of the low 32 MB. */
#define ARC_SCREEN 0x1FEC000u
#define ARC_SCREEN_SIZE 0x14000u

extern uint8_t arc_screen[ARC_SCREEN_SIZE];

/* Writes outside the screen are dropped. */
static inline uint8_t *screen_at(uint32_t a)
{
  static uint8_t sink;

  a -= ARC_SCREEN;
  return a < ARC_SCREEN_SIZE ? arc_screen + a : &sink;
}

static inline uint8_t rd8(uint32_t a)
{
  return arc_mem[a & (ARC_MEM_SIZE - 1)];
}

static inline void wr8(uint32_t a, uint8_t v)
{
  arc_mem[a & (ARC_MEM_SIZE - 1)] = v;
}

/* A word anywhere: game memory or screen (0 outside both). */
static inline uint32_t arc_load(uint32_t a)
{
  uint8_t *p;

  if (a < ARC_MEM_SIZE)
    return (uint32_t)rd32(a);
  p = screen_at(a);
  if (a - ARC_SCREEN > ARC_SCREEN_SIZE - 4)
    return 0;
  return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

static inline void arc_store(uint32_t a, uint32_t v)
{
  int i;

  if (a < ARC_MEM_SIZE)
  {
    wr32(a, (int32_t)v);
    return;
  }
  for (i = 0; i < 4; i++)
    *screen_at(a + (uint32_t)i) = (uint8_t)(v >> (8 * i));
}

#endif
