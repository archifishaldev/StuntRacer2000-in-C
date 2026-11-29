/* intro.h -- the intro (Intro.Intro) */

/* The intro (Intro.Intro): television static over two MODE 8 screen banks
 * that breaks up into the promotional picture, with the Fuzz voice.
 */
#ifndef SR_INTRO_H
#define SR_INTRO_H

#include <stdint.h>

struct sr;

#define INTRO_W 640   /* MODE 8: 640 by 256, 2 bits a pixel */
#define INTRO_H 256
#define INTRO_BANK 40960

struct intro
{
  uint8_t mem[2 * INTRO_BANK];  /* bank 1 the picture, bank 2 the static */
  uint32_t r1, r2;    /* fuzzy%'s generator */
  uint32_t merge;     /* !merge%: 0 static, else bits 2 and 3 */
  uint32_t start;     /* the display start (OS_Word 22) */
  int phase;
  int time;     /* TIME in centiseconds */
};

/* PROCsetup: load Intro/PromoPic from the game directory into bank 1 and
 * start the Fuzz voice on channel 1. Returns 0, or -1 if the file is bad.
 */
int intro_init(struct sr *g, struct intro *t, const char *dir);

/* fuzzy%: one pass over bank 2. */
void intro_fuzz(struct intro *t);

/* One 50 Hz frame of the BASIC's loops. Returns 0 when the intro is over. */
int intro_step(struct sr *g, struct intro *t);

/* The displayed picture as palette numbers 0-3 (0 white to 3 black). */
void intro_pixels(const struct intro *t, uint8_t *px);

/* The intro's palette (COLOUR 0-3) as RGB. */
extern const uint32_t intro_rgb[4];

#endif
