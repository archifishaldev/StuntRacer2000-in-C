/* music.c -- ExSound tune player and ExtensionMod >music.voice */

/* Music: ExSound 3.30 (Code/ExSound, module offsets in the comments), the
 * tune player and ExtensionMod >music.voice the front end uses for its music.
 *
 * A tune file (&C75) starts with a word of flags (bits 0-7 the >music.last >music.order
 * position, 8-15 the position to loop back to, bit 31 >music.fade over the >music.last six
 * positions), the >music.offset of the pattern area and 32 offsets of sample file
 * names ("<Sounds$Dir>.NAME", ending in a control character). The pattern
 * area holds two bytes for each >music.order position (>music.speed in ticks a >music.row, rows/4),
 * then at +&200 four rows of 256 pattern numbers (one for each channel), then
 * at +&600 the patterns: 32 rows of a word, &80 bytes each.
 *
 * A sample file (&C74) has four header words (loop length, end >music.offset or 0
 * for the whole file, envelope, pitch >music.offset) and then VIDC log bytes.
 */
#include "music.h"
#include <ctype.h>
#ifdef _MSC_VER
#include "win_dirent.h"
#else
#include <dirent.h>
#endif
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "sound.h"
#include "sr.h"

#define SAMPLES MUSIC_SAMPLES
#define PAD 0x400 /* zeros past the >music.last sample: a fill reads up to 4 steps past the end */

static uint32_t w32(const uint8_t *d, uint32_t i)
{
  return (uint32_t)d[i] | (uint32_t)d[i + 1] << 8 | (uint32_t)d[i + 2] << 16 | (uint32_t)d[i + 3] << 24;
}

static uint8_t song8(struct sr *g, uint32_t i)
{
  return i < g->music.song_len ? g->music.song[i] : 0;
}

/* &72C: start sample s on >music.voice v. */
static void note(struct sr *g,
                 int        v,
                 int        s,
                 int32_t    vol,
                 int32_t    pitch,
                 int32_t    dur)
{
  struct music_voice *p;
  uint32_t rec;
  uint32_t data;
  uint32_t end;

  p = &g->music.voice[v & 3];
  s &= 0x1F;
  if (g->music.slot[s].off & 0x80000000u)
    return;
  p->vol = vol;
  p->dur = (int32_t)((uint32_t)dur * 0x100 >> 8); /* [&51C] = &100 */
  rec = g->music.slot[s].off;
  data = rec + 0x10;
  p->ptr = data;
  end = w32(g->music.arena, rec + 4);
  p->end = end != 0 ? data + end : data + g->music.slot[s].len - 0x10;
  p->loop = w32(g->music.arena, rec);
  p->env = w32(g->music.arena, rec + 8);
  g->music.offset[v & 3] = (int32_t)w32(g->music.arena, rec + 12);
  p->step = snd_pitch(g, pitch + g->music.offset[v & 3]) >> 17; /* [&518] = 0 */
}

/* &800: a new pitch, >music.volume and duration for the sample >music.playing. */
static void repitch(struct sr *g,
                    int        v,
                    int32_t    vol,
                    int32_t    pitch,
                    int32_t    dur)
{
  struct music_voice *p;

  p = &g->music.voice[v & 3];
  p->vol = vol;
  p->step = snd_pitch(g, pitch + g->music.offset[v & 3]) >> 17;
  p->dur = (int32_t)((uint32_t)dur * 0x100 >> 8);
}

/* &988: release. */
static void rest(struct sr *g, int v)
{
  g->music.voice[v & 3].env &= ~0x80000000u;
}

/* &161C: play event ev on >music.voice v. */
static void event(struct sr *g, int v, uint32_t ev)
{
  int32_t pan;
  int32_t vol;
  int32_t pitch;
  int32_t dur;

  if (ev == 0)
  {
    rest(g, v);
    return;
  }
  pan = (int32_t)((ev & 0x1800) >> 11) << 5;
  if (ev & 0x2000)
    pan = -pan;
  snd_stereo(g, v + 1, pan);
  pitch = (int32_t)((ev & 0x1FFC000) >> 10);
  vol = (int32_t)((ev >> 25) & ~1u) - (int32_t)(g->music.fade >> 24);
  if (vol < 0)
    vol = 0;
  vol -= g->music.end_fall;
  if (vol < 0)
    vol = 0;
  dur = (int32_t)((ev & 0x1E0) >> 5);
  if (ev & 0x200)
    dur <<= 4;
  if (ev & 0x400)
    dur <<= 2;
  if (ev & 0x2000000)
    repitch(g, v, vol, pitch, dur);
  else
    note(g, v, (int)(ev & 0x1F), vol, pitch, dur);
}

/* &1288: back to the top. */
static void top(struct sr *g)
{
  g->music.area_a = w32(g->music.song, 4);
  g->music.area_b = g->music.area_a + 0x200;
  g->music.area_c = g->music.area_b + 0x400;
  g->music.order = 0;
  g->music.row = 0;
  g->music.last = w32(g->music.song, 0) & 0xFF;
  g->music.loop_to = w32(g->music.song, 0) >> 8 & 0xFF;
  g->music.fade_end = w32(g->music.song, 0) & 0x80000000u;
  g->music.speed = g->music.reload = song8(g, g->music.area_a);
  g->music.row_end = (uint32_t)song8(g, g->music.area_a + 1) << 2;
}

