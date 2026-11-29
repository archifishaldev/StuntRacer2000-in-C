/* intro.c -- the intro */

/* The intro: a rewrite of Intro.Intro's BASIC around a translation of its
 * assembler routine fuzzy% (Intro lines 690-730).
 */
#include "intro.h"
#include <stdlib.h>
#include <string.h>
#include "load.h"
#include "sound.h"

#define BANK INTRO_BANK
#define COUNTDOWN (160 * 255 + 156) /* countdown%: the last word of a bank */
#define FUZZ_PITCH 0x100
#define HOLD 150    /* cs: the picture before Intro/Pic1 */

const uint32_t intro_rgb[4] = { 0xFFFFFF, 0xC4C4C4, 0x606060, 0x000000 }; /* line 650 */

/* BASIC's RND(n): 1 to n. */
static int rnd(int n)
{
  return 1 + rand() % n;
}

/* *VOLUME v on the Fuzz: SoundChannels' scale takes 2 * (127 - v) log steps
 * off; &180 changes the level without restarting the sample.
 */
static void volume(struct sr *g, int v)
{
  snd_control(g, 1, 0x180 | (2 * v - 127), FUZZ_PITCH, -1);
}

static uint32_t word(const struct intro *t, uint32_t a)
{
  return (uint32_t)t->mem[a] | (uint32_t)t->mem[a + 1] << 8 | (uint32_t)t->mem[a + 2] << 16 |
         (uint32_t)t->mem[a + 3] << 24;
}

/* LDR on the ARM2: an unaligned address rotates the aligned word. */
static uint32_t ldr(const struct intro *t, uint32_t a)
{
  uint32_t w;
  uint32_t r;

  w = word(t, a & ~3u);
  r = (a & 3) * 8;
  return r != 0 ? w >> r | w << (32 - r) : w;
}

static void str(struct intro *t, uint32_t a, uint32_t v)
{
  t->mem[a] = (uint8_t)v;
  t->mem[a + 1] = (uint8_t)(v >> 8);
  t->mem[a + 2] = (uint8_t)(v >> 16);
  t->mem[a + 3] = (uint8_t)(v >> 24);
}

int intro_init(struct sr *g, struct intro *t, const char *dir)
{
  memset(t->mem, 0xFF, sizeof t->mem);  /* CLS in colour 3 */
  t->r1 = 1023;
  t->r2 = 1023;
  t->merge = 0;
  t->start = BANK;      /* PROCs113(2) */
  t->phase = 0;
  t->time = 0;
  if (load_unpacked(dir, "Intro/PromoPic", t->mem, BANK) != 0)
    return -1;
  snd_voices(g, 1);        /* line 270: VOICES 1 */
  snd_attach(g, 1, "Fuzz");      /* line 280: VOLUME 105, SOUND 1,-15,&100,-1 */
  snd_control(g, 1, 0x100 | (2 * 105 - 127), FUZZ_PITCH, -1);
  return 0;
}

void intro_fuzz(struct intro *t)
{
  int32_t r4;
  uint32_t r9;
  uint32_t r0;
  uint32_t r1;
  uint32_t rot;
  int half;
  uint32_t r8;
  uint32_t r10;

  r4 = COUNTDOWN;
  r9 = 0;       /* R5 + nextscreen%: bank 1 */
  for (;;)
  {
    r0 = t->r1;   /* .fuzzyloop% */
    r1 = t->r2;
    rot = r1 & 31;    /* EOR R0,R0,R1,ROR R1 */
    r0 ^= rot != 0 ? r1 >> rot | r1 << (32 - rot) : r1;
    r1 += r0;
    t->r1 = r0;
    t->r2 = r1;
    if (t->merge == 0)    /* .directstore% */
    {
      str(t, BANK + (uint32_t)r4, r0);
      r4 -= 4;
      if (r4 < 0)
        return;
      str(t, BANK + (uint32_t)r4, r1);
      r4 -= 4;
      if (r4 < 0)
        return;
      continue;
    }
    for (half = 0; half < 2; half++)
    {
      r8 = (r0 & r1) | r0;
      if (t->merge & 4)
      {
        r8 |= r1;
        if (half == 0 && (r0 & 15) != 0)
          r9 += r1 >> 31;
      }
      r10 = ldr(t, r9 + (uint32_t)r4);
      if (t->merge & 8)
        r10 = ~r10;
      str(t, BANK + (uint32_t)r4, r10 | r8);
      r4 -= 4;
      if (r4 < 0)
        return;
    }
  }
}

int intro_step(struct sr *g, struct intro *t)
{
  switch (t->phase)
  {
  case 0:     /* lines 290-300: static */
    intro_fuzz(t);
    if (rnd(10) == 1)
      volume(g, 100 + rnd(9));
    if ((t->time += 2) >= 150)
    {
      t->phase = 1;
      t->time = 0;
    }
    return 1;
  case 1:     /* lines 320-350: the picture shows through, the screen rolls */
    intro_fuzz(t);
    if (rnd(5) == 1)
    {
      volume(g, 90 + rnd(27));
      t->merge = t->r1 ^ t->r2;
    }
    t->start = BANK + (rnd(5) == 1 ? (uint32_t)rnd(5120) : 0);
    t->start &= ~15u; /* MEMC's display start is in 16 bytes */
    if ((t->time += 2) >= 250)
      t->phase = 2;
    return 1;
  case 2:     /* lines 360-370 */
    t->start = BANK;
    t->merge = 8;
    intro_fuzz(t);
    t->phase = 3;
    t->time = 0;
    return 1;
  case 3:     /* PROCs113(1): the clean picture, RMKILL Fuzz */
    t->start = 0;
    snd_control(g, 1, 0, FUZZ_PITCH, 0);
    t->phase = 4;
    return 1;
  default:    /* it stays while !RunImage loads */
    return (t->time += 2) < HOLD;
  }
}

void intro_pixels(const struct intro *t, uint8_t *px)
{
  uint32_t i;
  uint8_t b;
  int p;

  for (i = 0; i < BANK; i++)
  {
    b = t->mem[(t->start + i) % (2 * BANK)];  /* the display wraps round the screen memory */
    for (p = 0; p < 4; p++)
      px[i * 4 + (uint32_t)p] = b >> (2 * p) & 3;
  }
}
