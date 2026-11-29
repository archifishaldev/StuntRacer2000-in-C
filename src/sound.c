/* sound.c -- SoundChannels and the game's voice generators */

/* Sound: SoundChannels (RISC OS 3.10 ROM module, SWI base &40180) and the
 * game's voice generators (Code/Sounds, file type &FFA).
 *
 * Sound_Control (module +&B10) keeps for each channel an amplitude byte, a
 * pitch word (accumulator in the top 16 bits, increment in the bottom 16)
 * and a flags byte: &80 gate off, &40 gate on, &20 smooth update. Every
 * buffer of 208 samples the fill loop (+&1094) hands the highest flag to the
 * voice (GateOff, GateOn, Update or Fill).
 *
 * A voice steps through its sample data with the pitch word: each sample the
 * accumulator gains the increment, a carry out of it moves on 256 bytes, and
 * the byte read is that page + the accumulator's top 8 bits. So the step is
 * increment/256 bytes a sample. The data is 8-bit signed linear, scaled by
 * the channel's logarithmic amplitude (16 steps an octave, &7F full).
 */
#include "sound.h"
#include <math.h>
#include "music.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHANNELS 8
#define BUFFER 208  /* samples a channel per fill (SoundDMA) */
#define TUNING 0x6AB0 /* Sound_Tuning's default */
#define MAX_SEG 4
#define MUSIC -2  /* ExtensionMod, ExSound's voice */
#define TICK 10000  /* the sequencer's period in us */

struct voice
{
  char name[16];
  const int8_t *data;
  int own_pitch;  /* vh+&38: 0 steps by the segment's pitch, not the channel's */
  int nseg;
  struct
  {
    uint32_t start, end, count, pitch;
  } seg[MAX_SEG];
};

struct chan
{
  int voice;  /* -1 none */
  uint8_t amp;
  uint8_t flags;
  uint32_t pitch;
  int32_t dur;
  int active;
  int seg;
  uint32_t rep;
  uint32_t page;
  int pan;  /* stereo position, -127 left to 127 right */
};

int32_t snd_log[SND_LOG][5];
char    snd_log_name[SND_LOG][16];
int32_t snd_nlog;

static struct voice voices[16];
static int nvoices;
static struct chan chan[CHANNELS];
static uint32_t pitch_table[256]; /* module +&C94: 2^30 * 2^(i/256) */
static int16_t  mixed[BUFFER * 2];
static int      mixed_left;
static int      voices_on = CHANNELS;  /* VOICES: the channels VIDC shares its output between */
static int32_t  master = 4096; /* *VOLUME as a gain in 1/4096 */
static int16_t  vidc_lin[256]; /* a VIDC log byte to linear, +-4080 */
static int32_t  tick_us;

static uint32_t w32(const uint8_t *d, uint32_t a)
{
  return (uint32_t)d[a] | (uint32_t)d[a + 1] << 8 | (uint32_t)d[a + 2] << 16 | (uint32_t)d[a + 3] << 24;
}

/* The word an `ldr rX, [pc, #imm]` at a loads. */
static uint32_t literal(const uint8_t *d, uint32_t a)
{
  uint32_t i;

  i = w32(d, a);
  return w32(d, (i & 1u << 23) ? a + 8 + (i & 0xFFF) : a + 8 - (i & 0xFFF));
}

/* Parse one voice module: its init code (at word +4) loads the segment list
 * and the sample data offsets at init+8 and init+&14; the voice header is
 * what the `add r0, pc, #imm` before its `swi Sound_InstallVoice` points at.
 */
