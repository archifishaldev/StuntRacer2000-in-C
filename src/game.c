/* game.c -- the single-player season */

/* The single-player season (runimage lines 3820-4800, 4910-5950, 6680-6890,
 * 10110-10590, 11260-11750, 12750, 14730 and 15090). The memory addresses
 * are the front end's b%() variables: see docs/code.md.
 */
#include "game.h"
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <string.h>
#include "fixmath.h"
#include "load.h"
#include "mem.h"

#define PRIZE 0x5A7BCu    /* Ka%: the prize money for places 1-3 */
#define NO_TIME 35998


/* A name kept with the recording ($qd%, $rd%): 15 characters and CR. */
static void put_name(struct sr *g, uint32_t at, const char *name)
{
  size_t   n;
  uint32_t s;

  n = strlen(name);
  for (s = 0; s < 16; s++)
    wr8(g, at + s, s < n ? (uint8_t)name[s] : s == n ? '\r' : 0);
}

static void get_name(struct sr *g, char *out, uint32_t at)
{
  uint32_t s;

  for (s = 0; s < 15 && rd8(g, at + s) >= ' '; s++)
    out[s] = (char)rd8(g, at + s);
  out[s] = '\0';
}

void game_new(struct driver *d, const char *name)
{
  memset(d, 0, sizeof *d);
  snprintf(d->name, sizeof d->name, "%s", name);
  snprintf(d->file, sizeof d->file, "Default");   /* line 9930 */
  d->money = 2000;
  d->grip = 80;
  d->engine = 120;
  d->nitro = 100;
  d->gear[0] = 40;
  d->gear[1] = 75;
  d->gear[2] = 105;
  d->gear[3] = 130;
  d->series = 1;
  d->league = 1;
  d->track = 1;
  d->other[0] = 1;
  d->other[1] = 1;
  d->factor = 1;
  d->mouse = 1;
}

/* Keep a loaded driver's control method in range. */
static void controls(struct driver *d)
{
  if (d->control < 0 || d->control > 2)
    d->control = 0;
  if (d->mouse < 1 || d->mouse > 3)
    d->mouse = 1;
}

void game_series(struct driver *d, int32_t s)
{
  int32_t *f[5];
  int32_t t;
  int i;

  if (d->series == s)
    return;
  f[0] = &d->league;
  f[1] = &d->track;
  f[2] = &d->grid;
  f[3] = &d->qualified;
  f[4] = &d->best;
  for (i = 0; i < 5; i++)
  {
    t = *f[i];
    *f[i] = d->other[i];
    d->other[i] = t;
  }
  d->series = s;
}

const char *game_entrant(struct sr           *g,
                         const struct driver *d,
                         int                  league,
                         int                  track,
                         int                  slot,
                         int                  player)
{
  return slot == player ? d->name : game_ai_name(g, league, track, slot);
}

void game_stats(struct sr           *g,
                const struct driver *d,
                int                  slot,
                int                  player,
                int32_t              out[STATS])
{
  uint32_t at;
  int      gi;

  at = (uint32_t)slot * 4;
  if (slot == player)
  {
    out[0] = d->engine;
    out[1] = d->grip;
    out[2] = d->nitro;
    out[3] = d->turbo;
    for (gi = 0; gi < 4; gi++)
      out[4 + gi] = d->gear[gi];
  }
  else      /* line 13700: the car tables PROCq wrote */
  {
    out[0] = (int32_t)(rd32(g, 0x6FB6C + at) / 65536.0 * 100);
    out[1] = (int32_t)(rd32(g, 0x6FB54 + at) / 16384.0 * 100);
    out[2] = (int32_t)(100 - rd32(g, 0x6FB9C + at) / 5120.0 * 100);
    out[3] = rd32(g, 0x6FB84 + at) == 64;
    for (gi = 0; gi < 4; gi++) /* oh% to rh%, / 628.7 */
      out[4 + gi] = (int32_t)(rd32(g, 0x6FBB4 + (uint32_t)gi * 24 + at) / 628.7);
  }
}

int game_rating(struct sr           *g,
                const struct driver *d,
                int                  league,
                int                  track,
                int                  slot,
                int                  player)
{
  int32_t s[STATS];
  double  r;

  game_stats(g, d, slot, player, s);
  r = s[0] + s[1] + s[2] + s[3] * 100;
  r += (5 - slot) * 20;
  r += ((league - 1) * 4 + track) * 13.888888;
  if (r > 1000)
    r = 1000;
  return (int)floor(r);
}

const char *game_rating_name(int rating)
{
  static const char *const name[] = { "Terrible", "Poor", "Dicey", "Mediocre", "Average", "Capable", "Good",
                                      "V.Good", "Excellent", "Professional", "Stunt Racer"
                                    };

  return rating >= 0 && rating / 100 <= 10 ? name[rating / 100] : "Cheat";
}

const char *game_ai_name(struct sr *g, int league, int track, int slot)
{
  const uint8_t *p;
  int            i;

  g->name[0] = '\0';
  if ((league - 1) * 4 + track < 1 || (league - 1) * 4 + track > 17)
    return g->name;
  p = g->names + slot * 16 + (track - 1) * 96 + (league - 1) * 384;
  for (i = 0; i < 15 && p[i] != '\r' && p[i] >= ' '; i++)
    g->name[i] = (char)p[i];
  g->name[i] = '\0';
  return g->name;
}

const char *game_refuse(const struct driver *d, int kind)
{
  if (kind != GAME_PRACTICE && d->league == 5 && d->track > 1)
    return "  Season is complete";
  if (kind == GAME_RACE && !d->qualified)
    return "    Racer not qualified for grid";
  return NULL;
}

/* PROC_a (line 6720): the player's car from the driver, m = a%(24). */
static void car_params(struct sr *g, const struct driver *d, uint32_t slot)
{
  uint32_t at;
  int gi;

  at = slot * 4;
  wr32(g, 0x6FB54 + at, (int32_t)((d->grip / 100.0) * 16384 * d->factor));
  wr32(g, 0x6FB6C + at, (int32_t)((d->engine / 100.0) * 65536 * d->factor));
  wr32(g, 0x6FB84 + at, d->turbo * 64);
  wr32(g, 0x6FB9C + at, (int32_t)(((100 - d->nitro) / 100.0) * 5120));
  for (gi = 0; gi < 4; gi++)
    wr32(g, 0x6FBB4 + (uint32_t)gi * 24 + at, (int32_t)(d->gear[gi] * 628.7 * d->factor));
}

