/* game.h -- the single-player season */

/* The single-player season: the driver's record, the race settings the
 * front end pokes before a race, the results and the garage (runimage
 * PROCN, PROCq, PROC_a, PROC`a, PROCA, FN`, FNs, PROCGa, PROCSa and PROCwa).
 * One player.
 */
#ifndef SR_GAME_H
#define SR_GAME_H

#include <stdint.h>

struct sr;

enum { GAME_PRACTICE, GAME_QUALIFY, GAME_RACE, GAME_KILLER = 7 }; /* [&6FC8C] */

/* A driver, with the a%(player, n) index of each field. */
struct driver
{
  char name[16];    /* b$(0, player), up to 15 characters */
  int32_t money;    /* 7, credits */
  int32_t grip;   /* 8, 40-200 */
  int32_t engine;   /* 9, 60-300 */
  int32_t nitro;    /* 10, 0-100 */
  int32_t turbo;    /* 11, 0 or 1: one turbo boost */
  int32_t scanner;  /* 4, 0 or 1: the radar */
  int32_t sabotage; /* 5, 0 or 1 */
  int32_t gear[4];  /* 19-22, the change speeds of gears 2 to 5 */
  int32_t series;   /* d%, the series the next five fields are for: 1 or 2 */
  int32_t league;   /* 30 + series, 1-5 (5 is the final) */
  int32_t track;    /* 40 + series, 1-4 */
  int32_t grid;   /* 50 + series, the grid place 0-5 once qualified */
  int32_t qualified;  /* 60 + series */
  int32_t best;   /* 70 + series, the qualifying lap in 1/10 s */
  int32_t practices;  /* 14 */
  int32_t qualifies;  /* 15 */
  int32_t races;    /* 16 */
  int32_t poles;    /* 26 */
  int32_t places[3];  /* 27-29, firsts, seconds and thirds */
  int32_t other[5]; /* league, track, grid, qualified and best in the other series */
  int32_t time;   /* 12, driving time in 1/10 s */
  int32_t crashes;  /* 13 */
  int32_t distance; /* 17, in 1/100 mile */
  int32_t speed;    /* 18, the highest average speed in 1/100 mph */
  int32_t killers;  /* 0, Killer games played */
  int32_t killer_wins;  /* 3 */
  int32_t cheat;    /* 23, a cheat's name was entered */
  int32_t factor;   /* 24, multiplies the car's grip, engine and gears: 1 to start */
  int32_t control;  /* 1, the control method (FNt): 0 Keyboard, 1 Mouse, 2 Joystick */
  int32_t mouse;    /* 6, the mouse's speed, 1-3: MOUSESTEP twice it (line 10560) */
  char file[16];    /* b$(1, player): the file last loaded or saved, not saved itself */
};

/* Make d's season fields those of series s (1 or 2). */
void game_series(struct driver *d, int32_t s);

/* A results table, fastest first. */
struct result
{
  int n;      /* entries */
  char name[8][16];
  int32_t time[8];  /* 1/10 s; 35998 and up: no time */
  int place;    /* the driver's place 0..n-1, or 7 for no place */
  int place2;   /* player 2's in a two-player qualifying or race, or -1 */
  int32_t award;    /* credits won */
  int32_t award2;   /* player 2's */
  int advance;    /* the driver moved to the next track */
  int advance2;   /* player 2 did */
  int suspended;    /* more than three cars wrecked */
  int incomplete;   /* no lap finished: nothing counts */
  int crashed;    /* the driver's car was wrecked (PROCT's j%()) */
  int crashed2;   /* player 2's was */
  int wrecked[8];   /* each entry's car was wrecked in a race (FNs's j%()) */
  int penalty[2];   /* PROCRa, each player: too short a distance driven, the times lost */
  int laps[2];    /* !ze%, ze%!4: the laps each player finished */
  int32_t miles[2]; /* yl%, zl%: the distance each drove, 1/100 mile */
  int32_t speed[2]; /* PROCS's y: each player's average speed, 1/100 mph */
  int32_t lap[2];   /* ee%, ee%!4: each player's best lap after PROCRa, 1/10 s */
  double least;   /* f: 95% of the computer cars' shortest, 1/100 mile */
};