static int add_voice(const uint8_t *d, uint32_t len, const char *path)
{
  struct voice *v;
  uint32_t init;
  uint32_t seg;
  uint32_t dat;
  uint32_t i;
  uint32_t vh;
  uint32_t name;

  if (nvoices == (int)(sizeof voices / sizeof voices[0]) || len < 0x60)
    goto bad;
  v = &voices[nvoices];
  init = w32(d, 4);
  if (init + 0x18 > len || w32(d, init + 4) >> 12 != 0xE24F0)
    goto bad;
  seg = literal(d, init + 8);
  dat = literal(d, init + 0x14);
  for (i = 8; i + 4 <= len && w32(d, i) != 0xEF040183u; i += 4)
    ;
  if (i + 4 > len || seg >= len || dat >= len)
    goto bad;
  vh = i + (w32(d, i - 8) & 0xFF);
  if (vh + 0x3C > len || (name = vh + w32(d, vh + 0x1C)) >= len)
    goto bad;
  snprintf(v->name, sizeof v->name, "%s", (const char *)d + name);
  v->own_pitch = w32(d, vh + 0x38) == 0;
  v->data = (const int8_t *)d + dat;
  for (v->nseg = 0; seg + 20 <= len && w32(d, seg) != 0xFFFFFFFFu && v->nseg < MAX_SEG; seg += 20)
  {
    v->seg[v->nseg].start = w32(d, seg);
    v->seg[v->nseg].end = w32(d, seg + 4);
    v->seg[v->nseg].count = w32(d, seg + 8);
    v->seg[v->nseg].pitch = w32(d, seg + 12);
    if (v->seg[v->nseg].end > len - dat || v->seg[v->nseg].start > v->seg[v->nseg].end)
      goto bad;
    v->nseg++;
  }
  nvoices++;
  return 0;
bad:
  fprintf(stderr, "%s: bad voice module\n", path);
  return -1;
}

int snd_load(const char *dir)
{
  /* ponytail: EMOD (another "Engine") is the front end's choice by
   * config; the game loads Engine.
   */
  static const char *const file[] = { "BottomOut", "CheckPt", "Engine", "ExplodeMD2", "Finished", "Fuzz",
                                      "grass_skid", "Lap", "Mod2", "SCrash", "Start", "Transport", "Zoom"
                                    };
  char     path[512];
  size_t   k;
  int      i;
  FILE    *f;
  long     len;
  uint8_t *buf;

  for (i = 0; i < 256; i++)
  {
    pitch_table[i] = (uint32_t)lround(ldexp(pow(2.0, i / 256.0), 30));
    /* bit 0 sign, bits 1-4 the step in the chord, 5-7 the chord */
    vidc_lin[i] = (int16_t)((1 << ((i >> 5) + 4)) - 16 + ((i >> 1 & 15) << (i >> 5)));
    if (i & 1)
      vidc_lin[i] = (int16_t) - vidc_lin[i];
  }
  nvoices = 0;
  for (k = 0; k < sizeof file / sizeof file[0]; k++)
  {
    snprintf(path, sizeof path, "%s/Code/Sounds/%s,ffa", dir, file[k]);
    f = fopen(path, "rb");
    if (f == NULL)
    {
      fprintf(stderr, "%s: not found\n", path);
      return -1;
    }
    fseek(f, 0, SEEK_END);
    len = ftell(f);
    fseek(f, 0, SEEK_SET);
    buf = len > 0 ? malloc((size_t)len) : NULL;
    if (buf == NULL || fread(buf, 1, (size_t)len, f) != (size_t)len)
    {
      fclose(f);
      free(buf);
      fprintf(stderr, "%s: cannot read\n", path);
      return -1;
    }
    fclose(f);
    if (add_voice(buf, (uint32_t)len, path) != 0)
      return -1;
  }
  for (i = 0; i < CHANNELS; i++)
  {
    memset(&chan[i], 0, sizeof chan[i]);
    chan[i].voice = -1;
  }
  /* The front end (runimage, Ok% = 0); the race setup attaches the
   * engines.
   */
  snd_attach(2, "WHEELMD");
  snd_attach(4, "Start");
  voices_on = CHANNELS;
  snd_nlog = 0;
  return 0;
}