/* PROCGa (line 15090): the next track, after the fourth the next league
 * (and PROCgb, the final's picture, is M8)
 */
static void advance(struct driver *d)
{
  if (++d->track == 5)
  {
    d->track = 1;
    d->league++;
    if (d->league == 5)
      d->money += 10000;  /* PROCgb (line 12560): the final reached */
  }
}

/* k%() (line 14420): each letter less 65. The loop at line 2670 checks 8
 * letters of the first and last and 9 of the others, so SkiptraX's ninth is
 * BettaCar's first.
 */
int game_cheat(struct driver *d, const char *name)
{
  int hit;

  hit = 0;
  if (strncmp(name, "XtraWonga", 9) == 0)   /* _c% */
  {
    d->money = 49997 + 3;
    hit = 1;
  }
  if (strncmp(name, "SkiptraXB", 9) == 0)   /* `c% */
  {
    advance(d);
    hit = 1;
  }
  if (strncmp(name, "AardvarK", 8) == 0)    /* Zc% */
  {
    d->best = 0;
    d->qualified = 1;
    d->grid = rand() % 6;
    hit = 1;
  }
  if (strncmp(name, "BettaCar", 8) == 0)    /* ad% */
  {
    d->factor++;
    hit = 1;
  }
  if (hit)
    d->cheat = 1;
  return hit;
}

int game_setup(struct sr           *g,
               const struct driver *d,
               int                  kind,
               int                  league,
               int                  track,
               int                  others)
{
  int      slot;
  int      ai;
  uint32_t s;

  /* the practice slot is the one load_race's fixed settings used;
   * qualifying starts from the first; a race from the grid place
   */
  slot = kind == GAME_RACE ? d->grid : kind == GAME_QUALIFY || kind == GAME_KILLER ? 0 : 4;
  ai = kind == GAME_RACE || (kind == GAME_PRACTICE && others);

  /* PROCq */
  wr32(g, 0x6F734, d->scanner);    /* !sk% */
  wr32(g, 0x6FB0C, slot);      /* !md% */
  wr32(g, 0x6FC14, slot);      /* !Gd% */
  wr32(g, 0x7BE14, kind == GAME_RACE ? d->sabotage : 0); /* !Gk% */
  wr32(g, 0x7BDE0, slot);      /* !jd% */
  wr32(g, 0x7BDDC, slot);      /* !ld% */
  wr32(g, 0x7BCD4, kind);      /* !pd% */
  put_name(g, 0x7BDF4, d->name);   /* $qd% */
  wr32(g, 0x7BD08, track);     /* !gd% */
  wr32(g, 0x7BD0C, league);      /* !fd% */
  wr32(g, 0x7BD10, d->series);   /* !ed%, the series */
  wr32(g, 0x7BDE8, 1);     /* !hd% */
  wr32(g, 0x7BDEC, 1);     /* !id% */
  wr32(g, 0x715D4, kind);      /* !Ik% */
  wr32(g, 0x6FC8C, kind);      /* !Lk% */

  /* PROC`a: which cars follow their recordings, then the copy kept
   * with the recording, where the player's car is on
   */
  for (s = 0; s < 6; s++)
  {
    wr32(g, 0x75024 + s * 4, ai && s != (uint32_t)slot);
    wr8(g, 0x7BCCC + s, ai || s == (uint32_t)slot);
  }
  car_params(g, d, (uint32_t)slot);

  /* PROCA and FNe: the drivers' names; !xk% the computer cars */
  for (s = 0; s < 6; s++)
    load_name(g, 0x70B88 + s * 16, s == (uint32_t)slot ? d->name : game_ai_name(g, league, track, (int)s + 1));
  wr32(g, 0x70BE8, ai);
  return slot;
}

void game_replay(struct sr *g)
{
  uint32_t s;

  /* PROCQ(FALSE): PROCq with _% = -1 (the players stay) and state 3 */
  wr32(g, 0x6F734, 0);     /* !sk%: no scanners */
  wr32(g, 0x6F738, 0);
  wr32(g, 0x7046C, 0);     /* !wk% */
  wr32(g, 0x70BE8, 0);     /* !xk%: no race positions */
  wr32(g, 0x75060, 0);     /* !Ak% = FNJ(0) */
  wr32(g, 0x75064, 0);     /* !Bk% */
  wr32(g, 0x75040, 0);     /* !Ck%: the recordings drive every car */
  wr32(g, 0x6FB4C, 0);     /* !Kk% */
  wr32(g, 0x715D4, 3);     /* !Ik% */
  wr32(g, 0x6FC8C, 3);     /* !Lk% */
  for (s = 0; s < 6; s++)     /* PROC`a from dh%: every car follows its recording */
    wr32(g, 0x75024 + s * 4, rd8(g, 0x7BCCC + s));
}

/* PROCq with the recording's players (!hd%, !jd%, !kd%) and its view
 * (!ld%), as PROCNa and PROCQ(TRUE) call it
 */
static void video(struct sr *g, int32_t state, int32_t look)
{
  int32_t  players;
  uint32_t s;

  players = rd32(g, 0x7BDE8);
  wr32(g, 0x6F734, 0);     /* !sk% */
  wr32(g, 0x6F738, 0);
  wr32(g, 0x7046C, 0);     /* !wk% */
  wr32(g, 0x70BE8, 0);     /* !xk% */
  wr32(g, 0x75060, 0);     /* !Ak% */
  wr32(g, 0x75064, 0);     /* !Bk% */
  wr32(g, 0x75040, 0);     /* !Ck% */
  wr32(g, 0x7503C, players);     /* !Dk% */
  wr32(g, 0x701A4, players);     /* !Ek% */
  wr32(g, 0x6FB0C, rd32(g, 0x7BDE0));   /* !md% */
  wr32(g, 0x6FB10, players == 2 ? rd32(g, 0x7BDE4) : 0xFF); /* !nd% */
  wr32(g, 0x6FB50, players == 2);    /* !Fk% */
  wr32(g, 0x6FC14, rd32(g, 0x7BDDC));   /* !Gd% */
  wr32(g, 0x6FB4C, 0);     /* !Kk% */
  wr32(g, 0x715D4, state);     /* !Ik% */
  wr32(g, 0x6FC8C, look);      /* !Lk% */
  for (s = 0; s < 6; s++)     /* PROC`a from dh% */
    wr32(g, 0x75024 + s * 4, rd8(g, 0x7BCCC + s));
}