/* &13D8. The per-channel hang counters (&1764, set by ExS_MusicHang, SWI
 * &42CCC, for sound effects on the music channels) are left out: !RunImage
 * calls only ExS_MusicStart and ExS_MusicStop and the code calls no ExS_
 * SWI, so they stay 0.
 */
void music_tick(struct sr *g)
{
  int      c;
  int32_t  r7;
  uint32_t at;

  if (!g->music.playing || (g->music.fade & 0x80000000u))
    return;
  g->music.fade += g->music.fade << 16;
  if (--g->music.speed > 0)
    return;
  g->music.speed = g->music.reload;
  if (g->music.row >= g->music.row_end)
  {
    g->music.row = 0;
    g->music.order++;
  }
  if (g->music.order > g->music.last)
    g->music.order = g->music.loop_to;
  if (g->music.row == 0)
  {
    for (c = 0; c < 4; c++)
      g->music.chan_ptr[c] = g->music.area_c + ((uint32_t)song8(g, g->music.area_b + (uint32_t)c * 0x100 + g->music.order) << 7);
    g->music.speed = g->music.reload = song8(g, g->music.area_a + g->music.order * 2);
    g->music.row_end = (uint32_t)song8(g, g->music.area_a + g->music.order * 2 + 1) << 2;
  }
  r7 = g->music.fade_end ? 6 : -1;
  if ((int32_t)g->music.order < (int32_t)g->music.last - r7)
    g->music.end_fall = 0;
  else
    g->music.end_fall++;
  for (c = 0; c < 4; c++)
  {
    at = g->music.chan_ptr[c] + g->music.row;
    if (g->music.chan_ptr[c] != 0 && at + 4 <= g->music.song_len && w32(g->music.song, at) != 0xFFFFFFFFu)
      event(g, c, w32(g->music.song, at));
  }
  g->music.row += 4;
}

/* &558: ExtensionMod's fill. SoundChannels' log scale table ([&50C]) is
 * the identity at the full >music.volume (127) the game keeps, so the attenuation
 * is 127 - >music.volume, in steps of the log byte's bits 1-7.
 */
void music_fill(struct sr *g, int v, uint8_t *out, int n)
{
  struct music_voice *p;
  uint32_t env;
  uint32_t step;
  uint32_t ptr;
  int32_t  vol;
  int32_t  att;
  int      i;
  int      k;
  uint32_t at;
  int32_t  s;

  p = &g->music.voice[v & 3];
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
      s = (at < g->music.arena_len ? g->music.arena[at] : 0) - 2 * att;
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
static void silence(struct sr *g)
{
  int v;

  for (v = 0; v < 4; v++)
    note(g, v, 0, 0, 0, 0);
}

void music_stop(struct sr *g)
{
  if (!g->music.playing)
    return;
  silence(g);
  g->music.playing = 0;
}

void music_start(struct sr *g)
{
  if (g->music.song == NULL)
    return;
  g->music.fade = g->music.volume << 24;
  g->music.playing = 1;
  top(g);
}

int music_playing(struct sr *g)
{
  return g->music.playing;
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

/* &A44: append sample s, named at >music.song >music.offset `at`, to the >music.arena. */
static int install(struct sr *g, const char *notes, int s, uint32_t at)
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
  for (i = at; i < g->music.song_len && g->music.song[i] > 0x1F; i++)
    if (g->music.song[i] == '.')
      dot = i + 1;
  n = i - dot < sizeof name - 1 ? i - dot : sizeof name - 1;
  memcpy(name, g->music.song + dot, n);
  name[n] = '\0';
  buf = read_note(notes, name, &len);
  if (buf == NULL || len < 0x10)
  {
    fprintf(stderr, "%s/%s: not found\n", notes, name);
    free(buf);
    return -1;
  }
  size = ((len + 3) & ~3u) + 4;
  grown = realloc(g->music.arena, g->music.arena_len + size + PAD);
  if (grown == NULL)
  {
    free(buf);
    return -1;
  }
  g->music.arena = grown;
  memcpy(g->music.arena + g->music.arena_len, buf, len);
  memset(g->music.arena + g->music.arena_len + len, 0, size - len + PAD);
  free(buf);
  g->music.slot[s].off = g->music.arena_len;
  g->music.slot[s].len = len;
  g->music.arena_len += size;
  return 0;
}

/* &1184 and &1308 */
int music_load(struct sr *g, const char *dir, int tune)
{
  char     path[1024];
  char     notes[1024];
  int      s;
  uint32_t at;

  music_stop(g);
  free(g->music.song);
  free(g->music.arena);
  g->music.song = NULL;
  g->music.arena = NULL;
  g->music.arena_len = 0;
  memset(g->music.voice, 0, sizeof g->music.voice);
  for (s = 0; s < SAMPLES; s++)
    g->music.slot[s].off = 0xFFFFFFFFu;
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
  g->music.song = read_file(path, &g->music.song_len, 0);
  if (g->music.song == NULL || g->music.song_len < 0x88 || w32(g->music.song, 4) + 0x600 > g->music.song_len)
  {
    fprintf(stderr, "%s: not found or bad\n", path);
    free(g->music.song);
    g->music.song = NULL;
    return -1;
  }
  for (s = 0; s < SAMPLES; s++)
  {
    at = w32(g->music.song, 8 + 4 * (uint32_t)s);
    if (at != 0 && install(g, notes, s, at) != 0)
    {
      free(g->music.song);
      g->music.song = NULL;
      return -1;
    }
  }
  music_start(g);
  return 0;
}