static void log_call(int32_t     swi,
                     int32_t     r0,
                     int32_t     r1,
                     int32_t     r2,
                     int32_t     r3,
                     const char *name)
{
  int32_t *e;

  if (snd_nlog >= SND_LOG)
  {
    snd_nlog++;
    return;
  }
  e = snd_log[snd_nlog];
  e[0] = swi;
  e[1] = r0;
  e[2] = r1;
  e[3] = r2;
  e[4] = r3;
  snprintf(snd_log_name[snd_nlog], sizeof snd_log_name[0], "%s", name != NULL ? name : "");
  snd_nlog++;
}

void snd_attach(int32_t ch, const char *name)
{
  int i;

  log_call(0x4018A, ch, 0, 0, 0, name);
  if (ch < 1 || ch > CHANNELS)
    return;
  if (strcmp(name, "ExtensionMod") == 0 && ch <= 4)
  {
    chan[ch - 1].voice = MUSIC;
    return;
  }
  for (i = 0; i < nvoices; i++)
    if (strcmp(voices[i].name, name) == 0)
    {
      chan[ch - 1].voice = i;
      chan[ch - 1].active = 0;
      return;
    }
}

void snd_voices(int n)
{
  if (n >= 1 && n <= CHANNELS)
    voices_on = n;
}

void snd_volume(int v)
{
  if (v >= 1 && v <= 127)
    master = (int32_t)lround(4096.0 * pow(2.0, -(127 - v) / 8.0));
}

void snd_stereo(int32_t ch, int32_t pos)
{
  log_call(0x40142, ch, pos, 0, 0, NULL);
  if (ch >= 1 && ch <= CHANNELS && pos >= -127 && pos <= 127)
    chan[ch - 1].pan = pos;
}

/* Module +&BAC: a pitch &100-&7FFF to the increment. */
static uint32_t increment(uint32_t p)
{
  uint32_t r;
  uint32_t s;

  r = p + TUNING;
  r = r >> 12 | r << 20;
  r &= ~0xFF0000u;
  s = (r ^ 0x1F) & 0xFF;
  return s >= 32 ? 0 : pitch_table[r >> 24] >> s;
}

uint32_t snd_pitch(int32_t p)
{
  uint32_t r;
  uint32_t s;

  if (p >= 0x8000)
    return (uint32_t)p;
  r = (uint32_t)p + TUNING;
  r = (r >> 12 | r << 20) & ~0xFF0000u;
  s = (r ^ 0xF) & 0xFF;
  return s >= 32 ? 0 : pitch_table[r >> 24] >> s;
}

void snd_control(int32_t ch, int32_t amp, int32_t pitch, int32_t dur)
{
  struct chan *c;
  uint32_t hi;
  int32_t  a;
  uint32_t inc;
  uint32_t p;

  log_call(0x40189, ch, amp, pitch, dur, NULL);
  if ((uint32_t)(ch & 15) - 1 >= CHANNELS)
    return;
  c = &chan[(ch & 15) - 1];
  hi = (uint32_t)amp >> 8 & 0xFF;
  if (hi == 0 || hi == 0xFF)
  {
    a = (int16_t)amp;
    if (a > 0)
      return;
    a = a == 0 ? 0 : (int32_t)((((uint32_t)(a - 1) & 15) << 2) ^ 0x7F);
  }
  else if (hi == 1)
  {
    a = amp;
  }
  else
  {
    return;
  }
  c->amp = (uint8_t)(a & 0x7F);
  if (pitch >= 0x8000)
  {
    inc = (uint32_t)pitch;
  }
  else
  {
    p = (uint32_t)pitch;
    if (pitch < 0x100)
      p = ((p * 0x555555u) >> 16) + 0x2E56;
    inc = increment(p);
  }
  c->pitch = (c->pitch & 0xFFFF0000u) | (inc & 0xFFFF);
  if ((uint32_t)dur == 0xFF)
    dur = 0x0FFFFFFF;
  if ((uint32_t)dur * 5 != 0)
    c->dur = (int32_t)((uint32_t)dur * 5);
  c->flags &= 0x1F;
  if ((a & 0x7F) == 0)
    c->flags |= 0x80;
  c->flags |= (a & 0x80) ? 0x20 : 0x40;
}