void game_attract(struct sr *g)
{
  /* PROCmb: PROCq as for the instant replay but state 11, the view on
   * player 1 unless two shared the screen
   */
  game_replay(g);
  wr32(g, 0x6FC8C, 11);      /* !Lk% */
  if (rd32(g, 0x7BDE8) == 1)
    wr32(g, 0x6FC14, rd32(g, 0x7BDE0)); /* !Gd% = !jd% */
}

void game_demo(struct sr *g)
{
  uint32_t s;
  char     name[16];

  /* PROCNa: state 5, no car a player's, a random view and the drivers
   * named "Demo Driver n"
   */
  video(g, 5, 3);
  wr32(g, 0x6ED0C, 1);     /* !Fd% */
  wr32(g, 0x6FC14, rand() % 6);    /* !Gd% = RND(6) - 1 */
  for (s = 0; s < 6; s++)     /* PROCA(..., -2) */
  {
    snprintf(name, sizeof name, "Demo Driver %u", (unsigned)s + 1);
    load_name(g, 0x70B88 + s * 16, name);
  }
}

int game_save_video(struct sr *g, const char *path)
{
  FILE    *f;
  uint32_t a;
  int      bad;

  /* PROCma: SAVE ih% to uh% */
  f = fopen(path, "wb");
  if (f == NULL)
    return -1;
  bad = 0;
  for (a = VIDEO_AT; a < VIDEO_AT + VIDEO_SIZE; a++)
    bad |= fputc(rd8(g, a), f) == EOF;
  return fclose(f) != 0 || bad ? -1 : 0;
}

int game_load_video(struct sr *g, const char *dir, const char *path)
{
  uint8_t *buf;
  FILE    *f;
  size_t   n;
  int32_t  series;
  int32_t  league;
  int32_t  track;
  int      bad;
  uint32_t s;
  int32_t  players;
  char     name[16];

  /* FNj(TRUE): LOAD to ih% */
  buf = calloc(VIDEO_SIZE, 1);
  if (buf == NULL)
    return -1;
  f = fopen(path, "rb");
  n = f != NULL ? fread(buf, 1, VIDEO_SIZE, f) : 0;
  if (f != NULL)
    fclose(f);
  series = (int32_t)(buf[0x7BD10 - VIDEO_AT] | buf[0x7BD11 - VIDEO_AT] << 8);
  league = (int32_t)(buf[0x7BD0C - VIDEO_AT] | buf[0x7BD0D - VIDEO_AT] << 8);
  track = (int32_t)(buf[0x7BD08 - VIDEO_AT] | buf[0x7BD09 - VIDEO_AT] << 8);
  /* FNi: the track (it loads the track's own recording first) */
  bad = n != VIDEO_SIZE ? -1 : load_race(g, dir, series, league, track);
  for (s = 0; !bad && s < VIDEO_SIZE; s++)
    wr8(g, VIDEO_AT + s, buf[s]);
  free(buf);
  if (bad)
    return bad;
  players = rd32(g, 0x7BDE8);
  if (players < 1 || players > 2 || (uint32_t)rd32(g, 0x7BDE0) > 5 || (uint32_t)rd32(g, 0x7BDDC) > 6 ||
      (players == 2 && (uint32_t)rd32(g, 0x7BDE4) > 5))
    return -1;
  load_cars(g);        /* PROCIa */
  /* PROCq with state 4, then PROCA(..., -1): the players' names kept
   * with the recording, the computer cars' the league's
   */
  video(g, 4, 4);
  for (s = 0; s < 6; s++)
  {
    if (s == (uint32_t)rd32(g, 0x7BDE0))
      get_name(g, name, 0x7BDF4);
    else if (players == 2 && s == (uint32_t)rd32(g, 0x7BDE4))
      get_name(g, name, 0x7BE04);
    else
      snprintf(name, sizeof name, "%s", game_ai_name(g, league, track, (int)s + 1));
    load_name(g, 0x70B88 + s * 16, name);
  }
  return 0;
}

/* PROCq with _% = 2 (not the tag game): both players' slots, the split
 * view (!Gd% = 6, !Fk% = 1) and both inputs (!Dk% = !Ek% = 2). PROCEa
 * first sets both players' lives (!Rd%, !Sd%).
 */
void game_setup2(struct sr           *g,
                 const struct driver *d1,
                 const struct driver *d2,
                 int                  kind,
                 int                  league,
                 int                  track,
                 int                  others,
                 int32_t              lives)
{
  int slot;

  slot = game_setup(g, d1, kind, league, track, others && kind != GAME_KILLER) + 1;
  if (kind == GAME_RACE)  /* PROCDa: a%(2, 50 + d%), and PROCq's !Gk% */
  {
    slot = d2->grid;
    wr32(g, 0x7BE14, d1->sabotage + d2->sabotage);
  }
  wr32(g, 0x701B0, lives);     /* !Rd% */
  wr32(g, 0x701B4, lives);     /* !Sd% */
  wr32(g, 0x6F738, d2->scanner);   /* sk%!4 */
  wr32(g, 0x6FB10, slot);      /* !nd% */
  wr32(g, 0x7BDE4, slot);      /* !kd% */
  wr32(g, 0x6FC14, 6);     /* !Gd% */
  wr32(g, 0x7BDDC, 6);     /* !ld% */
  wr32(g, 0x6FB50, 1);     /* !Fk% */
  wr32(g, 0x701A4, 2);     /* !Ek% */
  wr32(g, 0x7503C, 2);     /* !Dk% */
  wr32(g, 0x7BDE8, 2);     /* !hd% */
  wr32(g, 0x75024 + (uint32_t)slot * 4, 0);
  wr8(g, 0x7BCCC + (uint32_t)slot, 1);
  car_params(g, d2, (uint32_t)slot);
  load_name(g, 0x70B88 + (uint32_t)slot * 16, d2->name);
  put_name(g, 0x7BE04, d2->name);    /* $rd% */
}

void game_season(const struct driver *d, int32_t s, int32_t out[5])
{
  struct driver t;

  t = *d;
  game_series(&t, s);
  out[0] = t.league;
  out[1] = t.track;
  out[2] = t.grid;
  out[3] = t.qualified;
  out[4] = t.best;
}

/* PROCS: the session's driving time ([&75058], !(!Jf%)), the distance the
 * player drove (!Lf% = &708B8, !Mf% = &708BC), its average speed and a
 * wrecked car, into the season and for PROCT into r. Distance units per
 * frame times 130 / 81731 is mph.
 */
