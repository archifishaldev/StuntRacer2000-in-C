/* test_sound.c -- tests of Sound_Control's pitch to increment */

/* Sound_Control's pitch to increment against values read from the RISC OS
 * 3.10 SoundChannels module running the same calls.
 */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../src/sound.c"

/* A volume update before fill() must preserve gate-on, but not override
 * a pending gate-off.
 */
static void volume_updates_preserve_pending_voice_state(void)
{
  static int8_t samples[1024];
  struct sr   *g;
  int32_t acc[SND_BUFFER * 2];
  int     i;

  g = sr_new();
  assert(g != NULL);
  g->snd.nvoices = 1;
  memcpy(g->snd.voices[0].name, "Fuzz", sizeof "Fuzz");
  g->snd.voices[0].data = samples;
  g->snd.voices[0].own_pitch = 1;
  g->snd.voices[0].nseg = 1;
  g->snd.voices[0].seg[0].start = 0;
  g->snd.voices[0].seg[0].end = sizeof samples;
  g->snd.voices[0].seg[0].count = 1;
  g->snd.voices[0].seg[0].pitch = 0x100;
  g->snd.chan[0].voice = -1;
  for (i = 0; i < (int)sizeof samples; i++)
    samples[i] = 100;

  snd_attach(g, 1, "Fuzz");
  snd_voices(g, 1);
  snd_control(g, 1, 0x100 | (2 * 105 - 127), 0x8000, -1);
  snd_control(g, 1, 0x180 | (2 * 105 - 127), 0x8000, -1);
  assert(g->snd.chan[0].flags & 0x40);
  memset(acc, 0, sizeof acc);
  fill(g, &g->snd.chan[0], acc);
  assert(g->snd.chan[0].active && acc[0] != 0);

  snd_control(g, 1, 0, 0x100, 0);
  memset(acc, 0, sizeof acc);
  fill(g, &g->snd.chan[0], acc);
  assert(!g->snd.chan[0].active);
  snd_control(g, 1, 0, 0x100, 0);
  snd_control(g, 1, 0x180 | (2 * 105 - 127), 0x100, -1);
  assert((g->snd.chan[0].flags & 0x40) == 0);
  memset(acc, 0, sizeof acc);
  fill(g, &g->snd.chan[0], acc);
  assert(!g->snd.chan[0].active);
  sr_free(g);
}

int main(void)
{
  static const uint32_t want[][2] =
  {
    { 0x4000, 813 }, { 0x2000, 203 }, { 0x1C00, 171 }, { 0x2200, 221 },
    { 0x1400, 120 }, { 0x800, 71 }, { 0x600, 65 },
  };
  struct sr *g;
  size_t     i;

  volume_updates_preserve_pending_voice_state();
  g = sr_new();
  assert(g != NULL);
  snd_load(g, "/nonexistent"); /* fills the pitch table, then fails on the files */
  for (i = 0; i < sizeof want / sizeof want[0]; i++)
    assert(increment(g, want[i][0]) == want[i][1] && snd_pitch(g, (int32_t)want[i][0]) >> 16 == want[i][1]);
  snd_control(g, 1, -15, 0x2000, 0);
  assert(g->snd.chan[0].amp == 0x7F && g->snd.chan[0].flags == 0x40 && (g->snd.chan[0].pitch & 0xFFFF) == 203);
  snd_control(g, 1, -1, 0x2000, 0);
  assert(g->snd.chan[0].amp == 0x47);
  snd_control(g, 1, 0, 0x2000, 0);
  assert(g->snd.chan[0].amp == 0 && g->snd.chan[0].flags == 0xC0);
  sr_free(g);
  puts("sound ok");
  return 0;
}