/* One buffer of channel c into acc (left, right). */
static void fill(struct chan *c, int32_t *acc)
{
  const struct voice *v;
  int32_t gain;
  int32_t l;
  int32_t r;
  int i;
  uint32_t hi;
  uint32_t inc;
  uint32_t pos;
  int32_t s;
  uint8_t log[BUFFER];

  l = c->pan <= 0 ? 256 : 256 * (127 - c->pan) / 127;
  r = c->pan >= 0 ? 256 : 256 * (127 + c->pan) / 127;
  if (c->voice == MUSIC)
  {
    /* VIDC log bytes; +-4080 linear is the voices' +-128 * 32 */
    c->flags &= 0x1F;
    music_fill((int)(c - chan), log, BUFFER);
    for (i = 0; i < BUFFER; i++)
    {
      acc[i * 2] += vidc_lin[log[i]] * l >> 5;
      acc[i * 2 + 1] += vidc_lin[log[i]] * r >> 5;
    }
    return;
  }
  if (c->flags & 0x80)
  {
    c->active = 0;
  }
  else if ((c->flags & 0x40) && c->voice >= 0)
  {
    c->active = 1;
    c->seg = 0;
    c->rep = voices[c->voice].seg[0].count;
    c->page = 0;
  }
  c->flags &= 0x1F;
  if (!c->active || c->amp == 0)
    return;
  v = &voices[c->voice];
  /* 2^(-(&7F - amp)/16) in 1/4096 */
  gain = (int32_t)lround(4096.0 * pow(2.0, -(0x7F - c->amp) / 16.0));
  for (i = 0; i < BUFFER && c->active; i++)
  {
    hi = c->pitch >> 16;
    inc = v->own_pitch ? v->seg[c->seg].pitch : (c->pitch & 0xFFFF);
    hi += inc;
    c->page += (hi >> 16) * 256;
    hi &= 0xFFFF;
    c->pitch = hi << 16 | (c->pitch & 0xFFFF);
    pos = v->seg[c->seg].start + c->page + (hi >> 8);
    if (pos >= v->seg[c->seg].end)
    {
      c->page = 0;
      if (c->rep > 1)
      {
        c->rep--;
      }
      else if (++c->seg < v->nseg)
      {
        c->rep = v->seg[c->seg].count;
      }
      else
      {
        c->active = 0;
      }
      continue;
    }
    s = v->data[pos] * gain >> 12;
    acc[i * 2] += s * l;
    acc[i * 2 + 1] += s * r;
  }
}

void snd_mix(int16_t *out, int frames)
{
  int32_t acc[BUFFER * 2];
  int     i;
  int     n;
  int32_t s;

  while (frames > 0)
  {
    if (mixed_left == 0)
    {
      memset(acc, 0, sizeof acc);
      for (tick_us += BUFFER * 48; tick_us >= TICK; tick_us -= TICK)
        music_tick();
      for (i = 0; i < voices_on; i++) /* channels above VOICES are not played */
        fill(&chan[i], acc);
      for (i = 0; i < BUFFER * 2; i++)
      {
        s = acc[i] / voices_on; /* each channel +-128 * 256, a share of VIDC's time */
        s = (int32_t)((int64_t)s * master >> 12);
        mixed[i] = (int16_t)(s > 32767 ? 32767 : s < -32768 ? -32768 : s);
      }
      mixed_left = BUFFER;
    }
    n = frames < mixed_left ? frames : mixed_left;
    memcpy(out, mixed + (BUFFER - mixed_left) * 2, (size_t)n * 2 * sizeof *out);
    out += n * 2;
    frames -= n;
    mixed_left -= n;
  }
}
