/* music.c -- ExSound tune player and ExtensionMod voice */

/* Music: ExSound 3.30 (Code/ExSound, module offsets in the comments), the
 * tune player and ExtensionMod voice the front end uses for its music.
 *
 * A tune file (&C75) starts with a word of flags (bits 0-7 the last order
 * position, 8-15 the position to loop back to, bit 31 fade over the last six
 * positions), the offset of the pattern area and 32 offsets of sample file
 * names ("<Sounds$Dir>.NAME", ending in a control character). The pattern
 * area holds two bytes for each order position (speed in ticks a row, rows/4),
 * then at +&200 four rows of 256 pattern numbers (one for each channel), then
 * at +&600 the patterns: 32 rows of a word, &80 bytes each.
 *
 * A sample file (&C74) has four header words (loop length, end offset or 0
 * for the whole file, envelope, pitch offset) and then VIDC log bytes.
 */
#include "music.h"
#include <ctype.h>
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "sound.h"

#define SAMPLES 32
#define PAD 0x400 /* zeros past the last sample: a fill reads up to 4 steps past the end */

struct voice      /* &698: four of &20 bytes */
{
  uint32_t end; /* +0 */
  uint32_t loop;  /* +4: subtracted at the end, 0 none */
  int32_t dur;  /* +8: buffers until the release */
  uint32_t env; /* +&C: bit 31 hold, else the top byte is the fall in volume */
  uint32_t step;  /* +&10: fraction in bits 16-23, whole bytes in 24-31 */
  uint32_t ptr; /* +&14 */
  int32_t vol;  /* +&18: 0-127 */
};

static uint8_t *arena;    /* [&97C]: the samples */
static uint32_t arena_len;
static struct
{
  uint32_t off;   /* &87C: -1 empty */
  uint32_t len;
} slot[SAMPLES];
static uint8_t *song;   /* [&1790] */
static uint32_t song_len;
static struct voice voice[4];
static int32_t  offset[4]; /* &868: each voice's sample pitch offset */
static int      playing;   /* [&1218] */
static uint32_t row;    /* [&1364]: byte offset in the pattern */
static uint32_t order;    /* [&1368] */
static int32_t  speed;   /* [&1774] */
static int32_t  reload;    /* [&1778] */
static uint32_t chan_ptr[4];  /* &177C: the patterns playing, 0 none */
static uint32_t area_c;   /* [&1794] */
static uint32_t area_b;   /* [&1798] */
static uint32_t area_a;   /* [&179C] */
static uint32_t last;   /* [&17A0] */
static uint32_t loop_to;  /* [&17A4] */
static uint32_t volume;   /* [&17A8]: 127 - ExS_MusicVolume */
static uint32_t fade;   /* [&17AC]: ExS_MusicFade's rate in the bottom 16 bits */
static uint32_t row_end;  /* [&17B0] */
static uint32_t fade_end; /* [&17B4] */
static int32_t  end_fall;  /* [&1618] */

static uint32_t w32(const uint8_t *d, uint32_t i)
{
  return (uint32_t)d[i] | (uint32_t)d[i + 1] << 8 | (uint32_t)d[i + 2] << 16 | (uint32_t)d[i + 3] << 24;
}

static uint8_t song8(uint32_t i)
{
  return i < song_len ? song[i] : 0;
}

/* &72C: start sample s on voice v. */
static void note(int v, int s, int32_t vol, int32_t pitch, int32_t dur)
{
  struct voice *p;
  uint32_t rec;
  uint32_t data;
  uint32_t end;

  p = &voice[v & 3];
  s &= 0x1F;
  if (slot[s].off & 0x80000000u)
    return;
  p->vol = vol;
  p->dur = (int32_t)((uint32_t)dur * 0x100 >> 8); /* [&51C] = &100 */
  rec = slot[s].off;
  data = rec + 0x10;
  p->ptr = data;
  end = w32(arena, rec + 4);
  p->end = end != 0 ? data + end : data + slot[s].len - 0x10;
  p->loop = w32(arena, rec);
  p->env = w32(arena, rec + 8);
  offset[v & 3] = (int32_t)w32(arena, rec + 12);
  p->step = snd_pitch(pitch + offset[v & 3]) >> 17; /* [&518] = 0 */
}

/* &800: a new pitch, volume and duration for the sample playing. */
static void repitch(int v, int32_t vol, int32_t pitch, int32_t dur)
{
  struct voice *p;

  p = &voice[v & 3];
  p->vol = vol;
  p->step = snd_pitch(pitch + offset[v & 3]) >> 17;
  p->dur = (int32_t)((uint32_t)dur * 0x100 >> 8);
}

