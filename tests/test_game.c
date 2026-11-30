/* test_game.c -- tests of the season's rules */

/* The season's rules: qualifying, a race's prize and advance, the garage
 * and saving. The race results are poked into memory as a race leaves them.
 */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../src/game.h"
#include "../src/mem.h"

/* Car records for the 6 slots at &60000 with nothing used. */
static void cars(struct sr *g)
{
  uint32_t s;
  uint32_t car;

  for (s = 0; s < 6; s++)
  {
    car = 0x60000 + s * 0x200;
    wr32(g, 0x6ECF0 + s * 4, (int32_t)car);
    wr32(g, car + 164, 13107);
    wr32(g, car + 168, 78643);
    wr32(g, car + 172, 0);
    wr32(g, car + 140, 1024);
    wr32(g, car + 252, 0);
  }
}

int main(void)
{
  struct sr    *g;
  struct driver d;
  struct driver e;
  struct result r;
  int i;
  struct gear_run run;
  double      top;
  const char *path = "build/test_game.txt";
  FILE       *fp;
  int         c;
  char        t[16];

  g = sr_new();
  assert(g != NULL);
  game_new(&d, "ACE");
  assert(game_refuse(&d, GAME_RACE) != NULL);
  assert(game_refuse(&d, GAME_QUALIFY) == NULL);

  /* qualify third: no bonus, grid 2 */
  cars(g);
  for (i = 0; i < 6; i++)
    wr32(g, 0x7BCD8 + (uint32_t)i * 4, 400 + i * 10);
  wr32(g, 0x71094, 415);
  game_finish(g, &d, GAME_QUALIFY, 1, 1, &r);
  assert(r.n == 7 && r.place == 2 && r.award == 0 && r.lap[0] == 415);
  assert(d.qualified && d.grid == 2 && d.best == 415 && d.money == 2000);
  assert(d.grip == 79 && d.engine == 119 && d.nitro == 80); /* PROCSa */
  /* a slower lap later keeps the better grid */
  wr32(g, 0x71094, 455);
  game_finish(g, &d, GAME_QUALIFY, 1, 1, &r);
  assert(d.grid == 2 && d.best == 415 && d.qualifies == 2);
  /* pole while qualified: no bonus */
  wr32(g, 0x71094, 300);
  game_finish(g, &d, GAME_QUALIFY, 1, 1, &r);
  assert(d.grid == 0 && d.poles == 1 && d.money == 2000 && r.award == 0);
  /* no lap */
  wr32(g, 0x71094, 0);
  game_finish(g, &d, GAME_QUALIFY, 1, 1, &r);
  assert(r.incomplete && d.qualifies == 3);

  /* the race: second from the grid's first place */
  cars(g);
  wr32(g, 0x5A7BC, 1000);
  wr32(g, 0x5A7C0, 600);
  wr32(g, 0x5A7C4, 300);
  for (i = 0; i < 6; i++)
    wr32(g, 0x7BCF0 + (uint32_t)i * 4, 3000 + i * 10);
  wr32(g, 0x71094, 300);
  wr32(g, 0x6FC38, 3015);
  game_finish(g, &d, GAME_RACE, 1, 1, &r);
  assert(r.place == 1 && r.award == 600 && r.advance);
  assert(d.money == 2600 && d.places[1] == 1 && !d.qualified && d.track == 2);

  /* a fourth place keeps the qualification and the old best */
  d.qualified = 1;
  d.grid = 0;
  d.best = 777;
  wr32(g, 0x6FC38, 3035);
  game_finish(g, &d, GAME_RACE, 1, 2, &r);
  assert(r.place == 3 && r.award == 0 && d.qualified && d.best == 777 && d.track == 2);

  /* four wrecks suspend the session */
  for (i = 1; i < 5; i++)
    wr32(g, 0x60000 + (uint32_t)i * 0x200 + 252, 1);
  wr32(g, 0x6FC38, 3005);
  game_finish(g, &d, GAME_RACE, 1, 2, &r);
  assert(r.suspended && d.track == 2 && d.money == 2600);

  /* league 1 track 4 wins to league 2 */
  cars(g);
  for (i = 0; i < 6; i++)
    wr32(g, 0x7BCF0 + (uint32_t)i * 4, 3000 + i * 10);
  d.track = 4;
  wr32(g, 0x6FC38, 2000);
  game_finish(g, &d, GAME_RACE, 1, 4, &r);
  assert(r.place == 0 && d.league == 2 && d.track == 1 && d.money == 3600);

  /* PROCka's cheats: a name beginning with one, from k%() */
  game_new(&d, "ACE");
  assert(game_cheat(&d, "ACE") == 0 && !d.cheat && d.factor == 1);
  assert(game_cheat(&d, "SkiptraX") == 0);
  assert(game_cheat(&d, "XtraWongas") && d.money == 50000 && d.cheat);
  assert(game_cheat(&d, "SkiptraXB") && d.track == 2);
  assert(game_cheat(&d, "AardvarK") && d.qualified && d.best == 0 && d.grid < 6);
  assert(game_cheat(&d, "BettaCar") && d.factor == 2);

  /* the garage */
  game_new(&d, "ACE");
  assert(game_buy(&d, 0, 1) && d.grip == 82 && d.money == 1975);
  assert(game_buy(&d, 0, -1) && d.grip == 80 && d.money == 2000);
  assert(game_buy(&d, 2, 1) == 0);    /* nitro full */
  assert(game_buy(&d, 3, 1) && d.turbo == 1 && game_buy(&d, 3, 1) == 0);
  assert(game_buy(&d, 5, 1) == 0);    /* not qualified */
  d.engine = 299;
  assert(game_buy(&d, 1, 1) && d.engine == 300);
  assert(game_buy(&d, 0, 0) && d.grip == 200 && d.money == 50);  /* Shift: 60 steps */
  assert(game_buy(&d, 0, 0) == 0 && game_buy(&d, 2, 0) == 0);
  d.nitro = 95;
  assert(game_buy(&d, 2, 0) && d.nitro == 100 && d.money == 0);   /* single units at 10 */
  game_gear(&d, 1, -1);
  game_gear(&d, 1, -1);
  game_gear(&d, 1, -1);
  game_gear(&d, 1, -1);
  assert(d.gear[1] == 60);
  game_gear(&d, 0, 1);
  game_gear(&d, 0, 1);
  game_gear(&d, 0, 1);
  game_gear(&d, 0, 1);
  game_gear(&d, 0, 1);
  game_gear(&d, 0, 1);
  assert(d.gear[0] == 64 && d.gear[1] == 84 && d.gear[2] == 105);

  /* PROCVa: 50cr for gears at least as fast, kept in order */
  game_new(&e, "ACE");
  game_gear_run(e.gear, e.engine, 1, &run);
  top = run.top;
  assert(game_optimise(&e, 1, 1) && e.money == 1950);
  game_gear_run(e.gear, e.engine, 1, &run);
  assert(run.top >= top && run.flats < 3);
  for (i = 1; i < 4; i++)
    assert(e.gear[i] >= e.gear[i - 1] + 20 && e.gear[i] <= 220);
  e.money = 49;
  assert(game_optimise(&e, 2, 0) == 0 && e.money == 49);

  /* saving */
  d.places[2] = 3;
  assert(game_save(&d, path) == 0 && game_load(&e, path) == 0);
  assert(memcmp(&d, &e, sizeof d) == 0);
  remove(path);

  /* each series keeps its own season; the file holds both */
  d.league = 3;
  game_series(&d, 2);
  assert(d.series == 2 && d.league == 1 && d.track == 1);
  d.league = 2;
  assert(game_save(&d, path) == 0 && game_load(&e, path) == 0);
  assert(e.series == 1 && e.league == 3);
  game_series(&e, 2);
  assert(memcmp(&d, &e, sizeof d) == 0);

  /* the original's Drivers file, and its sum */
  d.qualified = 1;
  assert(game_save_original(&d, path) == 0 && game_load_original(&e, path) == 0);
  game_series(&e, 2);
  assert(memcmp(&d, &e, sizeof d) == 0);
  fp = fopen(path, "r+b");
  assert(fp != NULL && fseek(fp, -1, SEEK_END) == 0);
  c = fgetc(fp);
  assert(fseek(fp, -1, SEEK_END) == 0 && fputc(c ^ 1, fp) != EOF && fclose(fp) == 0);
  assert(game_load_original(&e, path) == -2);
  remove(path);

  /* PROCRa: 18/100 mile in 2 of 3 laps, the computer cars' least 300:
   * under 285 / 3 * 2 the time is lost; with no lap finished, nothing
   */
  game_new(&e, "ACE");
  cars(g);
  for (i = 0; i < 6; i++)
    wr32(g, 0x7BE1C + (uint32_t)i * 4, 300 + i * 100);
  wr8(g, 0x5A84C + 13, 3);
  wr32(g, 0x6FC30, 2);
  wr32(g, 0x708B8, 81731 * 50);
  wr32(g, 0x71094, 300);
  game_finish(g, &e, GAME_QUALIFY, 1, 1, &r);
  assert(r.penalty[0] && r.miles[0] == 18 && r.laps[0] == 2 && r.time[r.place] == 35999 && r.lap[0] == 35999);
  wr32(g, 0x6FC30, 0);
  wr32(g, 0x71094, 300);
  game_finish(g, &e, GAME_QUALIFY, 1, 1, &r);
  assert(!r.penalty[0]);

  /* two players qualify: 405 second and 415 fourth of 8 */
  game_new(&d, "ACE");
  game_new(&e, "BEE");
  cars(g);
  for (i = 0; i < 6; i++)
    wr32(g, 0x7BCD8 + (uint32_t)i * 4, 400 + i * 10);
  wr32(g, 0x6FC8C, GAME_QUALIFY);
  wr32(g, 0x71094, 415);
  wr32(g, 0x71098, 405);
  game_finish2(g, &d, &e, &r);
  assert(r.n == 8 && r.place == 3 && r.place2 == 1 && !r.penalty[1]);
  assert(d.qualified && d.grid == 3 && e.qualified && e.grid == 1 && e.best == 405 && e.qualifies == 1);

  /* PROCAa: both on grid 2, so 405 takes 1 and 415 3 */
  d.grid = 2;
  d.best = 415;
  e.grid = 2;
  assert(game_adjust(g, &d, &e, &r) && d.grid == 3 && e.grid == 1 && r.n == 8 && r.place == 3);
  assert(game_adjust(g, &d, &e, &r) == 0);

  /* two players race: from 3 first, from 1 fourth */
  cars(g);
  for (i = 0; i < 6; i++)
    wr32(g, 0x7BCF0 + (uint32_t)i * 4, 3000 + i * 10);
  wr32(g, 0x6FC8C, GAME_RACE);
  wr32(g, 0x6FC38, 2990);
  wr32(g, 0x6FC3C, 3035);
  game_finish2(g, &d, &e, &r);
  assert(r.place == 0 && r.place2 == 3 && r.advance && !r.advance2 && r.award == 1000);
  assert(d.money == 3000 && d.track == 2 && !d.qualified && e.qualified && e.track == 1 && e.races == 1);

  game_time(t, 754);
  assert(strcmp(t, "01:15.4") == 0);
  game_time(t, 35998);
  assert(strcmp(t, "-:--.-") == 0);
  puts("game ok");
  return 0;
}