static void stats(struct sr     *g,
                  struct driver *d,
                  int            player,
                  int            crashed,
                  struct result *r)
{
  int32_t frames;
  int32_t dist;
  int32_t k;
  double y;

  frames = rd32(g, 0x75058);
  dist = rd32(g, 0x708B8 + (uint32_t)player * 4);
  d->time += frames;
  if (crashed)
    d->crashes++;
  r->laps[player] = rd32(g, 0x6FC30 + (uint32_t)player * 4);
  r->lap[player] = rd32(g, 0x71094 + (uint32_t)player * 4);
  if (frames <= 0)
    return; /* BASIC would stop with Division by zero */
  k = (int32_t)(130.0 * dist / 81731);
  r->miles[player] = (int32_t)(100.0 * k / 36000);
  d->distance = (int32_t)(d->distance + 100.0 * k / 36000);
  y = 130.0 * ((double)dist / frames) / 81731;
  r->speed[player] = (int32_t)(y * 100);
  if (y * 100 > d->speed)
    d->speed = (int32_t)(y * 100);
}

/* FN`'s sort: ascending by time, stable as the original's exchange sort. */
static void sort(int n, int *id, int32_t *t)
{
  int     i;
  int     j;
  int     ki;
  int32_t kt;

  for (i = 1; i < n; i++)
  {
    ki = id[i];
    kt = t[i];
    for (j = i; j > 0 && t[j - 1] > kt; j--)
    {
      id[j] = id[j - 1];
      t[j] = t[j - 1];
    }
    id[j] = ki;
    t[j] = kt;
  }
}

/* PROCSa: what is left of the car (the nitro and turbo used) */
static void car_back(struct sr *g, struct driver *d, uint32_t slot)
{
  uint32_t car;

  car = (uint32_t)rd32(g, 0x6ECF0 + slot * 4);
  d->grip = (int32_t)((rd32(g, car + 164) / 16384.0) * 100);
  d->engine = (int32_t)((rd32(g, car + 168) / 65536.0) * 100);
  d->turbo = rd32(g, car + 172) == 64;
  d->nitro = (int32_t)(100 - (rd32(g, car + 140) / 5120.0) * 100);
  d->sabotage = 0;
  if (d->grip > 200)
    d->grip = 200;
  if (d->engine > 300)
    d->engine = 300;
  if (d->nitro > 100)
    d->nitro = 100;
}

/* PROC`'s rest for the player in `slot` (!md% or !nd%): the pole, the
 * bonus, PROCSa and the grid place, the old one kept when it was better
 */
static void qualified(struct sr     *g,
                      struct driver *d,
                      int            place,
                      uint32_t       slot,
                      int32_t       *award)
{
  int32_t old_best;
  int32_t old_grid;
  int32_t old_qualified;

  old_best = d->best;
  old_grid = d->grid;
  old_qualified = d->qualified;
  d->best = rd32(g, 0x71094 + slot * 4);  /* ee%, ee%!4 */
  if (place == 0)
    d->poles++;
  if (place == 0 && !d->qualified)
  {
    d->money += 500;
    *award = 500;
  }
  if (d->qualified ? place < old_grid : place < 6)
    car_back(g, d, slot);
  d->qualified = place <= 5;
  d->grid = place;
  if (old_qualified && (!d->qualified || old_grid < d->grid))
  {
    d->best = old_best;
    d->grid = old_grid;
    d->qualified = old_qualified;
  }
}

/* FN` (Jl% TRUE): the recorded drivers' laps (!de%) and the players', t,
 * with the players' places in r->place and r->place2
 */
static void table(struct sr           *g,
                  struct driver *const d[],
                  const int32_t        t[],
                  int                  players,
                  int                  league,
                  int                  track,
                  struct result       *r)
{
  int id[8];
  int place[2];
  int taken[2];
  int i;
  int k;
  int j;

  r->n = 6 + players;
  for (i = 0; i < r->n; i++)
  {
    id[i] = i;
    r->time[i] = i < 6 ? rd32(g, 0x7BCD8 + (uint32_t)i * 4) : t[i - 6];
  }
  sort(r->n, id, r->time);
  /* the grid places keep their drivers' names: those pushed out take the
   * names of the places the players took
   */
  for (i = 0, k = 0, j = 0; i < r->n; i++)
    if (id[i] >= 6)
    {
      place[id[i] - 6] = i;
      taken[k++] = i;
      snprintf(r->name[i], sizeof r->name[i], "%s", d[id[i] - 6]->name);
    }
    else
    {
      snprintf(r->name[i], sizeof r->name[i], "%s", game_ai_name(g, league, track, (i < 6 ? i : taken[j++]) + 1));
    }
  r->place = place[0];
  if (players == 2)
    r->place2 = place[1];
}

/* The qualifying table of the players' laps, ee% and ee%!4, and their grids */
static void qualify(struct sr           *g,
                    struct driver *const d[],
                    int                  players,
                    int                  league,
                    int                  track,
                    struct result       *r)
{
  int32_t t[2];
  int     k;

  for (k = 0; k < players; k++)
    t[k] = rd32(g, 0x71094 + (uint32_t)k * 4);
  table(g, d, t, players, league, track, r);
  for (k = 0; k < players; k++)
    qualified(g, d[k], k == 0 ? r->place : r->place2, (uint32_t)k, k == 0 ? &r->award : &r->award2);
}

/* FN` (Jl% FALSE) and PROCDa (lines 4470-4880): the race times (!ge%)
 * with the players' (he%, he%!4) at their grid places, then each player's
 * prize and advance
 */
static void race(struct sr           *g,
                 struct driver *const d[],
                 int                  players,
                 int                  league,
                 int                  track,
                 struct result       *r)
{
  int32_t  old_best[2];
  int      k;
  int      wrecked;
  uint32_t s;
  int      id[6];
  int      place[2];
  int      who;