/* &988: release. */
static void rest(int v)
{
  voice[v & 3].env &= ~0x80000000u;
}

/* &161C: play event ev on voice v. */
static void event(int v, uint32_t ev)
{
  int32_t pan;
  int32_t vol;
  int32_t pitch;
  int32_t dur;

  if (ev == 0)
  {
    rest(v);
    return;
  }
  pan = (int32_t)((ev & 0x1800) >> 11) << 5;
  if (ev & 0x2000)
    pan = -pan;
  snd_stereo(v + 1, pan);
  pitch = (int32_t)((ev & 0x1FFC000) >> 10);
  vol = (int32_t)((ev >> 25) & ~1u) - (int32_t)(fade >> 24);
  if (vol < 0)
    vol = 0;
  vol -= end_fall;
  if (vol < 0)
    vol = 0;
  dur = (int32_t)((ev & 0x1E0) >> 5);
  if (ev & 0x200)
    dur <<= 4;
  if (ev & 0x400)
    dur <<= 2;
  if (ev & 0x2000000)
    repitch(v, vol, pitch, dur);
  else
    note(v, (int)(ev & 0x1F), vol, pitch, dur);
}

/* &1288: back to the top. */
static void top(void)
{
  area_a = w32(song, 4);
  area_b = area_a + 0x200;
  area_c = area_b + 0x400;
  order = 0;
  row = 0;
  last = w32(song, 0) & 0xFF;
  loop_to = w32(song, 0) >> 8 & 0xFF;
  fade_end = w32(song, 0) & 0x80000000u;
  speed = reload = song8(area_a);
  row_end = (uint32_t)song8(area_a + 1) << 2;
}

/* &13D8. ponytail: the per-channel hang counters (&1764, set by SWI &C for
 * sound effects on the music channels) are left out; the game never sets
 * them.
 */
void music_tick(void)
{
  int      c;
  int32_t  r7;
  uint32_t at;

  if (!playing || (fade & 0x80000000u))
    return;
  fade += fade << 16;
  if (--speed > 0)
    return;
  speed = reload;
  if (row >= row_end)
  {
    row = 0;
    order++;
  }
  if (order > last)
    order = loop_to;
  if (row == 0)
  {
    for (c = 0; c < 4; c++)
      chan_ptr[c] = area_c + ((uint32_t)song8(area_b + (uint32_t)c * 0x100 + order) << 7);
    speed = reload = song8(area_a + order * 2);
    row_end = (uint32_t)song8(area_a + order * 2 + 1) << 2;
  }
  r7 = fade_end ? 6 : -1;
  if ((int32_t)order < (int32_t)last - r7)
    end_fall = 0;
  else
    end_fall++;
  for (c = 0; c < 4; c++)
  {
    at = chan_ptr[c] + row;
    if (chan_ptr[c] != 0 && at + 4 <= song_len && w32(song, at) != 0xFFFFFFFFu)
      event(c, w32(song, at));
  }
  row += 4;
}

/* &558: ExtensionMod's fill. SoundChannels' log scale table ([&50C]) is
 * the identity at the full volume (127) the game keeps, so the attenuation
 * is 127 - volume, in steps of the log byte's bits 1-7.
 */
void music_fill(int v, uint8_t *out, int n)
{
  struct voice *p;
  uint32_t env;
  uint32_t step;
  uint32_t ptr;
  int32_t  vol;
  int32_t  att;
  int      i;
  int      k;
  uint32_t at;
  int32_t  s;

  p = &voice[v & 3];
  env = p->env;
  step = p->step;
  ptr = p->ptr;
  vol = p->vol & 0x7F;
  if (!(env & 0x80000000u))
  {
    env += env << 16;
    vol -= (int32_t)(env >> 24);
    if (vol <= 0)
    {
      p->vol = 0;
      memset(out, 0, (size_t)n);
      return;
    }
  }
  att = 0x7F - vol;
  for (i = 0; i < n; i += 4)
  {
    if (ptr >= p->end)
    {
      ptr -= p->loop;
      if (p->loop == 0)
      {
        p->vol = 0;
        p->ptr = ptr;
        memset(out + i, 0, (size_t)(n - i));
        return;
      }
    }
    for (k = 0; k < 4; k++)
    {
      step += step << 16;
      at = ptr + (step >> 24);
      s = (at < arena_len ? arena[at] : 0) - 2 * att;
      out[i + k] = (uint8_t)(s < 0 ? 0 : s);
    }
    ptr += step >> 24;
    step &= 0x00FFFFFFu;
  }
  if (--p->dur <= 0)
    env &= ~0x80000000u;
  p->env = env;
  p->step = step;
  p->ptr = ptr;
}

