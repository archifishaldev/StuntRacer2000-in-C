/* test_sound.c -- tests of Sound_Control's pitch to increment */

/* Sound_Control's pitch to increment against values read from the RISC OS
 * 3.10 SoundChannels module running the same calls.
 */
#include <assert.h>
#include <stdio.h>
#include "../src/sound.c"

int main(void)
{
  static const uint32_t want[][2] =
  {
    { 0x4000, 813 }, { 0x2000, 203 }, { 0x1C00, 171 }, { 0x2200, 221 },
    { 0x1400, 120 }, { 0x800, 71 }, { 0x600, 65 },
  };
  struct sr *g;
  size_t     i;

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
