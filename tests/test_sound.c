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
  size_t i;

  snd_load("/nonexistent"); /* fills the pitch table, then fails on the files */
  for (i = 0; i < sizeof want / sizeof want[0]; i++)
    assert(increment(want[i][0]) == want[i][1] && snd_pitch((int32_t)want[i][0]) >> 16 == want[i][1]);
  snd_control(1, -15, 0x2000, 0);
  assert(chan[0].amp == 0x7F && chan[0].flags == 0x40 && (chan[0].pitch & 0xFFFF) == 203);
  snd_control(1, -1, 0x2000, 0);
  assert(chan[0].amp == 0x47);
  snd_control(1, 0, 0x2000, 0);
  assert(chan[0].amp == 0 && chan[0].flags == 0xC0);
  puts("sound ok");
  return 0;
}