  for (k = 0; k < players; k++)
  {
    old_best[k] = d[k]->best;
    d[k]->best = rd32(g, 0x6FC38 + (uint32_t)k * 4);
  }
  /* a wrecked car has no time; more than three suspend the session */
  wrecked = 0;
  for (s = 0; s < 6; s++)
    if (rd32(g, (uint32_t)rd32(g, 0x6ECF0 + s * 4) + 252) != 0)
    {
      wr32(g, 0x7BCF0 + s * 4, NO_TIME);
      wrecked++;
    }
  for (s = 0; s < 6; s++)
  {
    id[s] = (int)s;
    r->time[s] = rd32(g, 0x7BCF0 + s * 4);
  }
  for (k = 0; k < players; k++)
    r->time[d[k]->grid] = d[k]->best;
  r->n = 6;
  sort(6, id, r->time);
  for (s = 0; s < 6; s++)
  {
    for (who = players - 1; who >= 0 && d[who]->grid != id[s]; who--)
      ;
    if (who >= 0)
      place[who] = (int)s;
    snprintf(r->name[s], sizeof r->name[s], "%s", who >= 0 ? d[who]->name : game_ai_name(g, league, track, id[s] + 1));
    r->wrecked[s] = rd32(g, (uint32_t)rd32(g, 0x6ECF0 + (uint32_t)id[s] * 4) + 252) != 0;
  }
  r->place = place[0];
  if (players == 2)
    r->place2 = place[1];
  r->suspended = wrecked > 3;
  for (k = 0; k < players; k++)
    if (place[k] < 3)
      d[k]->places[place[k]]++;
  if (r->suspended)
    return;
  for (k = 0; k < players; k++)
  {
    if (place[k] >= 3)
    {
      d[k]->best = old_best[k];
      continue;
    }
    car_back(g, d[k], (uint32_t)d[k]->grid);
    *(k == 0 ? &r->award : &r->award2) = rd32(g, PRIZE + (uint32_t)place[k] * 4);
    d[k]->money += rd32(g, PRIZE + (uint32_t)place[k] * 4);
    d[k]->qualified = 0;
    *(k == 0 ? &r->advance : &r->advance2) = 1;
    advance(d[k]);
  }
}

/* PROCRa (line 10980), each player: the distance driven (yl%, zl%) under
 * the minimum loses the session's times. The minimum is 95% of the
 * shortest distance (fe%, &7BE1C) the computer cars drove, f; in
 * qualifying the laps finished (!ze%, ze%!4 at &6FC30) times f a lap
 * (?Qa% laps), in a race f once all the laps are finished.
 */
static void penalty(struct sr *g, int kind, int player, struct result *r)
{
  int32_t  least;
  int      laps;
  uint32_t at;
  int32_t  need;
  int32_t  k;
  int      i;

  for (i = 0, least = 0; i < 6; i++)
    if (i == 0 || rd32(g, 0x7BE1C + (uint32_t)i * 4) < least)
      least = rd32(g, 0x7BE1C + (uint32_t)i * 4);
  r->least = least * .95;
  laps = rd8(g, 0x5A84C + 13);
  at = (uint32_t)player * 4;
  r->laps[player] = rd32(g, 0x6FC30 + at);
  if (kind == GAME_RACE)
    need = r->laps[player] < laps ? 0 : (int32_t)r->least;
  else
    need = laps > 0 ? (int32_t)(r->least / laps * r->laps[player]) : 0;
  k = (int32_t)(130.0 * rd32(g, 0x708B8 + at) / 81731);  /* PROCS's p, b */
  r->miles[player] = (int32_t)(100.0 * k / 36000);
  if (r->miles[player] < need)
  {
    r->penalty[player] = 1;
    r->lap[player] = 35999;
    wr32(g, 0x71094 + at, 35999);
    wr32(g, 0x6FC38 + at, 35999);
  }
}

int game_adjust(struct sr     *g,
                struct driver *d1,
                struct driver *d2,
                struct result *r)
{
  struct driver *both[2];
  int32_t        t[2];

  if (!d1->qualified || !d2->qualified || d1->grid != d2->grid)
    return 0;
  memset(r, 0, sizeof *r);
  both[0] = d1;
  both[1] = d2;
  t[0] = d1->best;
  t[1] = d2->best;
  table(g, both, t, 2, d1->league, d1->track, r);
  d1->grid = r->place;
  d1->qualified = r->place <= 5;
  d2->grid = r->place2;
  d2->qualified = r->place2 <= 5;
  return 1;
}

void game_finish2(struct sr     *g,
                  struct driver *d1,
                  struct driver *d2,
                  struct result *r)
{
  int32_t        kind;
  int            i;
  struct driver *both[2];
  int32_t        t;

  memset(r, 0, sizeof *r);
  r->place2 = -1;
  kind = rd32(g, 0x6FC8C);
  if (kind == GAME_QUALIFY || kind == GAME_RACE) /* PROC` (lines 3950-4310), PROCDa (4460-4880) */
  {
    r->place = 7;
    if (rd32(g, 0x71094) == 0 && rd32(g, 0x71098) == 0)  /* FNM */
    {
      r->incomplete = 1;
      return;
    }
    for (i = 0; i < 4; i++)  /* PROCQa: ee%, ee%!4, he% and he%!4 */
      if (rd32(g, (i < 2 ? 0x71094 : 0x6FC38 - 8) + (uint32_t)i * 4) == 0)
        wr32(g, (i < 2 ? 0x71094 : 0x6FC38 - 8) + (uint32_t)i * 4, 35999);
    /* a%(player, 25): the slots !md% and !nd% */
    r->crashed = rd32(g, (uint32_t)rd32(g, 0x6ECF0 + (uint32_t)rd32(g, 0x6FB0C) * 4) + 252) != 0;
    stats(g, d1, 0, r->crashed, r);
    r->crashed2 = rd32(g, (uint32_t)rd32(g, 0x6ECF0 + (uint32_t)rd32(g, 0x6FB10) * 4) + 252) != 0;
    stats(g, d2, 1, r->crashed2, r);
    penalty(g, kind, 0, r);
    penalty(g, kind, 1, r);
    both[0] = d1;
    both[1] = d2;
    if (kind == GAME_QUALIFY)
    {
      d1->qualifies++;
      d2->qualifies++;
      qualify(g, both, 2, d1->league, d1->track, r);
    }
    else
    {
      d1->races++;
      d2->races++;
      race(g, both, 2, d1->league, d1->track, r);
    }
    return;
  }
  r->n = 2;
  r->place = -1;
  if (rd32(g, 0x6FC8C) == GAME_KILLER && rd32(g, 0x701B0) != rd32(g, 0x701B4)) /* PROCEa */
    r->place = rd32(g, 0x701B0) > rd32(g, 0x701B4) ? 0 : 1;
  for (i = 0; i < 2; i++)
  {
    t = rd32(g, 0x71094 + (uint32_t)i * 4);  /* ee%, ee%!4 */
    r->time[i] = rd32(g, 0x6FC8C) == GAME_KILLER ? rd32(g, 0x701B0 + (uint32_t)i * 4) : t == 0 ? 35999 : t;
    snprintf(r->name[i], sizeof r->name[i], "%s", i == 0 ? d1->name : d2->name);
  }
  if (rd32(g, 0x6FC8C) == GAME_KILLER)   /* line 3580 */
  {
    d1->killers++;
    d2->killers++;
    d1->killer_wins += r->place == 0;
    d2->killer_wins += r->place == 1;
  }
  else            /* line 3840 */
  {
    d1->practices++;
    d2->practices++;
  }
  /* a%(player, 25): the slots !md% and !nd% */
  stats(g, d1, 0, rd32(g, (uint32_t)rd32(g, 0x6ECF0 + (uint32_t)rd32(g, 0x6FB0C) * 4) + 252) != 0, r);
  stats(g, d2, 1, rd32(g, (uint32_t)rd32(g, 0x6ECF0 + (uint32_t)rd32(g, 0x6FB10) * 4) + 252) != 0, r);
}