/* After a session: set up its instant replay (PROCQ(FALSE)); call
 * race_start next. The players' recordings are in memory from the session.
 */
void game_replay(struct sr *g);

/* After load_race: set up the track's demonstration, its recording file
 * (Tracks-S1.Rec<league><track>) played as a replay (PROCNa); call
 * race_start next.
 */
void game_demo(struct sr *g);

/* PROCmb, the menus' attract mode: set up the last session's replay with
 * state 11; call race_start next.
 */
void game_attract(struct sr *g);

/* A video: the recordings and their header, &75CCC to &7BE34 (ih% to uh%),
 * the format of the original's Recorder files.
 */
#define VIDEO_AT 0x75CCCu
#define VIDEO_SIZE 0x6168u

/* PROCma: save the last session's recording as a video. */
int game_save_video(struct sr *g, const char *path);

/* PROCQ(TRUE): load a video and its track from GAMEDIR and set up its
 * replay (state 4); call race_start next. Returns 0, -1, or -2 for a
 * renamed track file (load_race) with the track loaded and not the video.
 */
int game_load_video(struct sr *g, const char *dir, const char *path);

/* PROCN: a new driver with 2000 credits in league 1, track 1. */
void game_new(struct driver *d, const char *name);

/* PROCka (lines 2670-2780): when a new driver's name begins with one of
 * the cheats, apply it to d (the original's other driver) and return 1;
 * the new driver is then not made. Else 0.
 */
int game_cheat(struct driver *d, const char *name);

/* FNR: the name of computer driver slot (0-5) on a track. */
const char *game_ai_name(struct sr *g, int league, int track, int slot);

/* FNk's entrant browser after game_setup for a race, the player in grid
 * slot `player`: FNe(6), slot's name; FNS, its rating (engine, grip, nitro
 * and turbo, the place and the track, at most 1000); FNfa, the rating's
 * word (line 14390).
 */
const char *game_entrant(struct sr           *g,
                         const struct driver *d,
                         int                  league,
                         int                  track,
                         int                  slot,
                         int                  player);
int game_rating(struct sr           *g,
                const struct driver *d,
                int                  league,
                int                  track,
                int                  slot,
                int                  player);
const char *game_rating_name(int rating);

/* FNe 1-4 and 8-11 (line 13560): slot's engine, grip, nitro, turbo (0 or 1)
 * and gears 2-5's change speeds, the driver's own or, for a computer car,
 * from PROCq's car tables.
 */
enum { STATS = 8 };
void game_stats(struct sr           *g,
                const struct driver *d,
                int                  slot,
                int                  player,
                int32_t              out[STATS]);

/* Why the driver may not start a session of `kind`, or NULL: PROCd's
 * text with the original's spaces after its "!" (lines 3890 and 4380).
 */
const char *game_refuse(const struct driver *d, int kind);

/* After load_race: the front end's settings for a session of `kind` on the
 * loaded track (PROCq for one player, PROC`a, PROC_a and PROCA). `others` is
 * the practice choice of computer cars. Returns the player's grid slot.
 */
int game_setup(struct sr           *g,
               const struct driver *d,
               int                  kind,
               int                  league,
               int                  track,
               int                  others);

/* After the race: update the driver from the session that ran in memory
 * (FNM, PROCQa, PROCS, PROCSa, FNs and PROCGa) and fill in r.
 */
void game_finish(struct sr     *g,
                 struct driver *d,
                 int            kind,
                 int            league,
                 int            track,
                 struct result *r);

/* A two-player session in split screen after load_race: a practice with d1
 * in slot 4 (top) and d2 in slot 5 (bottom), qualifying (PROC`, line 3890)
 * in slots 0 and 1 or a race (PROCDa, line 4330) from their grid places on
 * d1's league and track, or Killer (PROCEa, league 9) in slots 0 and 1
 * with `lives` each. game_finish2 lists their best laps (with the computer
 * cars' in qualifying and a race, both drivers' seasons as game_finish
 * does one's), or for Killer the lives left, the winner the one with more,
 * and add to both drivers' statistics (PROCS, line 3580).
 */
