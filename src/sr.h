/* sr.h -- the game state */

/* The game state: everything the engine keeps between calls, passed to every
 * function that needs it as `g`. Its interface to a host is sr2000.h.
 */
#ifndef SR_SR_H
#define SR_SR_H

#include <stdint.h>
#include "music.h"
#include "sound.h"
#include "sr2000.h"

#define ARC_MEM_SIZE 0x80000u

enum sr_build
{
  SR_BUILD_UNKNOWN,
  SR_BUILD_1994,
  SR_BUILD_1998
};

/* Screen memory: two mode 9 banks of &A000 bytes at the top of the low 32 MB. */
#define ARC_SCREEN 0x1FEC000u
#define ARC_SCREEN_SIZE 0x14000u

struct sr
{
  enum sr_build build;                 /* detected from Code.Control */
  uint8_t       mem[ARC_MEM_SIZE];     /* the memory image (mem.h) */
  uint8_t       screen[ARC_SCREEN_SIZE];
  uint8_t       sink;                  /* screen writes outside the banks */
  uint8_t       key_state[256];        /* keys down, by internal key number */
  int32_t       race_input[2];         /* the players' control bits */
  uint8_t       names[17 * 6 * 16];    /* the computer drivers' names */
  char          name[16];              /* game_ai_name's and name_at's result */
  uint8_t       text[256][8];          /* Code.SRText's characters (load_text) */
  int           letters;               /* the glyphs the front end has drawn, for PROCa's typing */
  int           shown;                 /* 0, or 1 + the glyphs drawn so far of PROCa's typing */
  uint8_t       icons[0x8000];         /* Code.Icons, a sprite file without its size word */
  struct snd    snd;
  struct music  music;
};

#endif