void game_finish(struct sr     *g,
                 struct driver *d,
                 int            kind,
                 int            league,
                 int            track,
                 struct result *r)
{
  memset(r, 0, sizeof *r);
  r->place = 7;
  r->place2 = -1;
  /* FNM */
  if (kind != GAME_PRACTICE && rd32(g, 0x71094) == 0)
  {
    r->incomplete = 1;
    return;
  }
  /* PROCQa */
  if (rd32(g, 0x71094) == 0)
    wr32(g, 0x71094, 35999);
  if (rd32(g, 0x6FC38) == 0)
    wr32(g, 0x6FC38, 35999);
  /* FNF(car, 252): the wreck flag of the driver's car, slot 0 alone in
   * qualifying (PROCE), its grid place in a race
   */
  r->crashed = rd32(g, (uint32_t)rd32(g, 0x6ECF0 + (kind == GAME_RACE ? (uint32_t)d->grid : 0) * 4) + 252) != 0;
  stats(g, d, 0, r->crashed, r);
  if (kind != GAME_PRACTICE)
    penalty(g, kind, 0, r);
  if (kind == GAME_PRACTICE)
  {
    d->practices++;
    r->n = 1;
    snprintf(r->name[0], sizeof r->name[0], "%s", d->name);
    r->time[0] = rd32(g, 0x71094);
  }
  else if (kind == GAME_QUALIFY)
  {
    d->qualifies++;
    qualify(g, &d, 1, league, track, r);
  }
  else
  {
    d->races++;
    race(g, &d, 1, league, track, r);
  }
}

const int32_t game_price[GARAGE_ITEMS] = { 25, 250, 20, 200, 1000, 500, 750 };

int game_buy(struct driver *d, int item, int dir)
{
  static const struct
  {
    int step;
    int min;
    int max;
  } range[3] = { { 2, 40, 200 }, { 3, 60, 300 }, { 2, 0, 100 } };
  /* FNE's cost, step and cap (lines 5010-5050): nitro by single units */
  static const int32_t all[3][3] = { { 25, 2, 201 }, { 250, 3, 302 }, { 10, 1, 100 } };
  int32_t *v;
  int32_t cost;
  int bought;

  if (dir == 0 && item < 3)
  {
    /* FNE (line 5160): as many steps as the money and the cap allow */
    v = item == 0 ? &d->grip : item == 1 ? &d->engine : &d->nitro;
    for (bought = 0; d->money >= all[item][0] && *v + all[item][1] <= all[item][2]; bought = 1)
    {
      d->money -= all[item][0];
      *v += all[item][1];
    }
    if (*v > range[item].max)
      *v = range[item].max;
    return bought;
  }
  if (dir == 0)
    dir = 1;  /* line 4990: Shift buys one turbo or scanner */
  cost = game_price[item];
  if (dir > 0 && d->money < cost)
    return 0;
  switch (item)
  {
  case 0:
  case 1:
  case 2:
    v = item == 0 ? &d->grip : item == 1 ? &d->engine : &d->nitro;
    if (dir < 0 ? *v - range[item].step < range[item].min
        : *v > range[item].max - 1) /* up to 201, 302 and 101 */
      return 0;
    *v += dir * range[item].step;
    if (*v > range[item].max)
      *v = range[item].max;
    break;
  case 3:
  case 4:
    v = item == 3 ? &d->turbo : &d->scanner;
    if (*v != (dir < 0))
      return 0;
    *v += dir;
    break;
  case 5:
    if (dir < 0 || !d->qualified || d->grid == 0 || d->league == 5)
      return 0;
    d->grid--;
    break;
  default:
    if (dir < 0 || !d->qualified || d->sabotage || d->league == 5)
      return 0;
    d->sabotage = 1;
    break;
  }
  d->money -= dir * cost;
  return 1;
}

void game_gear(struct driver *d, int g, int dir)
{
  int32_t last;
  int i;

  d->gear[g] += dir * 4;
  /* PROCUa */
  for (i = 0, last = 0; i < 4; last = d->gear[i++])
  {
    if (d->gear[i] < last + 20)
      d->gear[i] = last + 20;
    if (d->gear[i] > 220)
      d->gear[i] = 220;
  }
}

/* ki% (&5DE00): a standing start through the gears, GEAR_STEPS steps. n is
 * the block N% (&5DDB0); the speed after each step goes to curve, which the
 * original keeps at N%!32 (&60098). The original also sets &5DDA8 and &5DDAC
 * to -1, which nothing reads.
 */
