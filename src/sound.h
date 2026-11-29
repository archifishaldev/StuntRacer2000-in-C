/* sound.h -- SoundChannels SWIs and voice generators */

/* Sound: the RISC OS 3.10 SoundChannels SWIs the game calls and the voice
 * generator modules in Code/Sounds, mixed to stereo 16-bit samples.
 */
#ifndef SR_SOUND_H
#define SR_SOUND_H

#include <stdint.h>

struct sr;

#define SND_RATE 20833  /* samples a second per channel (48 us, the game's Sound_Configure) */

#define SND_CHANNELS 8
#define SND_BUFFER 208  /* samples a channel per fill (SoundDMA) */
#define SND_MAX_SEG 4

/* The last SND_LOG calls, for the difftest: { SWI, r0, r1, r2, r3 } with r1
 * of an attach in log_name.
 */
#define SND_LOG 64

struct snd_voice
{
  char          name[16];
  const int8_t *data;
  int           own_pitch;  /* vh+&38: 0 steps by the segment's pitch, not the channel's */
  int           nseg;
  struct
  {
    uint32_t start, end, count, pitch;
  } seg[SND_MAX_SEG];
};

struct snd_chan
{
  int      voice;  /* -1 none */
  uint8_t  amp;
  uint8_t  flags;
  uint32_t pitch;
  int32_t  dur;
  int      active;
  int      seg;
  uint32_t rep;
  uint32_t page;
  int      pan;  /* stereo position, -127 left to 127 right */
};

/* The sound system's state. */
struct snd
{
  struct snd_voice voices[16];
  int              nvoices;
  struct snd_chan  chan[SND_CHANNELS];
  uint32_t         pitch_table[256]; /* module +&C94: 2^30 * 2^(i/256) */
  int16_t          mixed[SND_BUFFER * 2];
  int              mixed_left;
  int              voices_on;  /* VOICES: the channels VIDC shares its output between */
  int32_t          master; /* *VOLUME as a gain in 1/4096 */
  int16_t          vidc_lin[256]; /* a VIDC log byte to linear, +-4080 */
  int32_t          tick_us;
  int32_t          log[SND_LOG][5];
  char             log_name[SND_LOG][16];
  int32_t          nlog;
};

/* Load the voice modules from the game directory `dir` and set up the
 * channels as the BASIC front end does for one player. Returns 0, or -1 if a
 * file is missing or bad.
 */
int snd_load(struct sr *g, const char *dir);

/* Sound_AttachNamedVoice (&4018A): channel ch (1-8) plays voice `name`.
 * An unknown name leaves the channel as it is. "ExtensionMod" (channels 1-4)
 * plays the music voice, which ignores Sound_Control.
 */
void snd_attach(struct sr *g, int32_t ch, const char *name);

/* Sound_Control (&40189): amplitude amp (-15..-1 linear, 0 off, &100-&1FF
 * logarithmic), pitch (&100-&7FFF in 1/4096 octave steps, &8000 up a raw
 * increment) and duration dur in 1/20 s (the game's voices ignore it).
 */
void snd_control(struct sr *g,
                 int32_t    ch,
                 int32_t    amp,
                 int32_t    pitch,
                 int32_t    dur);

/* Sound_Pitch (&40188): a pitch below &8000 to the 32-bit increment
 * (Sound_Control uses its top 16 bits); others unchanged.
 */
uint32_t snd_pitch(struct sr *g, int32_t p);

/* Sound_Stereo (&40142): channel ch's stereo position, -127 left to 127
 * right.
 */
void snd_stereo(struct sr *g, int32_t ch, int32_t pos);

/* VOICES n (Sound_Configure): VIDC plays n channels (1-8) in turn, so
 * each is 1/n of the output; the mix divides by n. The default is 8.
 */
void snd_voices(struct sr *g, int n);

/* *VOLUME v (1-127): SoundChannels' scale takes 2 * (127 - v) log steps
 * off every channel, so the output halves each 8 below 127. The default
 * is 127.
 */
void snd_volume(struct sr *g, int v);

/* Mix `frames` stereo frames (left, right) at SND_RATE into out. */
void snd_mix(struct sr *g, int16_t *out, int frames);

#endif