void game_setup2(struct sr           *g,
                 const struct driver *d1,
                 const struct driver *d2,
                 int                  kind,
                 int                  league,
                 int                  track,
                 int                  others,
                 int32_t              lives);
void game_finish2(struct sr     *g,
                  struct driver *d1,
                  struct driver *d2,
                  struct result *r);

/* PROCAa (line 12440), after load_race for a two-player race: when both
 * drivers qualified to the same grid place, sort their qualifying laps with
 * the recorded drivers' (FN`) into r for new grid places, the last of 8 not
 * qualified. Returns 1 when it did.
 */
int game_adjust(struct sr     *g,
                struct driver *d1,
                struct driver *d2,
                struct result *r);

/* d's season in series s (1 or 2): its league, track, grid, qualified and
 * best lap in that order.
 */
void game_season(const struct driver *d, int32_t s, int32_t out[5]);

/* The garage (PROCwa): item 0 grip, 1 engine, 2 nitro, 3 turbo, 4 scanner,
 * 5 Masonic help (one grid place up), 6 sabotage. dir 1 buys, -1 sells
 * where the original allows it and 0 buys as many of grip, engine or
 * nitro as the money allows (else as 1). Returns 1 if something changed.
 */
enum { GARAGE_ITEMS = 7 };
extern const int32_t game_price[GARAGE_ITEMS];
int game_buy(struct driver *d, int item, int dir);

/* PROCTa and PROCUa: move gear g (0-3) by dir * 4, keeping each change
 * speed 20 above the last and at most 220.
 */
void game_gear(struct driver *d, int g, int dir);

/* ki% (&5DE00): the gears tested from a standing start. n is the block N%
 * (&5DDB0): 0 the speed (the last step's), 1 the speed, 2 the engine power
 * (engine * 65536 / 100), 3 full nitro (else a boost each fourth step), 4-7
 * the change speeds (gear * 628.7); out: 9-12 the step that reaches each of
 * four speeds (-1 none), 13-14 and 19 the routine's own. The speed after
 * each step goes to curve.
 */
enum { GEAR_WORDS = 20, GEAR_STEPS = 397 };
void game_gear_test(int32_t n[GEAR_WORDS], int32_t curve[GEAR_STEPS]);

/* FNq and PROCWa: the gears' top speed in mph, the steps to the third
 * speed (c, acceleration) and the fourth (l), the steps between the first
 * and third (h, mid range) and the second and fourth (i, top range), each
 * 1000 if never reached, and FNN's flat spots in the curve.
 */
struct gear_run
{
  double top;
  int32_t accel;
  int32_t top_time;
  int32_t mid;
  int32_t high;
  int flats;
};
void game_gear_run(const int32_t    gear[4],
                   int32_t          engine,
                   int              full,
                   struct gear_run *r);

/* PROCVa: for 50cr, search for gears with a higher top speed (mode 1),
 * acceleration (2), mid range (3) or top range power (4), with full nitro
 * or not. Returns 0 if the driver cannot pay.
 */
enum { OPTIMISE_TRIES = 600 };
int game_optimise(struct driver *d, int mode, int full);

/* Save and load a driver as text. Return 0, or -1 on an error. */
int game_save(const struct driver *d, const char *path);
int game_load(struct driver *d, const char *path);

/* PROCP and PROCO: save and load a driver in the original's Drivers file:
 * BASIC's PRINT# of b$(0) (&00, the length, the characters reversed), then
 * a%(player, 0..79) EOR 170 and their sum AND 65535 (each &40 and four bytes,
 * high first). game_load_original returns 0, -1 when it cannot read the
 * file or -2 when the sum is wrong (line 7330: the driver is suspended).
 */
int game_save_original(const struct driver *d, const char *path);
int game_load_original(struct driver *d, const char *path);

/* FNn: a time in 1/10 s as "m:ss.t", or "-:--.-" from 35998. */
void game_time(char *out, int32_t t);

#endif
