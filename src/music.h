/* music.h -- ExSound tune player and ExtensionMod voice */

/* Music: the ExSound module's tune player (Code/ExSound, v3.30) and its
 * ExtensionMod voice, which the front end attaches to channels 1-4.
 */
#ifndef SR_MUSIC_H
#define SR_MUSIC_H

#include <stdint.h>

struct sr;

#define MUSIC_SAMPLES 32

struct music_voice      /* &698: four of &20 bytes */
{
  uint32_t end; /* +0 */
  uint32_t loop;  /* +4: subtracted at the end, 0 none */
  int32_t  dur;  /* +8: buffers until the release */
  uint32_t env; /* +&C: bit 31 hold, else the top byte is the fall in volume */
  uint32_t step;  /* +&10: fraction in bits 16-23, whole bytes in 24-31 */
  uint32_t ptr; /* +&14 */
  int32_t  vol;  /* +&18: 0-127 */
};

/* The tune player's state. */
struct music
{
  uint8_t           *arena;    /* [&97C]: the samples */
  uint32_t           arena_len;
  struct
  {
    uint32_t off;   /* &87C: -1 empty */
    uint32_t len;
  } slot[MUSIC_SAMPLES];
  uint8_t           *song;   /* [&1790] */
  uint32_t           song_len;
  struct music_voice voice[4];
  int32_t            offset[4]; /* &868: each voice's sample pitch offset */
  int                playing;   /* [&1218] */
  uint32_t           row;    /* [&1364]: byte offset in the pattern */
  uint32_t           order;    /* [&1368] */
  int32_t            speed;   /* [&1774] */
  int32_t            reload;    /* [&1778] */
  uint32_t           chan_ptr[4];  /* &177C: the patterns playing, 0 none */
  uint32_t           area_c;   /* [&1794] */
  uint32_t           area_b;   /* [&1798] */
  uint32_t           area_a;   /* [&179C] */
  uint32_t           last;   /* [&17A0] */
  uint32_t           loop_to;  /* [&17A4] */
  uint32_t           volume;   /* [&17A8]: 127 - ExS_MusicVolume */
  uint32_t           fade;   /* [&17AC]: ExS_MusicFade's rate in the bottom 16 bits */
  uint32_t           row_end;  /* [&17B0] */
  uint32_t           fade_end; /* [&17B4] */
  int32_t            end_fall;  /* [&1618] */
};

/* ExS_MusicLoad (SWI 7): load Music/Type<tune> from the game directory `dir`
 * and its samples from Notes, then start it; tune -1 is the intro's
 * Intro/Start with its samples in Intro. Returns 0, or -1 if a file is
 * missing or bad (the music then stays stopped).
 */
int music_load(struct sr *g, const char *dir, int tune);

/* ExS_MusicStart (SWI 10): play the loaded tune from the top. */
void music_start(struct sr *g);

/* ExS_MusicStop (SWI 11): stop and silence the four voices. */
void music_stop(struct sr *g);

/* 1 while a tune plays. */
int music_playing(struct sr *g);

/* The 100 Hz sequencer (the module's TickerV handler). */
void music_tick(struct sr *g);

/* ExtensionMod's fill: `n` (a multiple of 4) VIDC log samples of voice
 * v (0-3, channel v + 1) into out.
 */
void music_fill(struct sr *g, int v, uint8_t *out, int n);

#endif