void game_gear_test(int32_t n[GEAR_WORDS], int32_t curve[GEAR_STEPS])
{
  int32_t step;
  int32_t cycle;
  int32_t speed;
  int32_t last;
  int32_t top;
  int32_t low;
  int32_t ratio;
  int32_t rev;
  int32_t power;
  int32_t drive;
  int     gi;

  n[19] = 0;
  n[9] = n[10] = n[11] = n[12] = -1;
  for (step = 0; step <= 0x18C; step++)
  {
    cycle = n[19] - 1;    /* &5DE38: 3, 2, 1, 0 */
    if (cycle < 0)
      cycle = 3;
    n[19] = cycle;
    speed = n[1];
    last = n[0];
    /* &5DE50: the gear the speed is in, from the top: its change speed
     * and the last one's (the top gear's is &6000 higher) */
    rev = speed;
    top = n[7] + 0x6000;
    low = n[7];
    for (gi = 7; gi > 4 && rev <= low; gi--)
    {
      top = low;
      low = n[gi - 1];
    }
    if (gi == 4 && rev <= low)
    {
      top = low;
      low = 0;
      if (rev < 0)
        rev = -rev;
    }
    top = ((low + top) >> 1) - low; /* &5DEA4 */
    rev -= low;
    ratio = arc_div(0xC00000, top);
    n[14] = ratio;
    n[13] = ((int32_t)((uint32_t)rev * (uint32_t)ratio) >> 9) + 0x2800;
    n[2]--;
    power = (int32_t)((uint32_t)n[2] * 0x600u) >> 15;
    drive = n[13];      /* &5DEF4: a peak at &8000 revs */
    if (drive > 0x8000)
      drive = 0x10000 - drive;
    drive += 0x2000;
    if (drive < 0)
      drive = 0;
    if (cycle == 0 || n[3] != 0)    /* &5DF24: the nitro */
    {
      drive += 0x1000;
      drive += drive >> 2;
      n[2]--;
      speed += 0x200;
    }
    drive = (int32_t)((uint32_t)power * (uint32_t)drive) >> 10; /* &5DF3C */
    speed += (int32_t)((uint32_t)n[14] * (uint32_t)drive) >> 15;
    speed = (speed + last) >> 1;
    speed -= speed >> 6;
    last = speed;
    speed -= speed >> 7;
    n[1] = speed;
    n[0] = last;
    /* &5DF70: the steps to reach each speed */
    if (speed >= 0x126B4 >> 1)
    {
      if (n[9] <= 0)
        n[9] = step;
      if (speed >= 0x126B4)
      {
        if (n[10] <= 0)
          n[10] = step;
        if (speed >= 0x17061)
        {
          if (n[11] <= 0)
            n[11] = step;
          if (speed >= 0x1EB2C && n[12] <= 0)
            n[12] = step;
        }
      }
    }
    curve[step] = (int32_t)((uint32_t)speed * 0x29Bu) >> 18;  /* &5DFD8 */
  }
}

/* FNN: the flat spots in the curve, steps of 12 that gain less than 16. */
static int flats(const int32_t curve[GEAR_STEPS])
{
  int     flat;
  int     count;
  int32_t last;
  int     i;

  flat = 0;
  count = 0;
  last = 0;
  for (i = 0; i <= 384; i += 12)
  {
    if (curve[i] - last < 16)
    {
      if (!flat)
        count++;
      flat = 1;
    }
    else
    {
      flat = 0;
    }
    last = curve[i];
  }
  return count;
}

void game_gear_run(const int32_t    gear[4],
                   int32_t          engine,
                   int              full,
                   struct gear_run *r)
{
  int32_t n[GEAR_WORDS] = { 0 };
  int32_t curve[GEAR_STEPS];
  int i;

  /* FNq (line 7730): the second run, without full nitro, is di% = 2's */
  n[2] = (int32_t)(engine / 100.0 * 65536);
  n[3] = full;
  for (i = 0; i < 4; i++)
    n[4 + i] = (int32_t)(gear[i] * 628.7);
  game_gear_test(n, curve);
  r->top = 130.0 * n[0] / 81731;
  r->accel = n[11];
  r->top_time = n[12];
  r->mid = n[11] - n[9];
  r->high = n[12] - n[10];
  r->flats = flats(curve);
  /* PROCWa: no time is a long time */
  if (r->top_time <= 0)
    r->top_time = r->high = 1000;
  if (r->accel <= 0)
    r->accel = r->mid = 1000;
  if (r->mid <= 0)
    r->mid = 1000;
  if (r->high <= 0)
    r->high = 1000;
}

/* PROCVa's better: g > Q, c < R, h < S or i < T. */
static int better(int                    mode,
                  const struct gear_run *a,
                  const struct gear_run *b)
{
  switch (mode)
  {
  case 1:
    return a->top > b->top;
  case 2:
    return a->accel < b->accel;
  case 3:
    return a->mid < b->mid;
  default:
    return a->high < b->high;
  }
}

/* RND(n): 1 to n */
static int32_t rnd(int32_t n)
{
  return rand() % n + 1;
}

int game_optimise(struct driver *d, int mode, int full)
{
  static const int32_t low[5] = { 0, 35, 10, 20, 30 };  /* tf% */
  static const int32_t spread[5] = { 0, 3, -4, -2, 2 }; /* uf% */
  struct gear_run best;
  struct gear_run r;
  int32_t g[4];
  int32_t prev[4];
  int tries;
  int i;
  int k;

  if (d->money < 50)
    return 0;
  d->money -= 50;
  memcpy(g, d->gear, sizeof g);
  game_gear_run(g, d->engine, full, &best);
  /* ponytail: the original searches for 7.5 s (or 1 s and Escape); a fixed
   * count of tries stands for that. A try is two ki% runs (about 67,000 ARM
   * instructions) and a redraw of the graph: some 12 ms on an A5000, so 600
   * in 7.5 s (an A3000 manages about 200).
   */
  for (i = 0, tries = 0; i < OPTIMISE_TRIES; i++)
  {
    memcpy(prev, g, sizeof g);
    if (++tries == 5)   /* line 5510: start again somewhere */
    {
      g[0] = low[mode] + rnd(50);
      for (k = 1; k < 4; k++)
        g[k] = g[k - 1] + rnd(50);
      tries = 0;
    }
    for (k = 0; k < 4; k++)
    {
      g[k] += rnd(40 + spread[mode]) - 20;
      if (g[k] < (k == 0 ? low[mode] : g[k - 1] + 20))
        g[k] = k == 0 ? low[mode] : g[k - 1] + 20;
      else if (g[k] > 220)
        g[k] = 220;
    }
    game_gear_run(g, d->engine, full, &r);
    if (r.flats < 3 && better(mode, &r, &best))   /* PROCH */
    {
      best = r;
      tries = 0;
      memcpy(d->gear, g, sizeof g);
      game_gear(d, 0, 0); /* PROCUa: g may go on past 220 */
    }
    else      /* PROCI */
    {
      memcpy(g, prev, sizeof g);
    }
  }
  return 1;
}

#define FIELDS                                                                    \
  F(money) F(grip) F(engine) F(nitro) F(turbo) F(scanner) F(sabotage)      \
  F(gear[0]) F(gear[1]) F(gear[2]) F(gear[3]) F(league) F(track) F(grid)    \
  F(qualified) F(best) F(practices) F(qualifies) F(races) F(poles)          \
  F(places[0]) F(places[1]) F(places[2]) F(other[0]) F(other[1])          \
  F(other[2]) F(other[3]) F(other[4]) F(time) F(crashes) F(distance)      \
  F(speed) F(killers) F(killer_wins) F(cheat) F(factor) F(control) F(mouse)

