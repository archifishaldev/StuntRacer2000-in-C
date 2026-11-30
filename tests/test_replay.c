/* test_replay.c -- tests of the instant replay against the race it recorded */

/* The instant replay against the race it recorded: a race on track 1 of
 * league 1 with scripted controls, then its replay and the replay rewound
 * must put every car in the same place on every frame; so must the race
 * saved as a video and loaded back with its track. Needs the game files:
 * test_replay GAMEDIR.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../src/game.h"
#include "../src/load.h"
#include "../src/mem.h"
#include "../src/race.h"

#define FRAMES 1500
#define WORDS 8     /* the start of each car: view angles and position */

static void snap(struct sr *g, uint32_t *o)
{
  uint32_t car;
  int      k;
  int      i;

  for (k = 0; k < 6; k++)
  {
    car = (uint32_t)rd32(g, 0x6ECF0u + (uint32_t)k * 4);
    for (i = 0; i < WORDS; i++)
      o[k * WORDS + i] = (uint32_t)rd32(g, car + (uint32_t)i * 4);
  }
}

/* Replay frames from..n-1 of the recording `live`; returns the mismatches. */
static int compare(struct sr                  *g,
                   uint32_t (*live)[6 * WORDS],
                   int                         from,
                   int                         n)
{
  uint32_t now[6 * WORDS];
  int      f;
  int      bad;

  bad = 0;
  for (f = from; f < n; f++)
  {
    snap(g, now);
    bad += memcmp(now, live[f], sizeof now) != 0;
    race_loop(g);
  }
  return bad;
}

int main(int argc, char **argv)
{
  struct sr     *g;
  uint32_t     (*live)[6 * WORDS];
  struct driver  d;
  uint32_t seed;
  int      f;
  int      n;
  int      bad;
  char     path[1024];

  g = sr_new();
  live = malloc(FRAMES * sizeof *live);
  if (g == NULL || live == NULL)
    return 1;
  if (argc != 2 || load_race(g, argv[1], 1, 1, 1) != 0)
  {
    fprintf(stderr, "usage: test_replay GAMEDIR\n");
    return 1;
  }
  game_new(&d, "Test");
  d.grid = 3;
  game_setup(g, &d, GAME_RACE, 1, 1, 0);
  if (!race_start(g))
    return 1;
  while (rd32(g, 0x6FCC8) != 0 && rd32(g, 0x70410) >= 0)
    race_loop(g);   /* the start sign, before the recording */
  seed = 12345;
  for (f = 0; f < FRAMES; f++)
  {
    if (f % 25 == 0)
    {
      seed = seed * 1103515245 + 12345;
      g->race_input[0] = 4 | (seed >> 16 & 3) | (seed >> 20 & 8);
    }
    snap(g, live[f]);
    if (!race_loop(g))
      break;
  }
  n = f;
  g->key_state[0x70] = 1;    /* Escape ends the race */
  race_loop(g);
  g->key_state[0x70] = 0;
  g->race_input[0] = 0;

  game_replay(g);
  if (!race_start(g))
    return 1;
  bad = compare(g, live, 0, n);
  race_loop(g);
  race_loop(g);
  if (rd32(g, 0x75054) != 1)
    bad++;      /* paused at the end */
  race_rewind(g);
  wr32(g, 0x75054, 0);
  bad += compare(g, live, 1, n);

  snprintf(path, sizeof path, "%s/test_replay.video", getenv("TMPDIR") != NULL ? getenv("TMPDIR") : "/tmp");
  if (game_save_video(g, path) != 0 || game_load_video(g, argv[1], path) != 0 || race_start(g) || !race_resume(g))
  {
    printf("replay FAIL: video %s\n", path);
    return 1;
  }
  remove(path);
  bad += compare(g, live, 0, n);
  if (bad != 0)
  {
    printf("replay FAIL: %d frames differ\n", bad);
    return 1;
  }
  free(live);
  sr_free(g);
  printf("replay ok\n");
  return 0;
}