/* &F54 */
static void silence(void)
{
  int v;

  for (v = 0; v < 4; v++)
    note(v, 0, 0, 0, 0);
}

void music_stop(void)
{
  if (!playing)
    return;
  silence();
  playing = 0;
}

void music_start(void)
{
  if (song == NULL)
    return;
  fade = volume << 24;
  playing = 1;
  top();
}

int music_playing(void)
{
  return playing;
}

static uint8_t *read_file(const char *path, uint32_t *len, uint32_t pad)
{
  FILE    *f;
  long     n;
  uint8_t *buf;

  f = fopen(path, "rb");
  if (f == NULL)
    return NULL;
  buf = NULL;
  if (fseek(f, 0, SEEK_END) == 0 && (n = ftell(f)) >= 0 && fseek(f, 0, SEEK_SET) == 0 &&
      (buf = calloc((size_t)n + pad, 1)) != NULL && fread(buf, 1, (size_t)n, f) != (size_t)n)
  {
    free(buf);
    buf = NULL;
  }
  fclose(f);
  if (buf != NULL)
    *len = (uint32_t)n;
  return buf;
}

/* <notes>/<name>,c74 with the name in any case. */
static uint8_t *read_note(const char *notes, const char *name, uint32_t *len)
{
  char want[64];
  char path[1024];
  DIR *d;
  struct dirent *e;
  uint8_t *buf;
  size_t   i;

  snprintf(want, sizeof want, "%s,c74", name);
  d = opendir(notes);
  if (d == NULL)
    return NULL;
  buf = NULL;
  while (buf == NULL && (e = readdir(d)) != NULL)
  {
    for (i = 0; want[i] != '\0' && tolower((unsigned char)e->d_name[i]) == tolower((unsigned char)want[i]); i++)
      ;
    if (want[i] == '\0' && e->d_name[i] == '\0')
    {
      snprintf(path, sizeof path, "%s/%s", notes, e->d_name);
      buf = read_file(path, len, 0);
    }
  }
  closedir(d);
  return buf;
}

/* &A44: append sample s, named at song offset `at`, to the arena. */
static int install(const char *notes, int s, uint32_t at)
{
  char     name[16];
  uint32_t i;
  uint32_t dot;
  uint32_t n;
  uint32_t len;
  uint32_t size;
  uint8_t *buf;
  uint8_t *grown;

  dot = at;
  for (i = at; i < song_len && song[i] > 0x1F; i++)
    if (song[i] == '.')
      dot = i + 1;
  n = i - dot < sizeof name - 1 ? i - dot : sizeof name - 1;
  memcpy(name, song + dot, n);
  name[n] = '\0';
  buf = read_note(notes, name, &len);
  if (buf == NULL || len < 0x10)
  {
    fprintf(stderr, "%s/%s: not found\n", notes, name);
    free(buf);
    return -1;
  }
  size = ((len + 3) & ~3u) + 4;
  grown = realloc(arena, arena_len + size + PAD);
  if (grown == NULL)
  {
    free(buf);
    return -1;
  }
  arena = grown;
  memcpy(arena + arena_len, buf, len);
  memset(arena + arena_len + len, 0, size - len + PAD);
  free(buf);
  slot[s].off = arena_len;
  slot[s].len = len;
  arena_len += size;
  return 0;
}

/* &1184 and &1308 */
int music_load(const char *dir, int tune)
{
  char     path[1024];
  char     notes[1024];
  int      s;
  uint32_t at;

  music_stop();
  free(song);
  free(arena);
  song = NULL;
  arena = NULL;
  arena_len = 0;
  memset(voice, 0, sizeof voice);
  for (s = 0; s < SAMPLES; s++)
    slot[s].off = 0xFFFFFFFFu;
  if (tune < 0)     /* Intro.Intro: Intro.Start with Sounds$Dir Intro */
  {
    snprintf(path, sizeof path, "%s/Intro/Start,c75", dir);
    snprintf(notes, sizeof notes, "%s/Intro", dir);
  }
  else
  {
    snprintf(path, sizeof path, "%s/Music/Type%d,c75", dir, tune);
    snprintf(notes, sizeof notes, "%s/Notes", dir);
  }
  song = read_file(path, &song_len, 0);
  if (song == NULL || song_len < 0x88 || w32(song, 4) + 0x600 > song_len)
  {
    fprintf(stderr, "%s: not found or bad\n", path);
    free(song);
    song = NULL;
    return -1;
  }
  for (s = 0; s < SAMPLES; s++)
  {
    at = w32(song, 8 + 4 * (uint32_t)s);
    if (at != 0 && install(notes, s, at) != 0)
    {
      free(song);
      song = NULL;
      return -1;
    }
  }
  music_start();
  return 0;
}