/* The file holds series 1 in league... and series 2 in other[]. */
int game_save(const struct driver *driver, const char *path)
{
  struct driver one;
  const struct driver *d;
  FILE *f;
  int ok;

  one = *driver;
  game_series(&one, 1);
  d = &one;
  f = fopen(path, "w");
  if (f == NULL)
    return -1;
  fprintf(f, "name %s\n", d->name);
#define F(x) fprintf(f, #x " %ld\n", (long)d->x);
  FIELDS
#undef F
  ok = ferror(f) == 0;
  return fclose(f) == 0 && ok ? 0 : -1;
}

int game_load(struct driver *d, const char *path)
{
  FILE *f;
  char line[64];
  char key[32];
  long v;
  size_t n;

  f = fopen(path, "r");
  if (f == NULL)
    return -1;
  game_new(d, "");
  while (fgets(line, sizeof line, f) != NULL)
  {
    if (strncmp(line, "name ", 5) == 0)
    {
      n = strcspn(line + 5, "\r\n");
      snprintf(d->name, sizeof d->name, "%.*s", (int)n, line + 5);
      continue;
    }
    if (sscanf(line, "%31s %ld", key, &v) != 2)
      continue;
#define F(x) if (strcmp(key, #x) == 0) d->x = (int32_t)v;
    FIELDS
#undef F
  }
  fclose(f);
  controls(d);
  return d->name[0] != '\0' ? 0 : -1;
}

/* The field at a%(player, i) of a driver with series 1's season, or NULL */
static int32_t *field(struct driver *d, int i)
{
  switch (i)
  {
  case 0:
    return &d->killers;
  case 1:
    return &d->control;
  case 3:
    return &d->killer_wins;
  case 4:
    return &d->scanner;
  case 5:
    return &d->sabotage;
  case 6:
    return &d->mouse;
  case 7:
    return &d->money;
  case 8:
    return &d->grip;
  case 9:
    return &d->engine;
  case 10:
    return &d->nitro;
  case 11:
    return &d->turbo;
  case 12:
    return &d->time;
  case 13:
    return &d->crashes;
  case 14:
    return &d->practices;
  case 15:
    return &d->qualifies;
  case 16:
    return &d->races;
  case 17:
    return &d->distance;
  case 18:
    return &d->speed;
  case 19:
  case 20:
  case 21:
  case 22:
    return &d->gear[i - 19];
  case 23:
    return &d->cheat;
  case 24:
    return &d->factor;
  case 26:
    return &d->poles;
  case 27:
  case 28:
  case 29:
    return &d->places[i - 27];
  case 31:
    return &d->league;
  case 41:
    return &d->track;
  case 51:
    return &d->grid;
  case 61:
    return &d->qualified;
  case 71:
    return &d->best;
  case 32:
  case 42:
  case 52:
  case 62:
  case 72:
    return &d->other[i / 10 - 3];
  default:
    return NULL;
  }
}

/* a%(player, i) as the original keeps it, from field() or the defaults
 * of a new driver (Drivers.Default): 2 is TRUE and the seasons of the
 * series the port lacks are in league 1 at track 1.
 */
static int32_t original(struct driver *d, int i)
{
  int32_t *v;

  v = field(d, i);
  if (i == 23 || i == 61 || i == 62)
    return *v ? -1 : 0; /* TRUE */
  if (v != NULL)
    return *v;
  if (i == 2)
    return -1;
  return i >= 30 && i < 50;
}

static int put_word(FILE *f, int32_t v)
{
  uint32_t u;

  u = (uint32_t)v;
  return fprintf(f, "%c%c%c%c%c", 0x40, (int)(u >> 24 & 0xFF), (int)(u >> 16 & 0xFF), (int)(u >> 8 & 0xFF), (int)(u & 0xFF));
}

static int get_word(FILE *f, int32_t *v)
{
  uint32_t u;
  int      i;
  int      c;

  if (fgetc(f) != 0x40)
    return -1;
  for (i = 0, u = 0; i < 4; i++)
  {
    c = fgetc(f);
    if (c == EOF)
      return -1;
    u = u << 8 | (uint32_t)c;
  }
  *v = (int32_t)u;
  return 0;
}

int game_save_original(const struct driver *driver, const char *path)
{
  struct driver one;
  FILE *f;
  size_t n;
  uint32_t sum;
  int32_t v;
  int i;
  int ok;

  one = *driver;
  game_series(&one, 1);
  f = fopen(path, "wb");
  if (f == NULL)
    return -1;
  n = strlen(one.name);
  fputc(0, f);
  fputc((int)n, f);
  while (n > 0)
    fputc(one.name[--n], f);
  for (i = 0, sum = 0; i < 80; i++)
  {
    v = original(&one, i);
    put_word(f, v ^ 170);
    sum += (uint32_t)v;
  }
  put_word(f, (int32_t)(sum & 65535));
  ok = ferror(f) == 0;
  return fclose(f) == 0 && ok ? 0 : -1;
}

int game_load_original(struct driver *d, const char *path)
{
  FILE *f;
  int32_t *p;
  uint32_t sum;
  int32_t v;
  int n;
  int i;

  f = fopen(path, "rb");
  if (f == NULL)
    return -1;
  game_new(d, "");
  n = fgetc(f) == 0 ? fgetc(f) : -1;
  if (n < 0 || n >= (int)sizeof d->name)
  {
    fclose(f);
    return -1;
  }
  for (i = n - 1; i >= 0; i--)
    d->name[i] = (char)fgetc(f);
  for (i = 0, sum = 0; i < 80; i++)
  {
    if (get_word(f, &v) != 0)
      break;
    v ^= 170;
    sum += (uint32_t)v;
    p = field(d, i);
    if (p != NULL)
      *p = i == 23 || i == 61 || i == 62 ? v != 0 : v;
  }
  n = i == 80 && get_word(f, &v) == 0 ? 0 : -1;
  fclose(f);
  controls(d);
  if (n != 0)
    return -1;
  return (uint32_t)v == (sum & 65535) ? 0 : -2;
}

void game_time(char *out, int32_t t)
{
  if (t >= NO_TIME)
  {
    strcpy(out, "-:--.-");
    return;
  }
  if (t / 36000 > 0)
    sprintf(out, "%d:%02d:%02d.%d", (int)(t / 36000), (int)(t / 600 % 60), (int)(t / 10 % 60), (int)(t % 10));
  else
    sprintf(out, "%02d:%02d.%d", (int)(t / 600 % 60), (int)(t / 10 % 60), (int)(t % 10));
}
