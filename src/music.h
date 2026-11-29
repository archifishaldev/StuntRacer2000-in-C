/* music.h -- ExSound tune player and ExtensionMod voice */

/* Music: the ExSound module's tune player (Code/ExSound, v3.30) and its
 * ExtensionMod voice, which the front end attaches to channels 1-4.
 */
#ifndef SR_MUSIC_H
#define SR_MUSIC_H

#include <stdint.h>

/* ExS_MusicLoad (SWI 7): load Music/Type<tune> from the game directory `dir`
 * and its samples from Notes, then start it; tune -1 is the intro's
 * Intro/Start with its samples in Intro. Returns 0, or -1 if a file is
 * missing or bad (the music then stays stopped).
 */
int music_load(const char *dir, int tune);

/* ExS_MusicStart (SWI 10): play the loaded tune from the top. */
void music_start(void);

/* ExS_MusicStop (SWI 11): stop and silence the four voices. */
void music_stop(void);

/* 1 while a tune plays. */
int music_playing(void);

/* The 100 Hz sequencer (the module's TickerV handler). */
void music_tick(void);

/* ExtensionMod's fill: `n` (a multiple of 4) VIDC log samples of voice
 * v (0-3, channel v + 1) into out.
 */
void music_fill(int v, uint8_t *out, int n);

#endif
