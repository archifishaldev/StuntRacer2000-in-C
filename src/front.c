/* front.c -- the front end's menus, a rewrite of runimage's in the game's small font */

#include "front.h"
#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "mem.h"
#include "poly.h"
#include "race.h"
#include "world.h"


/* the race palette's colours */
enum { BLACK = FRONT_CLEAR, WHITE = 15, YELLOW = 12, RED = 2, GREEN = 5, GREY = 11, BLUE = 7 };

enum { MAIN, PRACTICE, RESULTS, GARAGE, GEARS, KEYS, NAME, OPTIONS, VIDEO, SERIES, INFO, MAP, STORY, KILLER, NOTICE, SHOW, PENALTY, ADJUST };

const char *const front_control[CONTROLS] =
{
  "Steer left", "Steer right", "Accelerate", "Brake", "Nitro", "Turbo boost"
};

/* the Controls screen's names for the binding sets (sr2000.h) */
static const char *const set_name[BINDINGS / CONTROLS] = { "1P", "2P P2", "2P P1" };

/* PROCb's buttons (line 2190): sprite, label (PROCX shows it), PROCe's
 * offset, column, row and type (FNB: 2 is drawn twice the size).
 */
struct button
{
  const char *sprite;
  const char *label;
  int         ox, oy, col, row, type;
};

/* PROCha's (lines 570-810), all of them: hidden() keeps those the players
 * (P%), ob% and kb% show. The top row is PROCe(20, 8)'s for one player and
 * PROCe(216, 8)'s for two (line 700). Player 1's are first so that go()'s
 * row 0 is Practice. The control buttons show each driver's method
 * (main_face).
 */
static const struct button main_button[] =
{
  { "practice", "Practice tracks", 20, 8, 2, 4, 2 },
  { "qualify", "Qualify", 20, 8, 4, 4, 2 },
  { "killer", "Killer", 20, 8, 0, 4, 2 },
  { "race", "Race", 20, 8, 6, 4, 2 },
  { "serial_game0", "Serial Game", 20, 8, 8, 4, 2 },
  { "sspeed", "Serial Speed", 20, 8, 10, 4, 2 },
  { "practice", "Practice tracks", 216, 8, 2, 4, 2 },
  { "qualify", "Qualify", 216, 8, 4, 4, 2 },
  { "killer", "Killer", 216, 8, 0, 4, 2 },
  { "race", "Race", 216, 8, 6, 4, 2 },
  { "spend", "Garage", 0, -48, 5, 6, 1 },
  { "newplayer1", "New Player 1", 0, -48, 6, 6, 1 },
  { "loadplayer", "Load Player 1", 0, -48, 7, 6, 1 },
  { "saveplayer", "Save Player 1", 0, -48, 8, 6, 1 },
  { "con0", "Keyboard", 0, -48, 9, 6, 1 },
  { "stats1", "Statistics", 0, -48, 10, 6, 1 },
  { "prepare", "Make players disk", 0, -48, 11, 6, 1 },
  { "newplayer2", "New Player 2", 0, -48, 6, 7, 1 },
  { "loadplayer", "Load Player 2", 0, -48, 7, 7, 1 },
  { "spend", "Garage", 0, -48, 5, 7, 1 },
  { "saveplayer", "Save Player 2", 0, -48, 8, 7, 1 },
  { "con0", "Keyboard", 0, -48, 9, 7, 1 },
  { "stats2", "Statistics", 0, -48, 10, 7, 1 },
  { "killplayer2", "Kill Player 2", 0, -48, 11, 7, 1 },
  { "keys", "Show Keys", 0, -48, 11, 8, 1 },
  { "config", "Configure Game ", 8, -48, 0, 8, 1 },
  { "harddisk", "Change Drive (4)", 8, -48, 1, 8, 1 },
  { "loadrecord", "Play Recording", 20, 16, 0, 11, 2 },
  { "saverecord", "Save Recording", 20, 16, 2, 11, 2 },
  { "replay", "Instant Replay", 20, 16, 4, 11, 2 },
  { "desktop", "Quit Game", 20, 16, 10, 11, 2 },
  { "2play1", "Player 1 Only", 20, 16, 6, 11, 2 }
};

/* FNU's choice for each of main_button (PROCb's eighth argument) */
static const int main_code[] =
{
  12, 13, 25, 14, 15, 17, 12, 13, 25, 14, 26, 0, 1, 2, 3, 4, 29, 5, 6, 27, 7, 8, 9, 20, 22, 30, 31, 10, 11, 16, 21, 28
};

/* PROCna's (lines 3030-3060), in pick_practice's order: the labels of the
 * solo toggle, League and Track come from face. hidden() drops Instant
 * Replay without a recording.
 */
static const struct button practice_button[] =
{
  { "go", "Start", 20, 16, 8, 11, 2 },
  { "solo0", NULL, 20, 16, 2, 11, 2 },
  { "league1", NULL, 16, 8, 0, 8, 2 },
  { "track", NULL, 16, 8, 2, 8, 2 },
  { "advice", "Track Information", 20, 16, 0, 11, 2 },
  { "map", "View Track", 20, 16, 4, 11, 2 },
  { "demo", "Demonstration", 20, 16, 10, 8, 2 },
  { "return", "Return to Menu", 20, 16, 10, 11, 2 },
  { "replay", "Instant Replay", 20, 16, 8, 8, 2 }
};

/* PROCva's (lines 3330-3350), in pick_killer's order: hidden() drops
 * Increase Lives at 99, Decrease Lives at 1 and Instant Replay without a
 * recording.
 */
static const struct button killer_button[] =
{
  { "go", "Start", 20, 16, 8, 11, 2 },
  { "track", NULL, 16, 8, 0, 4, 2 },
  { "next", "Increase Lives", 16, 8, 2, 3, 1 },
  { "previous", "Decrease Lives", 16, 0, 2, 4, 1 },
  { "return", "Return to Menu", 20, 16, 10, 11, 2 },
  { "replay", "Instant Replay", 20, 16, 6, 11, 2 }
};

/* PROCwa's (lines 4911-4940), in game_buy's order, then Gear Ratios and
 * Return to Menu: hidden() drops Masonic Help and Sabotage as lines
 * 4930-4940 do.
 */
static const struct button garage_button[] =
{
  { "wheels", "Extra Grip 25cr", 20, -144, 0, 9, 2 },
  { "engine", "Tune Engine 250cr", 20, -144, 2, 9, 2 },
  { "nitro", "2 Units Nitro 20cr", 20, -144, 4, 9, 2 },
  { "boost", "Turbo Boost 200cr", 20, -144, 6, 9, 2 },
  { "scanner", "Scanner 1000cr", 20, -144, 8, 9, 2 },
  { "masonic", "Masonic Help 500cr", 0, -120, 10, 5, 1 },
  { "bomb", "Sabotage 750cr", 0, -120, 11, 5, 1 },
  { "graph", "Gear Ratios", 20, -144, 10, 7, 2 },
  { "return", "Return to Menu", 20, -144, 10, 9, 2 }
};

/* PROCTa's (lines 5360-5390), in pick_gears' order: PROCb's tc% puts the
 * gear's number on the gears1 sprites; Nitro's sprite and label come from
 * face.
 */
static const struct button gears_button[] =
{
  { "gears1", "Change 2nd Gear", 20, 0, 2, 3, 1 },
  { "gears1", "Change 3rd Gear", 20, 0, 4, 3, 1 },
  { "gears1", "Change 4th Gear", 20, 0, 6, 3, 1 },
  { "gears1", "Change 5th Gear", 20, 0, 8, 3, 1 },
  { "gears", "High Top Speed 50cr", 20, 0, 10, 3, 1 },
  { "gears", "Acceleration 50cr", 20, 0, 11, 3, 1 },
  { "gears", "Mid Range Power 50cr", 20, 0, 10, 4, 1 },
  { "gears", "Top Range Power 50cr", 20, 0, 11, 4, 1 },
  { "nitro", NULL, 28, 0, 9, 4, 1 },
  { "return", "Return to Garage", 20, 8, 0, 4, 2 }
};

/* PROCza's (lines 15310-15480), in pick_options' order: sprites, labels
 * and tc% come from face. Speaker is kept but does nothing: there is
 * no internal speaker to switch. Save Status is kept too: the port saves
 * the drivers and settings as they change.
 */
static const struct button option_button[] =
{
  { NULL, NULL, -10, 88, 1, 8, 0 },   /* Menu Music */
  { NULL, NULL, -10, 88, 1, 9, 0 },   /* Driving Music */
  { NULL, NULL, -10, 88, 1, 10, 0 },  /* Music (tune) */
  { NULL, NULL, -10, 88, 7, 7, 0 },   /* Pictures */
  { "series", "Alter Track Series", 20, 8, 2, 4, 2 },
  { "g", NULL, -10, 88, 1, 11, 0 },   /* Detail */
  { NULL, NULL, -10, 88, 7, 11, 0 },  /* Car Detail */
  { NULL, NULL, 20, 8, 0, 4, 2 },     /* Volume */
  { NULL, NULL, -10, 88, 7, 10, 0 },  /* Sound FX */
  { NULL, NULL, -10, 88, 7, 9, 0 },   /* Fast Menu */
  { NULL, NULL, -10, 88, 1, 12, 0 },  /* Do not press */
  { "loadplayer", "Load Configuration", 20, 8, 6, 4, 2 },
  { "saveplayer", "Save Configuration", 20, 8, 8, 4, 2 },
  { "return", "Main Menu", 20, 8, 10, 4, 2 },
  { NULL, NULL, -10, 88, 7, 8, 0 },   /* Speaker */
  { NULL, NULL, -10, 88, 1, 7, 0 }    /* Save Status */
};

/* PROCLa's (lines 10720-10730), FNm(8)'s items 1-7 in order */
static const struct button map_button[] =
{
  { "previous", NULL, 40, 0, 2, 2, 1 },
  { "next", NULL, 40, 0, 3, 2, 1 },
  { "up", NULL, 40, 0, 4, 2, 1 },
  { "down", NULL, 40, 0, 5, 2, 1 },
  { "zoomup", NULL, 40, 0, 6, 2, 1 },
  { "zoomdown", NULL, 40, 0, 7, 2, 1 },
  { "return", NULL, 40, 0, 8, 2, 1 }
};

/* FNk's (lines 13350-13370), in front_browse_key's order: browse_hidden()
 * drops Previous and Next Driver at the first and last car.
 */
static const struct button browse_button[] =
{
  { "previous", "Previous Driver", 0, 0, 0, 11, 2 },
  { "next", "Next Driver", 0, 0, 2, 11, 2 },
  { "info", "Information", 0, 0, 4, 11, 2 },
  { "advice", "Advice for Racers", 0, 0, 6, 11, 2 },
  { "graph", "Performance", 0, 0, 8, 11, 2 },
  { "go", "Play", 0, 0, 10, 11, 2 }
};

#define N(a) (int)(sizeof a / sizeof a[0])
static const char *const tune_name[] = { "Fandango", "Burnin' Up", "Crusty Rolls" };


/* rows on each screen, with Back */
static int rows(int screen)
{
  switch (screen)
  {
  case KEYS:
    return BINDINGS + 2;
  default:
    return 1;
  }
}

static void go(struct front *f, int screen)
{
  if (screen == MAIN && rand() % 10 == 0)   /* line 510 */
    f->title = 1 - f->title;
  f->screen = screen;
  f->row = 0;
  f->page = 0;
}

void front_init(struct front *f, int have_driver)
{
  f->bind = -1;
  f->title = 1;   /* hb% (line 300) */
  f->lives = 3;
  f->others = 1;    /* ab% = 0: "Other Players" */
  f->practice_league = 1;
  f->practice_track = 1;
  f->have = have_driver;
  f->name[0] = '\0';
  f->menu_music = 1;
  f->drive_music = 0;
  f->tune = 1;
  f->pictures = 1;
  f->series = 1;
  f->detail = 0;
  f->car_detail = 1;
  f->volume = 4;
  f->sound_fx = 1;
  f->fast = 0;
  f->speaker = 1;
  f->save_status = 1;   /* PROCub's Ub% = 1 */
  f->pressed = 0;
  f->both = 1;    /* ob% = 3 (line 300) */
  f->drive = 1;   /* T% = k%: a hard disc */
  f->serial_speed = 3;  /* G% = 3 */
  go(f, have_driver ? MAIN : NAME);
}

void front_series(struct front *f)
{
  game_series(&f->d, f->series);
  game_series(&f->other, f->series);
}

void front_swap(struct front *f)
{
  struct driver d;

  d = f->d;
  f->d = f->other;
  f->other = d;
  f->who = 1 - f->who;
}

void front_settle(struct front *f)
{
  if (f->lent && f->screen == MAIN)
  {
    front_swap(f);
    f->lent = 0;
  }
}

/* A main menu button for player k: d becomes that player's driver until
 * the main menu shows again (front_settle).
 */
static void lend(struct front *f, int k)
{
  if (k != f->who)
  {
    front_swap(f);
    f->lent = 1;
  }
}

/* the file screen for a video (PROCma and FNj) or a driver (PROCO and
 * PROCP) */
static int file_screen(struct front *f, int saving, int drivers)
{
  f->back = f->screen;
  go(f, VIDEO);
  f->row = 2;   /* oj% = 3 (line 9320) */
  f->saving = saving;
  f->drivers = drivers;
  f->file[0] = '\0';
  if (saving && drivers)    /* FNC's ua$: b$(1, n) (line 7400) */
    snprintf(f->file, sizeof f->file, "%s", f->d.file);
  return FRONT_LIST;
}

/* PROCLa's key loop (lines 10750-10830): the arrows move the plan by
 * ml% = 2048 + 1024 * (Vk% - 6) within the track's extent, from its
 * header words at Ga%-12, Ga%-8 (&56C40, &56C44) and Ha%-20 to Ha%-8
 * (&59438-&59444); + and - zoom. jl%, kl% and ll% move the animated
 * parts after each key.
 */
static int map_key(struct sr *g, struct front *f, int key)
{
  int32_t wk;
  int32_t xk;
  int32_t step;
  int32_t lo_x;
  int32_t lo_y;
  int32_t hi_x;
  int32_t hi_y;

  if (key == KEY_OK)  /* FNm(8)'s nl%: the chosen button acts as its key */
    key = (const int[]) { KEY_LEFT, KEY_RIGHT, KEY_UP, KEY_DOWN, '+', '-', KEY_OK }[f->row];
  if (key == KEY_BACK || key == KEY_OK)
  {
    go(f, PRACTICE);
    return FRONT_MENU;
  }
  wk = rd32(g, 0x56C40);
  xk = rd32(g, 0x56C44);
  step = 2048 + 1024 * (f->map_zoom - 6);
  lo_x = wk < rd32(g, 0x59440) ? wk : rd32(g, 0x59440); /* cl%: FNO */
  lo_y = xk < rd32(g, 0x59444) ? xk : rd32(g, 0x59444); /* dl% */
  hi_x = wk + rd32(g, 0x59438) * 8192;   /* el%: FNP of Yk% and al% */
  if (hi_x < wk + rd32(g, 0x59438) * 16384)
    hi_x = wk + rd32(g, 0x59438) * 16384;
  hi_y = xk + rd32(g, 0x5943C) * 8192;   /* fl% */
  if (hi_y < xk + rd32(g, 0x5943C) * 16384)
    hi_y = xk + rd32(g, 0x5943C) * 16384;
  if (key == KEY_LEFT && f->map_x <= hi_x)
    f->map_x += step;
  else if (key == KEY_RIGHT && f->map_x >= lo_x)
    f->map_x -= step;
  else if (key == KEY_UP && f->map_y >= lo_y)
    f->map_y -= step;
  else if (key == KEY_DOWN && f->map_y <= hi_y)
    f->map_y += step;
  else if ((key == '+' || key == '=') && f->map_zoom > 7)
    f->map_zoom--;
  else if (key == '-' && f->map_zoom < 11)
    f->map_zoom++;
  else
    return FRONT_MENU;
  world_animate(g);
  return FRONT_MENU;
}

/* FNB (line 16220): a button's frame, in OS units square. */
static int button_size(int type)
{
  return type == 2 ? 148 : type == 1 ? 76 : 68;
}

/* PROCb's position: the sprite's bottom left in OS units. */
static void button_at(const struct button *b, int *x, int *y)
{
  *x = b->ox + (b->col + 1) * 100 - 50;
  *y = b->oy + 1024 - 128 - b->row * 80;
  if (b->type == 2)
    *x = *x >> 3 << 3;
}

/* The shown button nearest to button from, skipping the buttons in the
 * bit mask hide
 */
static int nearest(const struct button *b,
                   int                  n,
                   unsigned             hide,
                   int                  from)
{
  int best;
  int cost;
  int x0;
  int y0;
  int x;
  int y;
  int dx;
  int dy;
  int c;
  int i;

  best = from;
  cost = 1 << 30;
  button_at(&b[from], &x0, &y0);
  x0 += button_size(b[from].type) / 2;
  y0 += button_size(b[from].type) / 2;
  for (i = 0; i < n; i++)
  {
    button_at(&b[i], &x, &y);
    dx = x + button_size(b[i].type) / 2 - x0;
    dy = y + button_size(b[i].type) / 2 - y0;
    c = abs(dx) + abs(dy);
    if (i != from && !(hide >> i & 1) && c < cost)
    {
      best = i;
      cost = c;
    }
  }
  return best;
}

/* The shown button of b under picture pixel x, y (its outline), or -1. */
static int hit(const struct button *b,
               int                  n,
               unsigned             hide,
               int                  x,
               int                  y)
{
  int bx;
  int by;
  int s;
  int i;

  for (i = 0; i < n; i++)
  {
    if (hide >> i & 1)
      continue;
    button_at(&b[i], &bx, &by);
    bx -= 4;
    by -= 4;
    s = button_size(b[i].type);
    if (x >= bx >> 2 && x <= (bx + s) >> 2 && y >= (1023 - by - s) >> 2 && y <= (1023 - by) >> 2)
      return i;
  }
  return -1;
}

/* the screen's buttons, or NULL for a text menu */
static const struct button *buttons(const struct front *f, int *n)
{
  switch (f->screen)
  {
  case MAIN:
    *n = N(main_button);
    return main_button;
  case PRACTICE:
    *n = N(practice_button);
    return practice_button;
  case KILLER:
    *n = N(killer_button);
    return killer_button;
  case GARAGE:
    *n = N(garage_button);
    return garage_button;
  case GEARS:
    *n = N(gears_button);
    return gears_button;
  case OPTIONS:
    *n = N(option_button);
    return option_button;
  case MAP:
    *n = N(map_button);
    return map_button;
  default:
    *n = 0;
    return NULL;
  }
}

/* the screen's buttons the original does not draw, as a bit mask: Save
 * Recording and Instant Replay without kb%'s recording (lines 670-680,
 * 3050 and 3330); PROCva's lives at 99 and 1 (lines 3340-3350); PROCwa's Masonic Help and Sabotage
 * unless qualified outside the final, with a grid place to gain or no
 * sabotage yet (lines 4930-4940)
 */
static unsigned main_hidden(const struct front *f)
{
  unsigned hide;
  int      i;
  int      c;
  int      shown;

  hide = 0;
  for (i = 0; i < N(main_button); i++)
  {
    c = main_code[i];
    if (main_button[i].row == 4)  /* line 700's PROCe and line 710's Killer */
      shown = (main_button[i].ox == 216) == f->second && (c != 25 || !f->second || f->both);
    else
      shown = 1;
    if (c == 15 || c == 17)   /* lines 720-740 */
      shown = !f->second;
    if (c == 27 || (c >= 7 && c <= 9) || c == 20 || c == 28)
      shown = f->second;  /* lines 600-610 and 800 */
    if (c == 11 || c == 16)   /* kb% (line 680) */
      shown = f->recorded;
    hide |= !shown * (1u << i);
  }
  return hide;
}

static unsigned hidden(const struct front *f)
{
  unsigned hide;
  int      open;

  hide = 0;
  if (f->screen == MAIN)
    hide = main_hidden(f);
  if (f->screen == PRACTICE)
    hide = !f->recorded << 8;
  if (f->screen == KILLER)
    hide = (f->lives >= 99) << 2 | (f->lives <= 1) << 3 | !f->recorded << 5;
  if (f->screen == GARAGE)
  {
    open = f->d.qualified && f->d.league != 5;
    hide = !(open && f->d.grid > 0) << 5 | !(open && !f->d.sabotage) << 6;
  }
  return hide;
}

/* FNk's Previous and Next Driver at grid slot `slot` (lines 13350-13360) */
static unsigned browse_hidden(int slot)
{
  return (slot <= 0) | (slot >= 5) << 1;
}

/* PROCza's buttons that show a setting (lines 15310-15480): FNo's
 * "(on)" or "(off)" with STR$ of the setting for the sprite.
 */
static const char *option_face(const struct front *f,
                               int                 i,
                               const char        **name,
                               int                *tc,
                               char               *buf,
                               size_t              size)
{
  static const char *const label[] = { "Menu Music", "Driving Music", "", "Pictures", "", "", "", "", "Sound FX",
                                       "Fast Menu", "", "", "", "", "Speaker", "Save Status"
                                     };
  static const char *const detail_name[] = { "V.High", "High", "Medium", "Low" };
  int                      v;

  v = i == 0 ? f->menu_music : i == 1 ? f->drive_music : i == 3 ? f->pictures : i == 6 ? f->car_detail : i == 8 ? f->sound_fx : i == 14 ? f->speaker : i == 15 ? f->save_status : f->fast;
  if (*name == NULL)
    *name = v ? "1" : "0";
  switch (i)
  {
  case 2:   /* line 15330: Ja$ and Ka$ */
    *name = "s";
    snprintf(buf, size, "Music (%s)", tune_name[f->tune]);
    break;
  case 5:
    snprintf(buf, size, "Detail (%s)", detail_name[f->detail]);
    break;
  case 6:
    snprintf(buf, size, "Car Detail (%s)", f->car_detail ? "High" : "Amiga");
    break;
  case 7:   /* lines 15430-15480: L$ */
    *name = f->volume ? "vol1" : "vol0";
    *tc = f->volume ? f->volume : -1;
    if (f->volume == 0)
      snprintf(buf, size, "Sound Off");
    else if (f->volume == 4)
      snprintf(buf, size, "Volume (Full)");
    else
      snprintf(buf, size, "Volume (%d)", f->volume);
    break;
  case 10:    /* line 15340: La$ and Ma$ */
    *name = f->pressed ? "!!" : "!";
    snprintf(buf, size, f->pressed ? "Do not press again" : "Do not press");
    break;
  default:
    snprintf(buf, size, "%s %s", label[i], v ? "(on)" : "(off)");
    break;
  }
  return buf;
}

/* Driver k (0 or 1), whichever is chosen. */
static const struct driver *driver(const struct front *f, int k)
{
  return k == f->who ? &f->d : &f->other;
}

/* PROCha's buttons that show a setting: the final's qualify and race (G$
 * and y$, lines 430-490), ob%'s players (750-800), G%'s serial speed
 * (730-740), T%'s drive (640) and each driver's control method, M$, vb%
 * and FNt (570-610). ponytail: the joystick is the Acorn one (ya%), the
 * port having no RTFM.
 */
static const char *main_face(const struct front *f,
                             int                 i,
                             const char        **name,
                             int                *tc,
                             char               *buf,
                             size_t              size)
{
  int final;
  int qualified;
  const struct driver *d;

  final = f->d.league == 5 && f->d.track == 1;
  qualified = final && f->d.qualified;
  if (f->second && f->both)
  {
    final = final && f->other.league == 5;
    qualified = qualified && f->other.league == 5 && f->other.qualified;
  }
  switch (main_code[i])
  {
  case 3:
  case 8:
    d = driver(f, main_code[i] == 8);
    *name = d->control == 1 ? "con1" : d->control == 2 ? "con2" : "con0";
    if (d->control != 1)
      return d->control == 2 ? "Acorn Joystick" : "Keyboard";
    *tc = (int)d->mouse;
    snprintf(buf, size, "Mouse (%ld)", (long)d->mouse);
    return buf;
  case 13:
    *name = final ? "qualifyf" : "qualify";
    return final ? "Final Qualify" : "Qualify";
  case 14:
    *name = qualified ? "racef" : "race";
    return qualified ? "Final Race" : "Race";
  case 28:
    *name = f->both ? "2play3" : f->who ? "2play2" : "2play1";
    return f->both ? "Both Players" : f->who ? "Player 2 Only" : "Player 1 Only";
  case 17:
    *tc = f->serial_speed;
    if (f->serial_speed < 4)
      snprintf(buf, size, "Serial Speed (%d)", f->serial_speed);
    else
      snprintf(buf, size, "Serial Speed (Max)");
    return buf;
  case 31:
    *name = f->drive ? "harddisk" : "floppydisk";
    return f->drive ? "Change Drive (4)" : "Change Drive (0)";
  default:
    return main_button[i].label;
  }
}

/* Button i's sprite and label (into buf when they change with a setting)
 * and PROCb's tc%: -1, or a digit PROCf prints over the sprite, 10 more
 * to print it lower.
 */
static const char *face(const struct front *f,
                        int                 i,
                        const char        **name,
                        int                *tc,
                        char               *buf,
                        size_t              size)
{
  const struct button *b;
  int                  n;

  b = &buttons(f, &n)[i];
  *name = b->sprite;
  *tc = -1;
  if (f->screen == OPTIONS && b->label == NULL)
    return option_face(f, i, name, tc, buf, size);
  if (f->screen == OPTIONS && i == 4)
    *tc = (int)f->series;
  if (f->screen == MAIN)
    return main_face(f, i, name, tc, buf, size);
  if (f->screen == PRACTICE && i == 1)
  {
    *name = f->others ? "solo0" : "solo1";
    return f->others ? "Other Players" : "Solo Game";
  }
  if (f->screen == PRACTICE && i == 2)
  {
    *tc = (int)f->practice_league + 10;
    snprintf(buf, size, "League %ld", (long)f->practice_league);
    return buf;
  }
  if (f->screen == PRACTICE && i == 3)
  {
    *tc = (int)f->practice_track;
    snprintf(buf, size, "Track %ld", (long)f->practice_track);
    return buf;
  }
  if (f->screen == GEARS && i < 4)
    *tc = i + 2;
  if (f->screen == GEARS && i == 8)   /* jf% */
  {
    *name = f->full ? "nitro" : "nitro3";
    return f->full ? "Nitro  (Full)" : "Nitro  (1/3)";
  }
  if (f->screen == KILLER && i == 1)
  {
    *tc = f->killer;
    snprintf(buf, size, "Killer Track %d", f->killer);
    return buf;
  }
  return b->label;
}

/* PROCwa's choices (lines 5000-5150): Return buys, Select sells and
 * Adjust buys as many as possible (dir 1, -1 and 0)
 */
static int pick_garage(struct front *f, int dir)
{
  if (f->row == 7)
  {
    f->from = f->screen;
    go(f, GEARS);
    f->full = 1;
    return FRONT_MENU;
  }
  if (f->row == 8)
  {
    go(f, MAIN);
    return FRONT_SAVE;
  }
  /* the last grid place or the sabotage bought (lines 5100 and 5110) */
  f->again = game_buy(&f->d, f->row, dir) && (f->row == 6 || (f->row == 5 && f->d.grid == 0));
  return FRONT_MENU;
}

/* PROCTa's choices (lines 5400-5440): a%(v%, lf%) += p% << 2 moves a gear
 * up, down or not at all; the rest take any button
 */
static int pick_gears(struct front *f, int dir)
{
  if (f->row < 4)
  {
    game_gear(&f->d, f->row, dir);
  }
  else if (f->row < 8)    /* PROCVa, only with 50cr (line 5410) */
  {
    game_optimise(&f->d, f->row - 3, f->full);
  }
  else if (f->row == 8)
  {
    f->full = !f->full;
  }
  else
  {
    go(f, f->from);
    return FRONT_SAVE;
  }
  return FRONT_MENU;
}

/* PROCza's choices (lines 15520-15670): the steps take p%, the rest any
 * button
 */
static int pick_options(struct front *f, int dir)
{
  if (f->row == 13)
  {
    go(f, MAIN);
    return FRONT_MENU;
  }
  if (f->row == 14)   /* line 15560: pp% = 1 - pp%, *SPEAKER at line 16150 */
  {
    f->speaker = !f->speaker;
    return FRONT_OPTION;
  }
  if (f->row == 15)   /* line 15520: Ub% = 1 - Ub% */
  {
    f->save_status = !f->save_status;
    return FRONT_OPTION;
  }
  if (f->row == 10)   /* PROCtb (line 15710): fb% = 1, or the wipes and fb% = 0 */
  {
    f->pressed = !f->pressed;
    return f->pressed ? FRONT_MENU : FRONT_WIPE;
  }
  if (f->row >= 11)  /* PROCV(FALSE) and PROCZ (lines 15590 and 15600) */
    return f->row == 12 ? FRONT_SAVE_CONFIG : FRONT_LOAD_CONFIG;
  if (f->row == 9)    /* line 15570: ma% = 1 - ma% */
  {
    f->fast = !f->fast;
    return FRONT_OPTION;
  }
  if (f->row == 7)    /* PROCB (line 1820): cb% += p%, wrapping 0-4 */
  {
    f->volume = (f->volume + dir + 5) % 5;
    return FRONT_OPTION;
  }
  if (f->row == 8)    /* line 15620: la% = 1 - la% */
  {
    f->sound_fx = !f->sound_fx;
    return FRONT_OPTION;
  }
  if (f->row == 5)    /* line 15640: na% -= p%, PROCL wraps 0-3 */
  {
    f->detail = (f->detail - dir + 4) % 4;
    return FRONT_OPTION;
  }
  if (f->row == 6)    /* line 15660: oa% = 1 - oa% */
  {
    f->car_detail = !f->car_detail;
    return FRONT_OPTION;
  }
  if (f->row == 0)
  {
    f->menu_music = !f->menu_music;
  }
  else if (f->row == 1)
  {
    f->drive_music = !f->drive_music;
  }
  else if (f->row == 2)
  {
    f->tune = (f->tune + dir + 3) % 3;
  }
  else if (f->row == 4)  /* PROCsb: d% += p% */
  {
    f->series = dir ? 3 - f->series : f->series;
    front_series(f);
    return FRONT_OPTION;
  }
  else
  {
    f->pictures = !f->pictures;
    return FRONT_OPTION;
  }
  return FRONT_MUSIC;
}

/* PROCna's choices (lines 3080-3180) */
static int pick_practice(struct front *f, int dir)
{
  int32_t top;

  switch (f->row)
  {
  case 0:
    f->kind = GAME_PRACTICE;
    f->killer = 0;
    go(f, MAIN);
    return FRONT_RACE;
  case 1:
    f->others = !f->others;
    return FRONT_MENU;
  case 2:   /* PROCKa: O% += p%, 1 to the driver's league yd% (in two, both's), at most 4 */
    top = f->d.league;
    if (f->two && f->other.league < top)
      top = f->other.league;
    f->practice_league += dir;
    if (f->practice_league < 1)
      f->practice_league = top < 4 ? top : 4;   /* yd%, capped at 4 as on the way up */
    if (f->practice_league > top || f->practice_league > 4)
      f->practice_league = 1;
    return FRONT_MENU;
  case 3:   /* PROCJa: `a% += p%, 1 to 4 */
    f->practice_track = (f->practice_track - 1 + dir + 4) % 4 + 1;
    return FRONT_MENU;
  case 4:   /* PROCMa, once the track is loaded */
    go(f, INFO);
    return FRONT_INFO;
  case 5:   /* PROCLa (line 10670), likewise */
    go(f, MAP);
    f->row = 6;   /* Return, so the key still leaves */
    f->map_x = 0;
    f->map_y = 0;
    f->map_zoom = 8;
    return FRONT_INFO;
  case 6:
    go(f, MAIN);
    return FRONT_DEMO;
  case 8:   /* PROCQ(FALSE), back to this menu */
    return FRONT_REPLAY;
  default:
    go(f, MAIN);
    return FRONT_MENU;
  }
}

/* PROCva's choices (lines 3380-3430) */
static int pick_killer(struct front *f)
{
  switch (f->row)
  {
  case 0:
    f->kind = GAME_KILLER;
    f->two = 1;
    go(f, MAIN);
    return FRONT_RACE;
  case 1:
    f->killer = 3 - f->killer;
    return FRONT_MENU;
  case 2:
    f->lives += f->lives < 99;
    return FRONT_MENU;
  case 3:
    f->lives -= f->lives > 1;
    return FRONT_MENU;
  case 5:
    return FRONT_REPLAY;
  default:
    go(f, MAIN);
    return FRONT_MENU;
  }
}

/* PROCY (lines 2440-2570): Select and Menu step driver k's control
 * method; Adjust steps the mouse's speed. Two drivers may not both have
 * the mouse. The port's Adjust on the keys or the joystick redefines them.
 */
static int pick_control(struct front *f, int k, int p)
{
  struct driver *d;
  int32_t        was;

  d = k == f->who ? &f->d : &f->other;
  if (p == 0 && d->control != 1)
  {
    go(f, KEYS);
    return FRONT_MENU;
  }
  if (p == 0)
  {
    d->mouse = d->mouse % 3 + 1;
    return FRONT_SAVE;
  }
  was = d->control;
  d->control = (d->control + p + 3) % 3;
  if (f->second && d->control == 1 && driver(f, !k)->control == 1)
    d->control = was;
  return FRONT_SAVE;
}

/* FNU's choices (lines 1140-1440) */
static int pick_main(struct front *f, int dir)
{
  int32_t top;
  int     code;
  int     i;

  front_settle(f);
  code = main_code[f->row];
  switch (code)
  {
  case 12:
    f->two = f->second && f->both;
    go(f, PRACTICE);
    /* PROCna: a league reached by the driver (and in two, by both) */
    top = f->d.league;
    if (f->two && f->other.league < top)
      top = f->other.league;
    if (top < f->practice_league)
    {
      f->practice_league = top;
      f->practice_track = 1;
    }
    return FRONT_MENU;
  case 13:
  case 14:
    f->kind = code == 13 ? GAME_QUALIFY : GAME_RACE;
    f->others = 1;
    f->two = f->second && f->both;
    f->killer = 0;
    /* PROC` and PROCDa: the season complete, the leagues and tracks
     * (lines 3900 and 4350), then a racer not qualified (4380)
     */
    f->warn = game_refuse(&f->d, f->two ? GAME_QUALIFY : f->kind);
    if (f->warn == NULL && f->two && f->d.league * 4 + f->d.track != f->other.league * 4 + f->other.track)
      f->warn = "    Incompatible qualifications";
    if (f->warn == NULL && f->two)
      f->warn = game_refuse(&f->d, f->kind);
    if (f->warn == NULL && f->two)
      f->warn = game_refuse(&f->other, f->kind);
    f->warn_style = 4;
    return f->warn == NULL ? FRONT_RACE : FRONT_MENU;
  case 28:  /* PROCxa (line 1860): ob% += p%, 1 to 3; back is twice on */
    for (i = 0; i < (dir + 3) % 3; i++)
    {
      if (!f->both)
        front_swap(f);
      f->both = !f->both && f->who == 0;
    }
    return FRONT_MENU;
  case 26:  /* PROCwa(1) and PROCwa(2) */
  case 27:
    lend(f, code == 27);
    go(f, GARAGE);
    return FRONT_MENU;
  case 4:   /* PROCla(1) and PROCla(2) */
  case 9:
    lend(f, code == 9);
    go(f, SERIES);
    return FRONT_MENU;
  case 22:  /* PROCua (line 1360) */
    go(f, SHOW);
    return FRONT_SHOW_KEYS;
  case 3:   /* PROCY(1, p%) and PROCY(2, p%) */
  case 8:
    return pick_control(f, code == 8, dir);
  case 0:   /* PROCka(1) and PROCka(2) */
  case 5:
    lend(f, code == 5);
    go(f, NAME);
    f->name[0] = '\0';
    return FRONT_MENU;
  case 1:   /* PROCO and PROCP for players 1 and 2 */
  case 2:
  case 6:
  case 7:
    lend(f, code >= 6);
    return file_screen(f, code == 2 || code == 7, 1);
  case 20:  /* a%(2,2) = FALSE: player 1 drives alone */
    if (f->who)
      front_swap(f);
    f->second = 0;
    return FRONT_SAVE;
  case 10:  /* PROCQ(TRUE) */
    return file_screen(f, 0, 0);
  case 11:  /* PROCma */
    return file_screen(f, 1, 0);
  case 16:  /* PROCQ(FALSE) */
    return FRONT_REPLAY;
  case 25:  /* PROCva */
    go(f, KILLER);
    if (f->killer == 0)
      f->killer = 1;
    return FRONT_MENU;
  case 30:  /* PROCza */
    go(f, OPTIONS);
    return FRONT_MENU;
  case 17:  /* PROCra: G% += p%, 1 to 4 */
    f->serial_speed = (f->serial_speed - 1 + dir + 4) % 4 + 1;
    return FRONT_MENU;
  case 31:  /* T% */
    f->drive = !f->drive;
    return FRONT_MENU;
  case 15:  /* PROCqa and PROCya: no serial link or players disk */
  case 29:
    return FRONT_MENU;
  default:  /* PROCta */
    return FRONT_QUIT;
  }
}

/* FNC (line 9630): the developers' names, which PROCeb greets for
 * PROCD(100)'s second (line 9660).
 */
static const char hiya[] = "Hiya ! How're things ?";

static const char *const developers[] =
{
  "TDP", "HUTCH", "BEW", "CHRISH", "MERYLR", "ANDYS", "SLAPPY", "WAINE", "TOD", "JACKS",
  "PEAL", "STEVEF", "SAMH", "NATD", "MATP", "EDDIEP", "SMARTDTP", "TP", "AH", "DOOOON"
};

/* FNC (lines 9570-9610): codes 48-122, | and ~ are typed, and a space
 * only when Aj% is FALSE (a driver's name).
 */
static int typable(int key, int space)
{
  return (key >= '0' && key <= 'z') || key == '|' || key == '~' || (space && key == ' ');
}

/* FNC (lines 9620-9640): PROCeb greets any name typed that is a developer's */
static void greet(struct front *f, const char *name)
{
  size_t i;

  for (i = 0; i < sizeof developers / sizeof developers[0]; i++)
    if (strcmp(name, developers[i]) == 0)
    {
      f->warn = hiya;
      f->warn_style = 1 + rand() % 4;   /* RND(4) */
    }
}

static int name_key(struct front *f, int key)
{
  size_t n;

  n = strlen(f->name);
  if (key == KEY_OK && n > 0)
    greet(f, f->name);
  if (key == KEY_DELETE && n > 0)
  {
    f->name[n - 1] = '\0';
  }
  else if (key == KEY_BACK && f->have)
  {
    go(f, MAIN);
  }
  else if (key == KEY_OK && n > 0 && game_cheat(&f->other, f->name))
  {
    /* PROCka (line 2780): no new driver, the border flashed */
    f->name[0] = '\0';
    if (f->have)
      go(f, MAIN);
    return FRONT_CHEAT;
  }
  else if (key == KEY_OK && n > 0)
  {
    game_new(&f->d, f->name);
    game_series(&f->d, f->series);
    f->have = 1;
    f->second = f->second || f->who;  /* PROCka(2): a%(2,2) = TRUE */
    go(f, MAIN);
    return FRONT_SAVE;
  }
  else if (typable(key, 1) && n < 9)    /* vj% = 9 (line 2660) */
  {
    f->name[n] = (char)key, f->name[n + 1] = '\0';
  }
  return FRONT_MENU;
}

/* FNy's file chosen to load: oj% - 1, the first when there are fewer
 * than 3
 */
static int chosen(const struct front *f)
{
  return f->row < f->listed ? f->row : 0;
}

/* PROCGa (line 15090) for driver k: PROCgb's Messages entry, or 0 */
static int story(const struct front *f, int k)
{
  const struct driver *d;

  d = k ? &f->other : &f->d;
  if (f->kind != GAME_RACE || (k && !f->two) || !(k ? f->r.advance2 : f->r.advance) || d->league != 5)
    return 0;
  if (d->track == 1)
    return 5;
  return (k ? f->r.place2 : f->r.place) == 0 ? 7 : 6;
}

/* a file's name, letters and digits only as it is part of a file name; to
 * load, FNy's choice (lines 9400-9460): up and down move it, any key
 * abandons when there are none
 */
static int video_key(struct front *f, int key)
{
  size_t n;

  if (!f->saving)
  {
    f->row = chosen(f);
    if (key == KEY_UP && f->row > 0)
      f->row--;
    if (key == KEY_DOWN && f->row < f->listed - 1)
      f->row++;
    if (key == KEY_OK && f->listed > 0)
      snprintf(f->file, sizeof f->file, "%s", f->list[f->row]);
    else if (key == KEY_BACK || f->listed == 0)
      f->file[0] = '\0', key = KEY_BACK;
    else
      return FRONT_MENU;
  }
  n = strlen(f->file);
  if (key == KEY_DELETE && n > 0)
  {
    f->file[n - 1] = '\0';
  }
  else if (key == KEY_BACK)
  {
    go(f, f->back);
  }
  else if (key == KEY_OK && n > 0)
  {
    go(f, f->back);
    if (f->saving)  /* FNC's file name (lines 7070 and 7400) */
      greet(f, f->file);
    if (f->drivers)
      return f->saving ? FRONT_SAVE_DRIVER : FRONT_LOAD_DRIVER;
    return f->saving ? FRONT_SAVE_VIDEO : FRONT_LOAD_VIDEO;
  }
  else if (typable(key, 0) && n < 8)    /* vj% = 8 (lines 7070 and 7400) */
  {
    f->file[n] = (char)key, f->file[n + 1] = '\0';
  }
  return FRONT_MENU;
}

/* PROCT's picture for player k: PROCM's og% or ng% (lines 5980-6140) */
static int shot(const struct front *f, int k)
{
  const struct result *r;
  int                  place;

  r = &f->r;
  if (!f->pictures || (f->kind != GAME_QUALIFY && f->kind != GAME_RACE))
    return 0;
  if (front_won(f))
    return 8; /* the championship won (line 12640) */
  if (r->incomplete)
    return 0; /* FNM ends the PROC before PROCT */
  if (r->suspended)
    return 4; /* line 6140 */
  place = k ? r->place2 : r->place;
  if (f->kind == GAME_QUALIFY ? place < 6 : place < 3)
    return f->kind == GAME_QUALIFY ? 2 : 5 + place;
  return (k ? r->crashed2 : r->crashed) ? 4 : 3;
}

/* A table follows PROCT's page in qualifying and a race (FNs) */
static int tabled(const struct front *f)
{
  return !f->r.incomplete && (f->kind == GAME_QUALIFY || f->kind == GAME_RACE);
}

static int screen_key(struct sr *g, struct front *f, int key)
{
  int                  p;
  const struct button *b;
  int                  n;
  int                  dir;

  if (f->screen == NAME)
    return name_key(f, key);
  if (f->screen == VIDEO)
    return video_key(f, key);
  p = key == KEY_SELECT ? -1 : key == KEY_ALL ? 0 : 1;  /* FNm's p% (lines 1060-1080) */
  if (front_button(key))
    key = KEY_OK;
  if (f->screen == PENALTY)   /* PROCh, line 11130 */
  {
    go(f, RESULTS);
    return FRONT_RESULTS;
  }
  if (f->screen == NOTICE)    /* PROCh, line 7330 */
  {
    go(f, f->back);
    return FRONT_MENU;
  }
  if (f->screen == SHOW)    /* PROCh, line 1910 */
  {
    go(f, MAIN);
    return FRONT_MENU;
  }
  if (f->screen == STORY)   /* PROCh, line 12580, then PROCGa for player 2 (line 4840) */
  {
    if (f->teller == 0 && story(f, 1))
    {
      f->teller = 1;
      return FRONT_MENU;
    }
    go(f, RESULTS);
    return FRONT_MENU;
  }
  if ((f->screen == INFO && f->starting) || f->screen == ADJUST)   /* PROCh: any key */
  {
    f->starting = 0;
    go(f, MAIN);
    return FRONT_START;
  }
  if (f->screen == INFO)
  {
    if (key == KEY_OK || key == KEY_BACK)
      go(f, PRACTICE);
    return FRONT_MENU;
  }
  if (f->screen == MAP)
    return map_key(g, f, key);
  if (f->screen == SERIES)  /* PROCla: each page until PROCg(60) ends */
  {
    if ((key == KEY_OK || key == KEY_BACK) && ++f->page > 2)
      go(f, MAIN);
    return FRONT_MENU;
  }
  if (f->screen == RESULTS)
  {
    if ((key == KEY_OK || key == KEY_BACK) && f->two && f->page == 0)
    {
      f->page = 1;    /* PROCh, then player 2's picture (line 6450) */
      if (shot(f, 1) != shot(f, 0))
        return FRONT_MENU;
    }
    if ((key == KEY_OK || key == KEY_BACK) && f->page < 2 && tabled(f))
    {
      f->page = 2;    /* PROCh, then FNs's table */
      return FRONT_MENU;
    }
    if (key == KEY_OK || key == KEY_BACK)
      go(f, MAIN);
    if (key == 's' || key == 'S')
      return file_screen(f, 1, 0);
    return key == 'r' || key == 'R' ? FRONT_REPLAY : FRONT_MENU;
  }
  b = buttons(f, &n);
  if (b != NULL)
  {
    if (f->screen == GARAGE && key == KEY_OK)
      return pick_garage(f, p);
    if (f->screen == GEARS && key == KEY_OK)
      return pick_gears(f, p);
    if (f->screen == OPTIONS && key == KEY_OK)
      return pick_options(f, p);
    if (key == KEY_OK)
      return f->screen == MAIN ? pick_main(f, p) : f->screen == PRACTICE ? pick_practice(f, p) : pick_killer(f);
    if (key == KEY_BACK && f->screen != MAIN)
    {
      dir = f->screen == GARAGE || f->screen == GEARS;
      go(f, f->screen == GEARS ? f->from : MAIN);
      return dir ? FRONT_SAVE : FRONT_MENU;
    }
    return FRONT_MENU;
  }
  n = rows(f->screen);
  if (key == KEY_UP || key == KEY_DOWN)
  {
    f->row = (f->row + (key == KEY_UP ? n - 1 : 1)) % n;
    return FRONT_MENU;
  }
  if (key == KEY_BACK || (key == KEY_OK && f->row == n - 1))
  {
    go(f, MAIN);
    return FRONT_MENU;
  }
  if (f->screen != KEYS || key != KEY_OK)
    return FRONT_MENU;
  if (f->row == BINDINGS)
  {
    go(f, SHOW);
    return FRONT_SHOW_KEYS;
  }
  f->bind = f->row;
  return FRONT_BIND;
}

/* a key, then the nearest shown button when the chosen one hides (the
 * original leaves the pointer over the gap)
 */
int front_key(struct sr *g, struct front *f, int key)
{
  const struct button *b;
  int                  r;
  int                  n;

  if (f->warn != NULL)  /* PROCg(30) */
  {
    f->warn = NULL;
    return FRONT_MENU;
  }
  r = screen_key(g, f, key);
  b = buttons(f, &n);
  if (b != NULL && hidden(f) >> f->row & 1)
    f->row = nearest(b, n, hidden(f), f->row);
  return r;
}

void front_hover(struct front *f, int x, int y)
{
  const struct button *b;
  int                  n;
  int                  i;

  b = buttons(f, &n);
  if (b == NULL || f->warn != NULL)
    return;
  i = hit(b, n, hidden(f), x, y);
  if (i >= 0)
    f->row = i;
}

int front_click(struct sr *g, struct front *f, int key, int x, int y)
{
  const struct button *b;
  int                  n;
  int                  i;

  b = buttons(f, &n);
  if ((b == NULL && f->screen != KEYS) || f->warn != NULL)
    return front_key(g, f, key);
  if (b != NULL)
    i = hit(b, n, hidden(f), x, y);
  else
    i = y >= 32 ? (y - 32) / 14 : -1;   /* front_draw's Keys rows */
  if (i < 0 || i >= (b != NULL ? n : rows(KEYS)))
    return FRONT_MENU;
  f->row = i;
  return front_key(g, f, key);
}

int front_won(const struct front *f)
{
  return story(f, 0) == 7 || story(f, 1) == 7;
}

int front_show_keys(const struct front *f)
{
  return f->screen != SHOW ? 0 : f->two ? 2 : 1;
}

int front_story(const struct front *f)
{
  return story(f, f->teller);
}

int front_telling(const struct front *f)
{
  return f->screen == STORY;
}

int front_faded(const struct front *f)
{
  return f->screen == NAME || f->screen == VIDEO;
}

int front_button(int key)
{
  return key == KEY_OK || key == KEY_SELECT || key == KEY_ALL;
}

int front_wait(const struct front *f)
{
  if (f->warn == hiya)
    return 1;
  if (f->warn != NULL || f->screen == ADJUST)
    return 30;
  return f->screen == SERIES ? 60 : f->screen == NOTICE ? 1 : 0;
}

int front_entry(const struct front *f)
{
  if (f->screen == PRACTICE || f->screen == MAP || f->screen == GEARS || f->screen == OPTIONS)
    return 1;
  if (f->screen == GARAGE)
    return 3;
  if (f->screen == SERIES)
    return 5;
  return f->screen == KILLER ? 6 : 0;
}

int front_u(const struct front *f)
{
  /* u%, how the main menu shows after this screen (line 830): 3 after New
   * Driver and the file panels, 4 after the notices, 6 after a race's
   * results (line 4720), 5 after the scrolls, otherwise 1 (the menus, the
   * garage, Configure Game, Track information and qualifying's results)
   */
  if (f->screen == MAIN)
    return 0;
  if (front_faded(f))
    return 3;
  if (f->screen == RESULTS && f->kind == GAME_RACE)
    return 6;
  if (f->screen == RESULTS && f->kind == GAME_QUALIFY)
    return 1;
  if (f->screen == RESULTS || f->screen == NOTICE || f->screen == SERIES)
    return 4;
  if (f->screen == STORY || f->screen == SHOW)
    return 5;
  return 1;
}

int front_typed(const struct front *f)
{
  return f->screen == RESULTS;
}

void front_tell(struct front *f)
{
  go(f, STORY);
}

int front_picture(const struct front *f)
{
  return f->screen != RESULTS || f->page == 2 ? 0 : shot(f, f->page);
}

int front_backdrop(const struct front *f)
{
  /* PROCMa(TRUE), PROCLa's FNk(FALSE) (line 10680), and PROCT's PROCXa
   * (line 6200) when there is no picture
   */
  return f->screen == INFO || f->screen == MAP || f->screen == ADJUST || f->screen == STORY || f->screen == SHOW || f->screen == NOTICE || (f->screen == RESULTS && front_picture(f) == 0);
}

void front_suspended(struct front *f, int renamed)
{
  f->back = f->screen;
  f->renamed = renamed;
  go(f, NOTICE);
}

void front_session_info(struct front *f)
{
  go(f, INFO);
  f->starting = 1;
}

int front_main(const struct front *f)
{
  return f->screen == MAIN;
}

int front_fnm(const struct front *f)
{
  switch (f->screen)
  {
  case MAIN:
    return 1;   /* PROCha, line 420 */
  case PRACTICE:
    return 2;   /* PROCna, line 3070 */
  case KILLER:
    return 3;   /* PROCva, line 3370 */
  case GARAGE:
  case GEARS:
    return 4;   /* PROCwa and PROCTa, lines 4990 and 5390 */
  case OPTIONS:
    return 5;   /* PROCza, line 15510 */
  case MAP:
    return 8;   /* PROCLa, line 10750 */
  default:
    return 0;
  }
}

void front_adjusted(struct front *f)
{
  go(f, ADJUST);
}

void front_results(struct front *f)
{
  f->teller = story(f, 0) == 0;
  go(f, f->r.penalty[0] || f->r.penalty[1] ? PENALTY : RESULTS);
}

/* Count a glyph: 0 when PROCa's typing has not reached it. */
static int typed(struct sr *g)
{
  g->letters++;
  return g->shown == 0 || g->letters < g->shown;
}

/* Text at pixel x, y in colour c in SRText's glyphs (which redefine ' '
 * to '~' as well as 128 to 255), each glyph's pixels recoloured; while
 * typing (g->shown) only the glyphs typed so far.
 */
static void put(struct sr  *g,
                uint8_t    *px,
                int         x,
                int         y,
                int         c,
                const char *s)
{
  int ch;
  int r;
  int b;

  for (; *s != '\0' && x <= FRONT_W - 8; s++, x += 8)
  {
    ch = (unsigned char)*s;
    if (ch < 32)
      continue;
    if (!typed(g))
      continue;
    for (r = 0; r < 8; r++)
      for (b = 0; b < 8; b++)
        if (g->text[ch][r] << b & 0x80)
          px[(y + r) * FRONT_W + x + b] = (uint8_t)c;
  }
}

/* PROCd's text: "#nn" sets the colour; centred when x < 0. A colour
 * below 0 is -c throughout, the codes skipped (a shadow). Gives the colour
 * it ends in.
 */
static int coded(struct sr  *g,
                 uint8_t    *px,
                 int         x,
                 int         y,
                 int         c,
                 const char *s)
{
  char        one[2];
  const char *p;
  int         n;

  for (p = s, n = 0; *p != '\0'; p++, n++)
    if (p[0] == '#' && isdigit((unsigned char)p[1]) && isdigit((unsigned char)p[2]))
      p += 2, n--;
  if (x < 0)
    x = (FRONT_W - 8 * n) / 2;
  one[1] = '\0';
  for (p = s; *p != '\0'; p++)
  {
    if (p[0] == '#' && isdigit((unsigned char)p[1]) && isdigit((unsigned char)p[2]))
    {
      if (c >= 0)
        c = (p[1] - '0') * 10 + p[2] - '0';
      p += 2;
      continue;
    }
    one[0] = *p;
    put(g, px, x, y, c < 0 ? -c : c, one);
    x += 8;
  }
  return c;
}

/* A string in memory up to a control character. */
static void text_at(struct sr *g, char *out, size_t size, uint32_t at)
{
  size_t i;

  for (i = 0; i + 1 < size && rd8(g, at + (uint32_t)i) >= ' '; i++)
    out[i] = (char)rd8(g, at + (uint32_t)i);
  out[i] = '\0';
}

/* FNf: a number cut (not rounded) to two decimals, as STR$ prints it */
static void decimals(char *out, size_t size, double v)
{
  char *dot;

  snprintf(out, size, "%.9g", v < 0.01 ? 0 : v);
  dot = strchr(out, '.');
  if (dot != NULL && strlen(dot) > 3)
    dot[3] = '\0';
}

/* A menu row: the highlighted one in yellow with a marker. */
static void row(struct sr          *g,
                uint8_t            *px,
                const struct front *f,
                int                 i,
                int                 y,
                const char         *s)
{
  put(g, px, 24, y, f->row == i ? YELLOW : WHITE, s);
  if (f->row == i)
    put(g, px, 12, y, YELLOW, ">");
}

/* A CR-terminated name of up to 15 characters in memory. */
static const char *name_at(struct sr *g, uint32_t at)
{
  int i;

  for (i = 0; i < 15 && rd8(g, at + (uint32_t)i) >= ' '; i++)
    g->name[i] = (char)rd8(g, at + (uint32_t)i);
  g->name[i] = '\0';
  return g->name;
}

static void box(uint8_t *px, int x, int y, int w, int h, int c)
{
  int i;
  int j;

  for (j = y; j < y + h; j++)
    for (i = x; i < x + w; i++)
      px[j * FRONT_W + i] = (uint8_t)c;
}

/* LINE x0, y0, x1, y1 in colour c, in OS units */
static void line(uint8_t *px, int x0, int y0, int x1, int y1, int c)
{
  int dx;
  int dy;
  int sx;
  int sy;
  int e;
  int e2;

  x0 >>= 2;
  x1 >>= 2;
  y0 = (1023 - y0) >> 2;
  y1 = (1023 - y1) >> 2;
  dx = abs(x1 - x0);
  dy = -abs(y1 - y0);
  sx = x0 < x1 ? 1 : -1;
  sy = y0 < y1 ? 1 : -1;
  e = dx + dy;
  for (;;)
  {
    if (x0 >= 0 && x0 < FRONT_W && y0 >= 0 && y0 < FRONT_H)
      px[y0 * FRONT_W + x0] = (uint8_t)c;
    if (x0 == x1 && y0 == y1)
      break;
    e2 = 2 * e;
    if (e2 >= dy)
      e += dy, x0 += sx;
    if (e2 <= dx)
      e += dx, y0 += sy;
  }
}

static uint32_t le32(const uint8_t *p)
{
  return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

/* OS_SpriteOp 34 (and CALL ia%'s double size for scale 2): Code.Icons'
 * mode 9 sprite `name` with its bottom left at OS units x, y. Pixels a
 * mask clears are left.
 */
static void sprite(struct sr  *g,
                   uint8_t    *px,
                   const char *name,
                   int         x,
                   int         y,
                   int         scale)
{
  const uint8_t *a;
  uint32_t       n;
  uint32_t       at;
  uint32_t       words;
  uint32_t       h;
  uint32_t       img;
  uint32_t       msk;
  uint32_t       cols;
  uint32_t       r;
  uint32_t       c;
  uint32_t       o;
  int            v;
  int            top;
  int            i;
  int            j;
  int            sx;
  int            sy;

  a = g->icons;
  n = le32(a);
  at = le32(a + 4) - 4;
  for (; n > 0 && at + 44 <= sizeof g->icons; n--, at += le32(a + at))
  {
    if (strncmp((const char *)a + at + 4, name, 12) != 0)
    {
      if (le32(a + at) == 0)
        return;
      continue;
    }
    words = le32(a + at + 16) + 1;
    h = le32(a + at + 20) + 1;
    cols = (words - 1) * 8 + (le32(a + at + 28) + 1) / 4;
    img = at + le32(a + at + 32);
    msk = at + le32(a + at + 36);
    if ((msk > img ? msk : img) + words * 4 * h > sizeof g->icons)
      return;
    top = ((1023 - y) >> 2) - ((int)h * scale - 1);
    for (r = 0; r < h; r++)
      for (c = 0; c < cols; c++)
      {
        o = r * words * 4 + c / 2;
        if (msk != img && (a[msk + o] >> (c & 1) * 4 & 15) == 0)
          continue;
        v = a[img + o] >> (c & 1) * 4 & 15;
        for (j = 0; j < scale; j++)
          for (i = 0; i < scale; i++)
          {
            sx = (x >> 2) + (int)c * scale + i;
            sy = top + (int)r * scale + j;
            if (sx >= 0 && sx < FRONT_W && sy >= 0 && sy < FRONT_H)
              px[sy * FRONT_W + sx] = (uint8_t)v;
          }
      }
    return;
  }
}

/* RECTANGLE x, y, w, h (an outline), OS units from the bottom left. */
static void outline(uint8_t *px, int x, int y, int w, int h, int c)
{
  int x0;
  int x1;
  int y0;
  int y1;
  int i;

  x0 = x >> 2;
  x1 = (x + w) >> 2;
  y0 = (1023 - y - h) >> 2;
  y1 = (1023 - y) >> 2;
  for (i = x0; i <= x1; i++)
    if (i >= 0 && i < FRONT_W)
    {
      if (y0 >= 0 && y0 < FRONT_H)
        px[y0 * FRONT_W + i] = (uint8_t)c;
      if (y1 >= 0 && y1 < FRONT_H)
        px[y1 * FRONT_W + i] = (uint8_t)c;
    }
  for (i = y0; i <= y1; i++)
    if (i >= 0 && i < FRONT_H)
    {
      if (x0 >= 0 && x0 < FRONT_W)
        px[i * FRONT_W + x0] = (uint8_t)c;
      if (x1 >= 0 && x1 < FRONT_W)
        px[i * FRONT_W + x1] = (uint8_t)c;
    }
}

/* PROCd's panel (lines 8730-8790) without text: style 1 filled with 0, 2
 * with 10, 3 with 6 and 4 with 3, centred on OS units cx, cy, in frames of
 * 9, 10, 11, 10 and 9 (style 2's 0, 1, 2, 1 and 0).
 */
static void panel(uint8_t *px, int style, int cx, int cy, int w, int h)
{
  static const int ring[5] = { 9, 10, 11, 10, 9 };
  static const int ring2[5] = { 0, 1, 2, 1, 0 };
  int              x;
  int              y;
  int              i;

  x = cx - w / 2;
  y = cy - h / 2;
  box(px, x >> 2, (1023 - y - h) >> 2, w >> 2, h >> 2, style == 1 ? 0 : style == 2 ? 10 : style == 4 ? 3 : 6);
  for (i = 0; i < 5; i++)
    outline(px, x - 4 * (i + 1), y - 4 * (i + 1), w + 8 * (i + 1), h + 8 * (i + 1), (style == 2 ? ring2 : ring)[i]);
}

/* &71880: glyph ch of the race's small font, 8 by 8 at &71A54 in its own
 * colours, ORed over the screen at picture pixel x, y.
 */
static void small_glyph(struct sr *g, uint8_t *px, int x, int y, int ch)
{
  uint32_t glyph;
  uint32_t word;
  int      r;
  int      c;

  glyph = 0x71A54u + (uint32_t)ch * 32;
  for (r = 0; r < 8; r++)
  {
    word = (uint32_t)rd32(g, glyph + (uint32_t)r * 4);
    for (c = 0; c < 8; c++)
      px[(y + r) * FRONT_W + x + c] |= (uint8_t)(word >> c * 4 & 15);
  }
}

/* PROCK (line 14710): s in the race's small font by Qc% (&71A24, which
 * takes 32 from each character and word-aligns the address, then &71880)
 * at picture pixel x, y.
 */
static void small(struct sr *g, uint8_t *px, int x, int y, const char *s)
{
  int ch;

  x &= ~7;
  for (; *s != '\0' && x <= FRONT_W - 8; s++, x += 8)
  {
    ch = (unsigned char)*s - 32;
    if (ch >= 0)
      small_glyph(g, px, x, y, ch);
  }
}

/* PROCX's label (line 2340), centred on PROCu's OS units x, y */
static void procx(struct sr *g, uint8_t *px, int x, int y, const char *s)
{
  small(g, px, ((x + 16 - 16 * (int)strlen(s)) >> 3) * 2, (1024 - (y + 4)) / 4, s);
}

/* The copyright line (lines 520-530, hb%) in the middle of the main menu's
 * background. PROCwa, PROCTa and PROCza (lines 4911, 5360 and 15310) draw
 * their panels over that background and so keep it.
 */
static void copyright(struct sr *g, uint8_t *px, const struct front *f)
{
  int n;
  int shown;

  n = g->letters;   /* PRINT, not PROCa: no typing */
  shown = g->shown;
  g->shown = 0;
  if (f->title == 0)
    put(g, px, 400 / 4, (1023 - 546) / 4, YELLOW, "\xF4\xF5\xF6\xF7\xF8\xF9\xFA\xFB\xE4\xE5\xE6\xE7\xEF\xF0\xF1");
  else
    put(g, px, 360 / 4, (1023 - 546) / 4, YELLOW, "\xF4\xF5\xF6\xF7\xF8\xF9\xFA\xF3\xDD\xDE\xDF\xE0\xE1\xE2\xE3\xF2\xEF\xF0\xF1");
  g->letters = n;
  g->shown = shown;
}

/* PROCOa (line 14860) with D% = 0 and Uo% = 1: model `type` turned by To%
 * drawn by Da% into bank 2 at (x, y - 40). The menu goes into bank 2 first
 * and comes back with the model over it.
 */
static void procoa(struct sr *g, uint8_t *px, int x, int y, int type, int to)
{
  const uint32_t bank = 0x1FF6000u;
  uint8_t *s;
  int i;

  s = screen_at(g, bank);
  for (i = 0; i < FRONT_W * FRONT_H / 2; i++)
    s[i] = (uint8_t)(px[2 * i] | px[2 * i + 1] << 4);
  y -= 40;
  race_model(g, (uint32_t)((int)bank + (x >> 5) * 4 + 160 * ((1024 - y) >> 2)), type, (to << 4) % 5760, 1);
  for (i = 0; i < FRONT_W * FRONT_H / 2; i++)
  {
    px[2 * i] = s[i] & 15;
    px[2 * i + 1] = s[i] >> 4;
  }
}

/* PROCv and PROCw (lines 15080 and 9160): GCOL 16,1's pattern (VDU 23,2,
 * 169,154...: 9 and 10 in a check), the copyright line on the main menu's
 * background and the SR1 sprite at the top; PROCd's
 * two panels, the top one style 1 on the main menu (line 550) and 3 on the
 * others; the buttons (PROCo, line 2220) with PROCf's digits, framed in 9,
 * the chosen one in 15 with its label (PROCX) at PROCu's 640, 238.
 */
static void grid(struct sr *g, uint8_t *px, const struct front *f)
{
  const struct button *b;
  const char          *name;
  const char          *label;
  const char          *chosen;
  char                 buf[24];
  char                 chosen_buf[24];
  int                  n;
  int                  tc;
  int                  s;
  int                  x;
  int                  y;
  int                  ch;
  int                  gx;
  int                  gy;
  int                  r;
  int                  c;
  int                  i;
  int                  j;

  b = buttons(f, &n);
  for (j = 0; j < FRONT_H; j++)
    for (i = 0; i < FRONT_W; i++)
      px[j * FRONT_W + i] = (uint8_t)((i + j) & 1 ? 10 : 9);
  if (f->screen == MAIN || f->screen == GARAGE || f->screen == GEARS || f->screen == OPTIONS)
    copyright(g, px, f);
  sprite(g, px, "sr1", 36, 764, 1);
  panel(px, f->screen == MAIN || f->screen == OPTIONS || f->screen == SERIES ? 1 : f->screen == GARAGE ? 4 : 3, 640,
        654, f->screen == MAIN || f->screen == OPTIONS || f->screen == SERIES ? 1180 : 1200, 156);
  if (f->screen == SERIES)  /* PROCla's (line 7480) */
    panel(px, 3, 640, 268, 1200, 500);
  else
    panel(px, 3, 640, 256, 1200, 470);
  chosen = "";
  for (i = 0; i < n; i++)
  {
    if (hidden(f) >> i & 1)
      continue;
    label = face(f, i, &name, &tc, buf, sizeof buf);
    if (i == f->row)
      chosen = strcpy(chosen_buf, label);
    button_at(&b[i], &x, &y);
    s = b[i].type == 2 ? 2 : 1;
    sprite(g, px, name, x, y, s);
    if (tc >= 0)    /* PROCf's narrow digit, then CALL ia% doubles it with the sprite */
    {
      ch = tc % 10 != 0 ? 167 + tc % 10 : 164;
      gx = (x + 48 * s) >> 2;
      gy = (1023 - y - (tc >= 10 ? 28 : 64) * s) >> 2;
      for (r = 0; r < 8 * s; r++)
        for (c = 0; c < 8 * s; c++)
          if (g->text[ch][r / s] << c / s & 0x80 && gy + r < FRONT_H && gx + c < FRONT_W)
            px[(gy + r) * FRONT_W + gx + c] = WHITE;
    }
    outline(px, x - 4, y - 4, button_size(b[i].type), button_size(b[i].type), f->row == i ? WHITE : 9);
  }
  /* PROCu: 640, 238; the garage's 660, 212, the gears' 640, 608 and the
   * options' 670, 64
   */
  x = f->screen == GARAGE ? 660 : f->screen == OPTIONS ? 670 : 640;
  y = f->screen == GARAGE ? 212 : f->screen == GEARS ? 608 : f->screen == OPTIONS ? 64 : 238;
  procx(g, px, x, y, chosen);
}

/* Text at OS units x, y (its top left, as VDU 5 prints it) */
static void os_put(struct sr  *g,
                   uint8_t    *px,
                   int         x,
                   int         y,
                   int         c,
                   const char *s)
{
  put(g, px, x >> 2, (1023 - y) >> 2, c, s);
}

/* PROCa's text (line 14170): a shadow in colour 9 (mode 13's 0) Rm% OS units round it
 * (shadowed: Rm% = 4, a pixel), at OS units x, y
 */
static void ringed(struct sr  *g,
                   uint8_t    *px,
                   int         x,
                   int         y,
                   int         c,
                   const char *s,
                   int         rm)
{
  int n;
  int i;
  int j;

  n = g->letters;   /* each letter typed with its shadow */
  for (j = -rm; j <= rm; j += 4)
    for (i = -rm; i <= rm; i += 4)
    {
      g->letters = n;
      os_put(g, px, x - i, y - j, c & FRONT_MODE13 ? FRONT_MODE13 : 9, s); /* ho% */
    }
  g->letters = n;
  os_put(g, px, x, y, c, s);
}

static void shadowed(struct sr  *g,
                     uint8_t    *px,
                     int         x,
                     int         y,
                     int         c,
                     const char *s)
{
  ringed(g, px, x, y, c, s, 4);
}

/* PROCf (line 12900): a at OS units x, y in SRText's narrow digits (167 + n,
 * 164 for 0), 20 apart and moved left by 8 a digit past the first, then
 * one decimal (after 132) if it has one and with pct a "%" (189)
 */
static void procf(struct sr *g,
                  uint8_t   *px,
                  int        pct,
                  int        x,
                  int        y,
                  double     a,
                  int        c)
{
  char ch[2];
  int  n;
  int  tenth;
  int  d;
  int  i;

  if (a < 0 || a > 10000)
    return;
  n = (int)a;
  tenth = (int)(a * 10) % 10;
  x -= a >= 100 ? 16 : a >= 10 ? 8 : 0;
  if (tenth != 0)
    x -= 16;
  ch[1] = '\0';
  for (d = 1000; d >= 1; d /= 10)
  {
    if (d > 1 && a < d)
      continue;
    i = n / d % 10;
    ch[0] = (char)(i != 0 ? 167 + i : 164);
    os_put(g, px, x, y, c, ch);
    x += 20;
  }
  if (tenth != 0)
  {
    ch[0] = (char)132;
    os_put(g, px, x, y, c, ch);
    x += 4;
    ch[0] = (char)(167 + tenth);
    os_put(g, px, x, y, c, ch);
    x += 20;
  }
  if (pct)
  {
    ch[0] = (char)189;
    os_put(g, px, x + 4, y, c, ch);
  }
}

/* PLOT 117 (VDU 25,117) in colour c: the parallelogram with corners a, b,
 * c and a + c - b, OS units.
 */
static void quad(uint8_t *px,
                 int      ax,
                 int      ay,
                 int      bx,
                 int      by,
                 int      cx,
                 int      cy,
                 int      c)
{
  int vx[4];
  int vy[4];
  int k;
  int x0;
  int x1;
  int y0;
  int y1;
  int i;
  int j;
  int x;
  int y;
  int cross;
  int sign;

  vx[0] = ax, vy[0] = ay, vx[1] = bx, vy[1] = by, vx[2] = cx, vy[2] = cy;
  vx[3] = ax + cx - bx, vy[3] = ay + cy - by;
  x0 = FRONT_W, x1 = 0, y0 = FRONT_H, y1 = 0;
  for (k = 0; k < 4; k++)
  {
    x0 = vx[k] / 4 < x0 ? vx[k] / 4 : x0;
    x1 = vx[k] / 4 + 1 > x1 ? vx[k] / 4 + 1 : x1;
    y0 = (1023 - vy[k]) / 4 < y0 ? (1023 - vy[k]) / 4 : y0;
    y1 = (1023 - vy[k]) / 4 + 1 > y1 ? (1023 - vy[k]) / 4 + 1 : y1;
  }
  for (j = y0 < 0 ? 0 : y0; j < y1 && j < FRONT_H; j++)
    for (i = x0 < 0 ? 0 : x0; i < x1 && i < FRONT_W; i++)
    {
      x = i * 4 + 2;
      y = 1023 - (j * 4 + 2);
      sign = 0;
      for (k = 0; k < 4; k++)
      {
        cross = (vx[(k + 1) & 3] - vx[k]) * (y - vy[k]) - (vy[(k + 1) & 3] - vy[k]) * (x - vx[k]);
        if (cross != 0 && sign != 0 && (cross > 0) != (sign > 0))
          break;
        if (cross != 0)
          sign = cross;
      }
      if (k == 4)
        px[j * FRONT_W + i] = (uint8_t)c;
    }
}

/* PROCG (line 5190) with bf% TRUE: a bar of height k at OS units x, y
 * from the top down, a band at a time, each in two colours a side and
 * slanted: lo to 80 (or 1), mid to 140 (or 2) and hi above, with lines in
 * colour 9 down its middle and along its top. The first band has an
 * arrowhead in colour top over a patch of 6, and with number PROCf's k / 2
 * and "%" over it.
 */
static void bar(struct sr *g,
                uint8_t   *px,
                int        x,
                int        y,
                int        k,
                int        step,
                int        top,
                const int  c[6],
                int        number)
{
  int lo;
  int hi;
  int first;
  int base;
  int i;

  lo = step ? 1 : 80;
  hi = step ? 2 : 140;
  first = 1;
  do
  {
    if (first)
    {
      quad(px, x + 4, y + k + 20, x + 4, y + k - 16, x + 104, y + k - 16, 6);
      quad(px, x + 54, y + k, x + 4, y + k - 16, x + 54, y + k - 32, top);
    }
    base = k > hi ? hi : k > lo ? lo : 0;
    i = k > hi ? 2 : k > lo ? 1 : 0;
    quad(px, x + 54, y + k - 32, x + 4, y + k - 16, x + 4, y + base - 16, c[i * 2]);
    quad(px, x + 54, y + k - 32, x + 54, y + base - 32, x + 104, y + base - 16, c[i * 2 + 1]);
    line(px, x + 54, y + k - 32, x + 54, y + base - 32, 9);
    line(px, x + 54, y + k - 32, x + 4, y + k - 16, 9);
    line(px, x + 54, y + k - 32, x + 104, y + k - 16, 9);
    if (first && number)
      procf(g, px, 1, x + 32, y + k + 8, k / 2, WHITE);
    k = k < lo ? -1 : k < hi ? lo - 1 : hi - 1;
    first = 0;
  }
  while (k != -1);
}

/* PROCPa (line 12870) with Rm% TRUE: the big font's glyphs s[0] to
 * s[n - 1] (&73B78, its table at &73AB4: 16 rows of an AND and an OR word
 * pair) from OS units x, y, 32 pixels apart, each doubled by CALL ia% from
 * its bottom left at y - 64.
 */
static void big(struct sr     *g,
                uint8_t       *px,
                int            x,
                int            y,
                const uint8_t *s,
                int            n)
{
  uint32_t glyph;
  uint32_t a;
  uint32_t o;
  int      t;
  int      left;
  int      top;
  int      r;
  int      c;
  int      j;
  int      i;
  int      sx;
  int      sy;
  uint8_t *p;

  for (t = 0; t < n; t++)
  {
    glyph = (uint32_t)rd32(g, 0x73AB4u + (uint32_t)s[t] * 8);
    left = (x / 8 + 16 * t) * 2;
    top = ((1023 - (y - 64)) >> 2) - 31;
    for (r = 0; r < 16; r++)
      for (c = 0; c < 16; c++)
      {
        a = (uint32_t)rd32(g, glyph + (uint32_t)(r * 16 + c / 8 * 8)) >> (c & 7) * 4 & 15;
        o = (uint32_t)rd32(g, glyph + (uint32_t)(r * 16 + c / 8 * 8 + 4)) >> (c & 7) * 4 & 15;
        for (j = 0; j < 2; j++)
          for (i = 0; i < 2; i++)
          {
            sx = left + c * 2 + i;
            sy = top + r * 2 + j;
            if (sx < 0 || sx >= FRONT_W || sy < 0 || sy >= FRONT_H)
              continue;
            p = &px[sy * FRONT_W + sx];
            *p = (uint8_t)((*p & a) | o);
          }
      }
  }
}

/* FNL (line 12790): v's last 5 digits into s, no leading zeros, at least
 * one. Returns how many.
 */
static int fnl(uint8_t s[5], int32_t v)
{
  int n;
  int i;

  for (i = 4; i >= 0; i--, v /= 10)
    s[i] = (uint8_t)(v % 10);
  for (n = 5; n > 1 && s[0] == 0; n--)
    memmove(s, s + 1, 4);
  return n;
}

/* PROCwa's player sprite, money (PROCPa) and bars (lines 4950-4980) */
static void garage(struct sr *g, uint8_t *px, const struct front *f)
{
  static const int c[5][6] =
  {
    { 7, 8, 0, 1, 1, 2 }, { 7, 8, 3, 4, 4, 5 }, { 0, 2, 6, 7, 7, 8 }, { 0, 2, 0, 2, 0, 2 }, { 7, 8, 7, 8, 7, 8 }
  };
  static const uint8_t cr = 18;   /* ua%?0 = 18 */
  uint8_t s[5];

  sprite(g, px, f->who ? "newplayer2" : "newplayer1", 64, 584, 2);
  box(px, 280 >> 2, (1023 - 734) >> 2, 916 >> 2, 154 >> 2, 3);
  big(g, px, 704 - 256, 648, &cr, 1);
  big(g, px, 704 - 128, 648, s, fnl(s, f->d.money));
  bar(g, px, 72, 272, (int)f->d.grip, 0, 0, c[0], 1);
  bar(g, px, 272, 272, (int)f->d.engine * 200 / 300, 0, 3, c[1], 1);
  bar(g, px, 472, 272, (int)f->d.nitro * 2, 0, 7, c[2], 1);
  bar(g, px, 672, 264, (int)f->d.turbo * 200, 1, 12, c[3], 0);
  bar(g, px, 872, 264, (int)f->d.scanner * 200, 1, 12, c[4], 0);
}

/* FNq (lines 7730-7990) with ci% TRUE and di% 0, over the origin 164,
 * 64 + ai: the time axis (seconds, 15 at the whole ones and 2 between),
 * the speed axis (mph, 15 with 2 at the labels and 230-250), their glyph
 * labels, ki%'s two runs from a standing start drawn each 12 steps (full
 * nitro in 2 and "Full", a boost each fourth step in 5 and "1/3 Full")
 * and lines in 8 from the steps where the first reaches 60 and 120 mph
 * (N%!36 and N%!40). With bi% TRUE (lines 8010-8050) each run's 0-60 and
 * 0-120 times in seconds and top speed (130 * N%!0 / 81731) go beside the
 * graph, the first's in 2 and the second's in 5 and 192 lower.
 */
static void fnq(struct sr    *g,
                uint8_t      *px,
                const int32_t gear[4],
                int32_t       engine,
                int           ai,
                int           bi)
{
  static const char *const label[3] = { "\xC0\xC1", "\xC0\xC2\xC3", "\xC6\xC7\xC8\xC9" };
  int32_t n[GEAR_WORDS];
  int32_t v[GEAR_STEPS];
  int32_t at[2][3];
  int     ox;
  int     oy;
  int     c;
  int     i;
  int     j;
  int     run;
  int     x;
  int     y;

  ox = 164;
  oy = 64 + ai;
  for (i = 40; i <= 356; i += 40)
  {
    line(px, ox + 2 * i, oy, ox + 2 * i, oy + 24, WHITE);
    procf(g, px, 0, ox + 2 * i - 8, oy - 12, i / 10, WHITE);
  }
  procf(g, px, 0, ox, oy - 12, 0, WHITE);
  for (i = 0; i <= 356; i += 40)
    for (j = 10; j <= 30; j += 10)
      line(px, ox + 2 * (i + j), oy, ox + 2 * (i + j), oy + 12, 2);
  line(px, ox, oy, ox, oy + 12, 2);
  shadowed(g, px, ox + 680, oy - 8, 12, "\xD9\xDA");
  c = WHITE;
  for (i = 0; i <= 26; i++)
  {
    if (i == 0 || i == 6 || i == 12 || i == 15 || i == 20 || i == 22 || i == 26)
    {
      procf(g, px, 0, ox - 64, oy + 16 * i + 8, i * 10, c);  /* in the last line's colour */
      c = 2;
    }
    else
    {
      c = i >= 23 && i <= 25 ? 2 : WHITE;
    }
    line(px, ox - 16, oy + 16 * i, ox, oy + 16 * i, c);
  }
  line(px, ox - 16, oy, ox + 640, oy, 3);
  line(px, ox - 16, oy, ox - 16, oy + 352, 3);
  shadowed(g, px, ox + 20, oy + 428, 12, "\xD7\xD8");
  for (run = 0; run < 2; run++)
  {
    memset(n, 0, sizeof n);
    n[2] = (int32_t)(engine / 100.0 * 65536);
    n[3] = run == 0;
    for (i = 0; i < 4; i++)
      n[4 + i] = (int32_t)(gear[i] * 628.7);
    game_gear_test(n, v);
    at[run][0] = n[9];
    at[run][1] = n[10];
    at[run][2] = n[0];
    c = run == 0 ? 2 : 5;
    x = 4;
    y = 32;
    for (i = 0; i <= 384; i += 12)
    {
      if (v[i] > 32 && v[i] < 428)
      {
        line(px, ox + x, oy + y, ox + 2 * i, oy + v[i], c);
        x = 2 * i;
        y = v[i];
      }
    }
    if (v[384] <= 396 && run == 0)
    {
      os_put(g, px, ox + 700, oy + v[384] + 32, c, "\x80\x81\x82");
    }
    else if (v[384] <= 396)
    {
      os_put(g, px, ox + 670, oy + v[384] + 40, c, "\x83");
      os_put(g, px, ox + 706, oy + v[384] + 32, c, "\x80\x81\x82");
    }
  }
  for (i = 0; i < 2; i++)
  {
    if (at[0][i] != -1)
    {
      line(px, ox + 2 * at[0][i], oy + 32, ox + 2 * at[0][i], oy + 96 + 96 * i, 8);
      line(px, ox + 2 * at[0][i], oy + 96 + 96 * i, ox + 770, oy + 96 + 96 * i, 8);
    }
  }
  if (!bi)
    return;
  for (run = 0; run < 2; run++)
  {
    c = run == 0 ? 2 : 5;
    y = oy - 192 * run;   /* ORIGIN 164 + `h%, ai% - 128 */
    for (i = 0; i < 3; i++)
    {
      if (i < 2 && at[run][i] == -1)
        continue;
      ringed(g, px, ox + 780, y + 400 - 50 * i, 4, label[i], 0);
      procf(g, px, 0, ox + 956, y + 400 - 50 * i,
            i < 2 ? at[run][i] / 10.0 : 130.0 * at[run][2] / 81731, c);
      if (i < 2)
        ringed(g, px, ox + 1010, y + 400 - 50 * i, 4, "\xC4\xC5", 0);
      else
        ringed(g, px, ox + 1014, y + 304, 4, "\xD7\xD8", 0);
    }
  }
}

/* PROCTa's (line 5360): FNq, PROCUa's markers for the change speeds (line
 * 5750) and the money (PROCa at 946, 56).
 */
static void gears(struct sr *g, uint8_t *px, const struct front *f)
{
  char text[24];
  int  i;
  int  k;
  int  y;

  fnq(g, px, f->d.gear, f->d.engine, 0, 1);
  box(px, 48 >> 2, (1023 - 468) >> 2, 32 >> 2, 420 >> 2, 6);
  for (i = 0; i < 4; i++)
  {
    y = (int)(1.6 * f->d.gear[i]) + 48;
    for (k = 0; k < 8; k++)
      box(px, 48 >> 2, ((1023 - y - 32) >> 2) + k, k < 4 ? k * 2 + 1 : (7 - k) * 2 + 1, 1, 2 + i * 3);
    procf(g, px, 0, 48, y + 28, i + 2, 9);
    box(px, (348 + i * 198) >> 2, (1023 - 704) >> 2, 72 >> 2, 32 >> 2, 6);
    procf(g, px, 0, 348 + i * 198 + 24, 700, f->d.gear[i], 2 + i * 3);
  }
  snprintf(text, sizeof text, "\xA3 %ld", (long)f->d.money);
  shadowed(g, px, 946, 56, 5, text);
}

/* PROCza's PROCa labels (lines 15490-15510), shadowed in 9: 15 when on,
 * 0 when off; Select Music 15 and Graphics Detail 8.
 */
static void options(struct sr *g, uint8_t *px, const struct front *f)
{
  shadowed(g, px, 240, 460, f->save_status ? WHITE : 0, "Save Status");
  shadowed(g, px, 848, 460, f->pictures ? WHITE : 0, "Pictures");
  shadowed(g, px, 240, 380, f->menu_music ? WHITE : 0, "Menu Music");
  shadowed(g, px, 848, 380, f->speaker ? WHITE : 0, "Speaker");
  shadowed(g, px, 240, 300, f->drive_music ? WHITE : 0, "Driving Music");
  shadowed(g, px, 848, 300, f->fast ? WHITE : 0, "Fast Menu");
  shadowed(g, px, 240, 220, WHITE, "Select Music");
  shadowed(g, px, 848, 220, f->sound_fx ? WHITE : 0, "Toggle FX");
  shadowed(g, px, 240, 140, 8, "Graphics Detail");
  shadowed(g, px, 848, 140, f->car_detail ? WHITE : 0, "Car Detail");
}

/* PROCha's title in SRText's glyphs (line 530), its clock (line 770) with
 * its hands from TIME$ (line 820), and the driver's name (line 590)
 */
static void main_menu(struct sr *g, uint8_t *px, const struct front *f)
{
  time_t     now;
  struct tm *tm;
  double     s;
  double     o;
  int        k;

  sprite(g, px, "clock", 20 + 9 * 100 - 50, 16 + 896 - 11 * 80, 1);
  now = time(NULL);
  tm  = localtime(&now);
  if (tm != NULL)
  {
    s = (tm->tm_hour + tm->tm_min / 60.0) / 12 * 6.283185307179586;
    o = tm->tm_min / 60.0 * 6.283185307179586;
    line(px, 940, 102, (int)(sin(s) * 24) + 940, (int)(cos(s) * 24) + 102, WHITE);
    line(px, 940, 102, (int)(sin(o) * 36) + 940, (int)(cos(o) * 36) + 102, YELLOW);
  }
  /* lines 580-610: "1\x89" with PROCa's Rm% = 8, each name with 4 */
  for (k = 0; k <= f->second; k++)
  {
    ringed(g, px, 60, 430 - k * 100, k ? 8 : RED, k ? "\xFE\x89" : "\xFD\x89", 8);
    shadowed(g, px, 150, 430 - k * 100, k ? 8 : RED, k == f->who ? f->d.name : f->other.name);
  }
}

/* FNf: at most two decimals, cut off. */
static void decimal(char *out, size_t n, int32_t hundredths)
{
  snprintf(out, n, "%ld.%02ld", (long)(hundredths / 100), (long)(hundredths % 100));
  if (out[strlen(out) - 1] == '0')
    out[strlen(out) - 1] = '\0';
  if (out[strlen(out) - 1] == '0')
    out[strlen(out) - 2] = '\0';
}

/* PROCa under PROCk(sx, sy) (line 9720): s in letters sx by sy pixels
 * with its top left at OS units x, y, shadowed rm pixels round in 9
 */
static void enlarged(struct sr  *g,
                     uint8_t    *px,
                     int         x,
                     int         y,
                     int         c,
                     const char *s,
                     int         sx,
                     int         sy,
                     int         rm)
{
  uint8_t t[8 * FRONT_W];
  int     w;
  int     k;
  int     dx;
  int     dy;
  int     i;
  int     j;

  x >>= 2;
  y = (1023 - y) >> 2;
  memset(t, 0, sizeof t);
  put(g, t, 0, 0, 1, s);
  w = 2 * rm + 1;
  for (k = 0; k <= w * w; k++)  /* the shadow's places, then the text */
  {
    dx = k < w * w ? k % w - rm : 0;
    dy = k < w * w ? k / w - rm : 0;
    for (j = 0; j < sy; j++)
      for (i = 0; i < sx * (int)strlen(s) && i / sx * 8 < FRONT_W; i++)
        if (t[j * 8 / sy * FRONT_W + i / sx * 8 + i % sx * 8 / sx] && x + i + dx >= 0 && x + i + dx < FRONT_W &&
            y + j + dy >= 0 && y + j + dy < FRONT_H)
          px[(y + j + dy) * FRONT_W + x + i + dx] = (uint8_t)(k < w * w ? 9 : c);
  }
}

/* PROCa with PROCk(16, 16, 16, 16): s at twice the size, centred on OS
 * units 640 with its top at y, shadowed a pixel round in 9
 */
static void titled(struct sr *g, uint8_t *px, int y, int c, const char *s)
{
  enlarged(g, px, 640 - 32 * (int)strlen(s), y, c, s, 16, 16, 1);
}

/* FNr(n, FALSE) (line 11160): 1st to 6th, the digit and SRText's suffix */
static const char *const place[6] = { "\xA8\x8D", "\xA9\x8E", "\xAA\x8F", "\xAB\x8C", "\xAC\x8C", "\xAD\x8C" };

static void centred(struct sr  *g,
                    uint8_t    *px,
                    int         x,
                    int         y,
                    int         c,
                    const char *s);

/* PROCla (lines 7480-7630): series 1 to 9 a row of the 17 tracks (i%())
 * coloured by league, brighter for the series driven, each shadowed in 9;
 * the tracks reached marked in 9, the one reached with QPOINT, or RPOINT
 * once qualified, and the grid place to its right; BSPR for sabotage
 */
static void series(struct sr *g, uint8_t *px, const struct front *f)
{
  static const int x[17] = { 128, 160, 192, 224, 320, 352, 384, 416, 512, 544, 576, 608, 704, 736, 768, 800, 864 };
  static const int now[5] = { RED, GREEN, 8, WHITE, WHITE };
  static const int then[5] = { 0, 3, BLUE, YELLOW, GREY };
  const struct driver *d;
  int32_t s[5];
  char    league[5];
  const int *c;
  int        n;
  int        y;
  int        at;
  int        t;
  int        u;

  d = &f->d;
  titled(g, px, 680, WHITE, "RACE SERIES TABLE");
  for (n = 1; n <= 9; n++)
  {
    s[0] = 1;   /* the series the port has not: league 1, track 1 */
    s[1] = 1;
    s[3] = 0;
    if (n <= 2)
      game_season(d, n, s);
    c = n == d->series ? now : then;
    y = 454 - n * 44;
    procf(g, px, 0, 64, y, n, n == d->series ? WHITE : YELLOW);
    at = (s[0] - 1) * 4 + s[1];
    for (t = 1; t <= 17; t++)
    {
      box(px, (x[t - 1] + 8) >> 2, (1023 - y + 8) >> 2, 8, 7, 9);
      box(px, x[t - 1] >> 2, (1023 - y) >> 2, 8, 7, c[(t - 1) / 4]);
      outline(px, x[t - 1], y - 28, 32, 28, 9);
      if (t <= at)
        box(px, (x[t - 1] + 12) >> 2, (1023 - y + 8) >> 2, 2, 3, 9);
    }
    if (s[3])
      centred(g, px, 1080, y, c[4], s[2] == 0 ? "\x90\x91\x92\x93\x94\x95" : s[2] > 0 && s[2] < 6 ? place[s[2]] : "\x96\x97\x98\x99");
    if (d->sabotage && n == d->series)
      sprite(g, px, "bspr", 934, y - 32, 1);
    sprite(g, px, s[3] ? "rpoint" : "qpoint", x[at - 1], y - 6, 1);
  }
  for (u = 0; u < 4; u++)   /* "LEAGUE n" in SRText */
  {
    snprintf(league, sizeof league, "\x91\xA6\xA7%c", 168 + u);
    os_put(g, px, 140 + u * 192, 496, WHITE, league);
  }
}

/* PROCla's pages of driver statistics (lines 7640-7710), seven a page,
 * over the series table's backdrop with a style 3 title panel
 */
static void stats(struct sr           *g,
                  uint8_t             *px,
                  const struct driver *d,
                  int                  page)
{
  static const char *const label[14] =
  {
    "Total driving time", "Total distance driven", "Total no. of crashes", "Highest Average Speed",
    "Practice Sessions", "Qualify  Sessions", "Race     Sessions", "Pole Position Qualifies",
    "Race 1st Places", "Race 2nd Places", "Race 3rd Places", "Killer Games Played", "Killer Games Won",
    "Killer Win Percentage"
  };
  static const int colour[14] = { 15, 15, 2, 5, 12, 12, 12, 13, 13, 13, 13, 5, 5, 2 };
  static const int at[7]      = { 450, 400, 350, 300, 200, 150, 100 };
  int32_t          v[14];
  char             num[16];
  char             line[48];
  int              i;

  panel(px, 3, 640, 654, 1180, 156);
  titled(g, px, 680, YELLOW, "DRIVER STATISTICS");
  v[0] = d->time;
  v[1] = d->distance;
  v[2] = d->crashes;
  v[3] = d->speed;
  v[4] = d->practices;
  v[5] = d->qualifies;
  v[6] = d->races;
  v[7] = d->poles;
  v[8] = d->places[0];
  v[9] = d->places[1];
  v[10] = d->places[2];
  v[11] = d->killers;
  v[12] = d->killer_wins;
  v[13] = d->killers > 0 ? (int32_t)((double)d->killer_wins / d->killers * 10000) : 0;
  for (i = page == 1 ? 0 : 7; i < (page == 1 ? 7 : d->killers > 0 ? 14 : 12); i++)
  {
    if (i == 0 && v[0] >= 36000)  /* FNn */
      snprintf(num, sizeof num, "%ld:%02ld:%02ld.%ld", (long)(v[0] / 36000), (long)(v[0] / 600 % 60),
               (long)(v[0] / 10 % 60), (long)(v[0] % 10));
    else if (i == 0)
      snprintf(num, sizeof num, "%02ld:%02ld.%ld", (long)(v[0] / 600 % 60), (long)(v[0] / 10 % 60),
               (long)(v[0] % 10));
    else if (i == 1 || i == 3 || i == 13)
      decimal(num, sizeof num, v[i]);
    else
      snprintf(num, sizeof num, "%ld", (long)v[i]);
    snprintf(line, sizeof line, "%-24s\x89 %s%s", label[i], num, i == 1 ? " M" : i == 3 ? " Mph" : i == 13 ? "%" : "");
    shadowed(g, px, 64, at[i % 7], colour[i], line);
  }
}

void front_scroll(struct sr *g, uint8_t *px, int entry, int32_t up)
{
  uint8_t  top[8 * FRONT_W];
  uint32_t p;
  int32_t  y;
  int      n;
  int      x;
  int      i;
  int      ch;

  memcpy(top, px, sizeof top);  /* Zb% draws no glyph rows into the top 0x500 bytes */
  p = 0x6C254u + (uint32_t)rd32(g, 0x6C254u + (uint32_t)entry * 4);
  for (; rd8(g, p) != 0xFF; p += 3 + (uint32_t)n)
  {
    n = rd8(g, p + 2);
    y = rd8(g, p) * 8 - up;
    if (y < 0 || y >= 0xF6)
      continue;
    x = rd8(g, p + 1) * 2;    /* &717D8: the bytes are glyphs, as hud.c's message */
    for (i = 0; i < n && x <= FRONT_W - 8; i++, x += 8)
    {
      ch = rd8(g, p + 3 + (uint32_t)i);
      if (g->build == SR_BUILD_1994 && entry >= 4)
        ch -= 3;  /* entries 4-7 use the 1994 Messages file's older glyph numbering */
      small_glyph(g, px, x, y, ch);
    }
  }
  memcpy(px, top, sizeof top);
}

int front_browse_hover(int *chosen, int slot, int x, int y)
{
  int i;

  i = hit(browse_button, N(browse_button), browse_hidden(slot), x, y);
  if (i >= 0)
    *chosen = i;
  return i;
}

int front_browse_click(int *chosen, int slot, int x, int y)
{
  if (front_browse_hover(chosen, slot, x, y) < 0)
    return 0;
  return front_browse_key(chosen, slot, KEY_OK);
}

int front_browse_key(int *chosen, int slot, int key)
{
  static const int act[] = { KEY_LEFT, KEY_RIGHT, 'i', 'a', 'p', KEY_OK };
  int              k;

  if (key == KEY_LEFT || key == KEY_RIGHT || key == KEY_UP || key == KEY_DOWN)
    return 0;   /* FNm's pointer moves (runimage's arrows) */
  if (key != KEY_OK)
    return key;
  k = act[*chosen];
  if (k == KEY_LEFT || k == KEY_RIGHT)  /* off Previous or Next once it hides at the new slot */
  {
    slot += k == KEY_RIGHT ? 1 : -1;
    if (browse_hidden(slot) >> *chosen & 1)
      *chosen = nearest(browse_button, N(browse_button), browse_hidden(slot), *chosen);
  }
  return k;
}

/* PROCa(x, y, c, s, TRUE, ..., 4): shadowed and centred on OS units x */
static void centred(struct sr  *g,
                    uint8_t    *px,
                    int         x,
                    int         y,
                    int         c,
                    const char *s)
{
  shadowed(g, px, x - 16 * (int)strlen(s), y, c, s);
}

/* MOVE x0, y: PLOT 21, x1, y: a dotted line, every other pixel */
static void dotted(uint8_t *px, int x0, int x1, int y, int c)
{
  int i;

  for (i = x0 >> 2; i <= x1 >> 2; i += 2)
    px[((1023 - y) >> 2) * FRONT_W + i] = (uint8_t)c;
}

/* Lines 13350-13370: the browser's panel and buttons, framed in 9 but for
 * chosen in 15 (-1 for none)
 */
static void browse_buttons(struct sr *g, uint8_t *px, int slot, int chosen)
{
  int x;
  int y;
  int i;

  panel(px, 3, 640, 248, 900, 64);
  for (i = 0; i < N(browse_button); i++)
  {
    if (browse_hidden(slot) >> i & 1)
      continue;
    button_at(&browse_button[i], &x, &y);
    sprite(g, px, browse_button[i].sprite, x, y, 2);
    outline(px, x - 4, y - 4, button_size(2), button_size(2), i == chosen ? WHITE : 9);
  }
}

void front_browse(struct sr  *g,
                  uint8_t    *px,
                  const char *name,
                  int         slot,
                  int         rating,
                  const char *word,
                  int         chosen)
{
  const char *label;
  char        line[48];

  snprintf(line, sizeof line, "Entrant \x89 %s", name);  /* lines 13380-13390 */
  centred(g, px, 640, 736, 12, line);
  snprintf(line, sizeof line, "POSITION %s", place[slot]);
  centred(g, px, 640, 420, 15, line);
  snprintf(line, sizeof line, "RATING \x89 %d (%s)", rating, word);
  centred(g, px, 640, 370, 4, line);
  browse_buttons(g, px, slot, chosen);
  label = browse_button[chosen].label;   /* PROCu(640, 256) */
  procx(g, px, 640, 256, label);
}

void front_entrants(struct sr           *g,
                    uint8_t             *px,
                    const struct driver *d,
                    const struct driver *d2,
                    int                  league,
                    int                  track,
                    int                  player,
                    int                  player2,
                    int                  who)
{
  /* l%() (line 14410): where each grid slot's car is in the view */
  static const int car[6][2] = { {602, 598}, {702, 596}, {554, 598}, {782, 604}, {458, 600}, {924, 450} };
  char             title[48];
  char             text[49];
  int32_t          s[6][STATS];
  int32_t          best_engine;
  int32_t          best_grip;
  int              i;
  int              j;
  int              y;

  for (j = (1023 - 12 - 260) >> 2; j <= (1023 - 12) >> 2; j++)  /* GCOL16,1: ECF pattern 1 */
    for (i = 48 >> 2; i <= (48 + 1216) >> 2; i++)
      px[j * FRONT_W + i] = (uint8_t)((i + j) & 1 ? 10 : 9);
  outline(px, 48, 12, 1216, 260, 9);
  box(px, 32 >> 2, (1023 - 28 - 260) >> 2, (1216 >> 2) + 1, (260 >> 2) + 1, 3);
  outline(px, 32, 28, 1216, 260, 9);
  panel(px, 1, 640, 900, 1064, 96);
  best_engine = -1;
  best_grip = -1;
  for (i = 0; i < 6; i++)   /* u and v: the best engine / 3 and tyres / 2 */
  {
    game_stats(g, i == player2 ? d2 : d, i, i == player2 ? i : player, s[i]);
    if (s[i][0] / 3 > best_engine)
      best_engine = s[i][0] / 3;
    if (s[i][1] / 2 > best_grip)
      best_grip = s[i][1] / 2;
  }
  text_at(g, text, sizeof text, 0x5A84Cu + 24);
  snprintf(title, sizeof title, "Track \x89 %s", text);  /* lines 13910-13940 */
  centred(g, px, 640, 916, 12, title);
  shadowed(g, px, 296, 520, 8, "Comp Rating");
  line(px, 312, 472, 312, 300, 8);
  shadowed(g, px, 394, 460, 12, "Engine");
  line(px, 410, 412, 410, 300, 12);
  shadowed(g, px, 96, 460, 2, "Best");
  dotted(px, 244, 378, 444, 9);
  shadowed(g, px, 512, 400, 5, "Tyres");
  line(px, 528, 352, 528, 300, 5);
  shadowed(g, px, 96, 400, 1, "Best");
  dotted(px, 244, 496, 384, 9);
  shadowed(g, px, 632, 340, 15, "Nitro");
  shadowed(g, px, 100, 340, 0, "MBoost");
  dotted(px, 316, 616, 324, 9);
  for (i = 0; i < 6; i++)   /* lines 13950-14010 */
  {
    y = 260 - 36 * i;
    shadowed(g, px, 64, y, 15, place[i]);
    procf(g, px, 0, 300, y, game_rating(g, i == player2 ? d2 : d, league, track, i, i == player2 ? i : player), 8);
    procf(g, px, 1, 390, y, s[i][0] / 3, s[i][0] / 3 >= best_engine ? 2 : 12);
    procf(g, px, 1, 520, y, s[i][1] / 2, s[i][1] / 2 >= best_grip ? 2 : 5);
    procf(g, px, 0, 640, y, s[i][2], s[i][3] == 1 ? 2 : 15);
    centred(g, px, 960, y, 15, game_entrant(g, i == player2 ? d2 : d, league, track, i, i == player2 ? i : player));
    if (i == player || i == player2)  /* FNe(7): the player's number */
      sprite(g, px, who || i == player2 ? "perspex2" : "perspex1", car[i][0], car[i][1] + 12, 1);
  }
}

void front_performance(struct sr           *g,
                       uint8_t             *px,
                       const struct driver *d,
                       int                  league,
                       int                  track,
                       int                  slot,
                       int                  player)
{
  static const char *const icon[] = { "engine", "wheels", "nitro", "boost", "rating" };
  static const int         colour[] = { WHITE, 8, 5, 12, 5 };
  struct button b;
  int32_t s[STATS];
  double  v[5];
  int     rating;
  int     x;
  int     y;
  int     i;

  game_stats(g, d, slot, player, s);
  rating = game_rating(g, d, league, track, slot, player);
  front_browse(g, px, game_entrant(g, d, league, track, slot, player), slot, rating,
               game_rating_name(rating), 4);
  memmove(px, px + 53 * FRONT_W, 128 * FRONT_W);  /* RECTANGLE 0,302,1280,512 TO 0,512 */
  panel(px, 3, 640, 260, 1200, 470);
  fnq(g, px, s + 4, s[0], 4, 0);
  v[0] = s[0] / 3.0;  /* lines 14050-14060 */
  v[1] = s[1] / 2.0;
  v[2] = s[2];
  v[3] = s[3];
  v[4] = rating;
  for (i = 0; i < 5; i++)
  {
    b.ox = 48;
    b.oy = -16 * i;
    b.col = 9;
    b.row = 6 + i;
    b.type = 1;
    button_at(&b, &x, &y);
    sprite(g, px, icon[i], x, y, 1);
    procf(g, px, i < 2, 1100, 460 - 94 * i, v[i], colour[i]);
  }
}

/* FNK: session type k's name at ap% (&715D8) + 16 * k, up to a character
 * below '0'
 */
static void fnk(struct sr *g, char out[16], int32_t k)
{
  uint32_t at;
  int      i;

  at = 0x715D8u + (uint32_t)k * 16;
  for (i = 0; i < 15 && rd8(g, at + (uint32_t)i) > 47; i++)
    out[i] = (char)rd8(g, at + (uint32_t)i);
  out[i] = '\0';
}

/* Lines 2920-2940: a loaded video's details over its first frame, at
 * ORIGIN 0,512: a shadow in GCOL 16,1's check of 9 and 10, a panel in 3
 * framed in 9 and PROCa's lines, each shadowed in 9
 */
void front_video(struct sr *g, uint8_t *px, const char *date)
{
  char    type[16];
  char    s[48];
  char    hours[12];
  int32_t n;
  int     j;
  int     i;

  fnk(g, type, rd32(g, 0x7BCD4));
  for (j = 79; j < 79 + 126; j++)
    for (i = 37; i < 37 + 251; i++)
      px[j * FRONT_W + i] = (uint8_t)((i + j) & 1 ? 10 : 9);
  box(px, 34, 76, 251, 126, 3);
  line(px, 136, 216, 1136, 216, 9);
  line(px, 1136, 216, 1136, 716, 9);
  line(px, 1136, 716, 136, 716, 9);
  line(px, 136, 716, 136, 216, 9);
  snprintf(s, sizeof s, "Video type \x89%s", type);
  centred(g, px, 640, 512 + 170, YELLOW, s);
  snprintf(s, sizeof s, "DATED %s", date);
  centred(g, px, 640, 512 + 70, WHITE, s);
  snprintf(s, sizeof s, "Number of players : %d", (int)rd32(g, 0x7BDE8));
  centred(g, px, 640, 512 + 20, YELLOW, s);
  snprintf(s, sizeof s, "Player 1 \x89 %s", name_at(g, 0x7BDF4));
  centred(g, px, 640, 512 - 80, RED, s);
  if (rd32(g, 0x7BDE8) == 2)
  {
    snprintf(s, sizeof s, "Player 2 \x89 %s", name_at(g, 0x7BE04));
    centred(g, px, 640, 512 - 130, RED, s);
  }
  snprintf(s, sizeof s, "(Series %d)", (int)rd32(g, 0x7BD10));
  centred(g, px, 640, 512 - 190, YELLOW, s);
  n = rd32(g, 0x7BDF0);  /* FNn(!sd%), line 9940: tenths, hours only if any */
  hours[0] = '\0';
  if (n / 36000 > 0)
    snprintf(hours, sizeof hours, "%d:", (int)(n / 36000));
  snprintf(s, sizeof s, "Recording Length %s%02d:%02d.%d", hours, (int)(n / 600 % 60), (int)(n / 10 % 60),
           (int)(n % 10));
  centred(g, px, 640, 512 - 230, 8, s);
}

/* A line's length less 3 for each '#' (FNd and PROCd count codes so) */
static int visible(const char *s)
{
  int n;

  for (n = 0; *s != '\0'; s++)
    n += *s == '#' ? -2 : 1;
  return n;
}

/* PROCd's Ki% (lines 8510-8560): the longest of a[0] to a[n - 1] */
static int widest(const char *const a[], int n)
{
  int most;
  int i;

  for (most = 0, i = 0; i < n; i++)
    if (visible(a[i]) > most)
      most = visible(a[i]);
  return most;
}

/* FNd (line 9730) with K$ " ": s padded to w, centred (r = 0) or on the
 * right (1)
 */
static void fnd(char *out, size_t size, const char *s, int r, int w)
{
  int n;
  int l;

  n = w - visible(s);
  if (n < 0)
    n = 0;
  l = r == 0 ? n / 2 : 0;
  snprintf(out, size, "%*s%s%*s", l, "", s, n - l, "");
}

/* PROCd's text (lines 8840-9050): a[0] to a[n - 1] from 16 left of half
 * the longest (codes not counted), 36 apart down from the panel's top, each
 * in 15 over its shadow in 9; with hi, row hi in 15 and the others in 8.
 * A code's colour (Wi%) lasts into the lines after it.
 */
static void lines(struct sr        *g,
                  uint8_t          *px,
                  int               cx,
                  int               cy,
                  int               h,
                  const char *const a[],
                  int               n,
                  int               hi)
{
  int ink;
  int x;
  int i;
  int y;
  int c;

  ink = WHITE;
  x = cx - (widest(a, n) * 16 - 16);
  for (i = 0; i < n; i++)
  {
    y = cy + 20 + h / 2 - 36 * (i + 1);
    coded(g, px, x >> 2, (1023 - y) >> 2, -9, a[i]);
    c = coded(g, px, (x - 8) >> 2, (1023 - y - 8) >> 2, hi == 0 || hi == i + 1 ? ink : 8, a[i]);
    if (strchr(a[i], '#') != NULL)
      ink = c;
  }
}

/* PROCLa (line 10710): the plan in a window of 257 x 160 at (32, 78) on
 * colour 14, drawn on the game's screen by &C480 and gl% then copied, with
 * the compass, the zoom and the offsets (Tk% and Uk% / 81731) over it.
 */
static void map(struct sr *g, uint8_t *px, const struct front *f)
{
  const uint32_t win = 0x1FEC000u + 160 * 78 + 16;
  int            i;
  int            x;
  int            y;
  const uint8_t *s;
  const char    *a[3];
  char           head[3][48];
  char           text[49];
  char           line[48];

  panel(px, 3, 640, 900, 1024, 128);
  panel(px, 1, 640, 392, 1024, 630);
  for (i = 0; i < (int)N(map_button); i++)   /* line 10720: PROCe(40, 0) */
  {
    button_at(&map_button[i], &x, &y);
    sprite(g, px, map_button[i].sprite, x, y, 1);
    outline(px, x - 4, y - 4, button_size(1), button_size(1), f->row == i ? WHITE : 9);
  }
  for (y = 0; y < 160; y++)
    for (x = 0; x < 129; x++)
      *screen_at(g, win + (uint32_t)(y * 160 + x)) = 0xEE;
  poly_window(g, win, 256, 159);
  world_map(g, 0, f->map_zoom, f->map_x, f->map_y, 0, 3);  /* F% = 0, G% as PROCda leaves it */
  for (y = 0; y < 160; y++)
  {
    s = screen_at(g, win + (uint32_t)(y * 160));
    for (x = 0; x < 128; x++)
    {
      px[(78 + y) * FRONT_W + 32 + 2 * x] = s[x] & 15;
      px[(78 + y) * FRONT_W + 33 + 2 * x] = s[x] >> 4;
    }
  }
  /* line 10710: a$(1) the name and a$(3) the league; a$(2) is left as it
   * was, here blank
   */
  for (i = 0; i < 3; i++)
    a[i] = head[i];
  text_at(g, text, sizeof text, 0x5A84Cu + 24);
  snprintf(line, sizeof line, "'%s'", text);
  fnd(head[0], sizeof head[0], line, 0, 30);
  fnd(head[1], sizeof head[1], "", 0, 30);
  snprintf(line, sizeof line, "#05League #12%ld#05  Track #12%ld", (long)f->practice_league,
           (long)f->practice_track);
  fnd(head[2], sizeof head[2], line, 0, 30);
  lines(g, px, 640, 900, 128, a, 3, 0);
  snprintf(line, sizeof line, "Zoom %d", (int)f->map_zoom - 6);
  small(g, px, 32, 78, line);   /* line 10740: PROCK at il% + 160 * row + byte */
  small(g, px, 160, 78, "N");
  small(g, px, 160, 229, "S");
  small(g, px, 32, 151, "W");
  small(g, px, 280, 151, "E");
  procf(g, px, 0, 264, 104, fabs(f->map_x / 81731.0), 14);   /* GCOL 14 from line 10730: invisible, as in the original */
  procf(g, px, 0, 332, 104, fabs(f->map_y / 81731.0), 14);
}

/* PROCMa (lines 10860-10950): the loaded track's advice and information,
 * from the track's trailer (Ia% = &5A84C, the prizes at Ka% = &5A7BC) and
 * the Rec file's times at de% (&7BCD8, qualifying), ge% (&7BCF0, race) and
 * distances at fe% (&7BE1C, 1/100 mile), in three of PROCd's panels
 */
static void info(struct sr *g, uint8_t *px)
{
  static const char *const rating[] =
  {
    "Novice", "Easy", "Medium", "Tricky", "Hard", "Difficult", "Expert", "Stunt Racer"
  };
  static const char *const label[4] = { "Track type     ", "Number of laps ", "Track Length   ", "Track Rating   " };
  char                     line[10][80];
  const char              *a[10];
  char                     text[49];
  char                     s[80];
  char                     value[4][49];
  char                     t[16];
  int32_t                  slowest;
  int32_t                  total;
  double                   miles;
  double                   hours;
  size_t                   k;
  int                      laps;
  int                      n;
  int                      i;

  for (i = 0; i < 10; i++)
    a[i] = line[i];
  fnd(line[0], sizeof line[0], "#15Advice for racers#12", 0, 36);
  line[1][0] = '\0';
  for (i = 0, n = 2; i < 5; i++)
  {
    text_at(g, text, sizeof text, 0x5A84Cu + 96 + (uint32_t)i * 48);
    if (text[0] != '\0')
      fnd(line[n++], sizeof line[0], text, 0, 36);
  }
  panel(px, 1, 640, 660, widest(a, n) * 32 + 32, n * 36 + 32);
  lines(g, px, 640, 660, n * 36 + 32, a, n, 0);
  text_at(g, text, sizeof text, 0x5A84Cu + 24);
  snprintf(s, sizeof s, "'%s'", text);
  fnd(line[0], sizeof line[0], s, 0, 36);
  panel(px, 3, 640, 900, 1280 - 256, 64);
  lines(g, px, 640, 900, 64, a, 1, 0);
  /* FNG(TRUE): the computer cars' mean distance in miles */
  for (i = 0, slowest = -1, total = 0, miles = 0; i < 6; i++)
  {
    if (slowest == -1 || slowest < rd32(g, 0x7BCD8u + (uint32_t)i * 4))
      slowest = rd32(g, 0x7BCD8u + (uint32_t)i * 4);
    total += rd32(g, 0x7BCF0u + (uint32_t)i * 4);
    miles += rd32(g, 0x7BE1Cu + (uint32_t)i * 4);
  }
  miles /= 600;
  laps = rd8(g, 0x5A84Cu + 13);
  text_at(g, value[0], sizeof value[0], 0x6E05Cu + (uint32_t)rd8(g, 0x5A84Cu + 4) * 16);  /* FN_: Yp% */
  snprintf(value[1], sizeof value[1], "%d", laps);
  decimals(text, sizeof text, laps > 0 ? miles / laps : 0);
  snprintf(value[2], sizeof value[2], "%s M", text);
  snprintf(value[3], sizeof value[3], "%s", rating[rd8(g, 0x5A84Cu + 14) & 7]);
  fnd(line[0], sizeof line[0], "#15Track Information", 0, 36);
  for (i = 0; i < 4; i++)   /* the awards: SRText's 1st to 3rd and £ */
  {
    snprintf(s, sizeof s, "#08%s\x89 #15%s", label[i], value[i]);
    fnd(line[2 + i], sizeof line[0], s, 1, 28);
    k = strlen(line[2 + i]);
    if (i == 0)
      snprintf(line[2] + k, sizeof line[0] - k, "#15 Awards");
    else
      snprintf(line[2 + i] + k, sizeof line[0] - k, "#05%c%c \xA3%ld", 0xA7 + i, 0x8C + i,
               (long)rd32(g, 0x5A7BCu + (uint32_t)(i - 1) * 4));
  }
  line[6][0] = '\0';
  game_time(t, slowest);
  snprintf(s, sizeof s, "#12Slowest Qual time #15\x89 %s", t);
  fnd(line[7], sizeof line[0], s, 1, 36);
  game_time(t, total / 6);
  snprintf(s, sizeof s, "#12Average race time #15\x89 %s", t);
  fnd(line[8], sizeof line[0], s, 1, 36);
  hours = total / 216000.0;
  decimals(text, sizeof text, miles / (hours == 0 ? 1 : hours));
  snprintf(s, sizeof s, "#12Average speed     #15\x89 #02%s Mph", text);
  fnd(line[9], sizeof line[0], s, 1, 36);
  panel(px, 4, 640, 276, widest(a, 10) * 32 + 32, 10 * 36 + 32);
  lines(g, px, 640, 276, 10 * 36 + 32, a, 10, 0);
}

void front_advice(struct sr *g, uint8_t *px, int slot)
{
  browse_buttons(g, px, slot, -1);
  info(g, px);
}

/* PROCd's j$ (line 9080): s at OS units x, y over its shadow in 9 */
static void shadowed_at(struct sr  *g,
                        uint8_t    *px,
                        int         x,
                        int         y,
                        const char *s)
{
  put(g, px, x >> 2, (1023 - y) >> 2, 9, s);
  put(g, px, (x - 8) >> 2, (1023 - y - 8) >> 2, WHITE, s);
}

/* FNC (lines 9530-9560): CHR$ 255 after the text at x, in white for the
 * second half of each second, while fewer than max characters are typed
 */
static void cursor(struct sr          *g,
                   uint8_t            *px,
                   const struct front *f,
                   int                 x,
                   const char         *text,
                   int                 max)
{
  size_t n;

  n = strlen(text);
  if (n - 6 < (size_t)max && f->time % 1000 > 500)
    put(g, px, (x + (int)n * 32) >> 2, (1023 - 650) >> 2, WHITE, "\xFF");
}

static void warning(struct sr  *g,
                    uint8_t    *px,
                    int         style,
                    int         bang,
                    int         cy,
                    const char *s);

/* FNy's panels over the screen the file was chosen from (lines 9170-9460):
 * to save, the files there are four a row and PROCma's or PROCP's "Save >"
 * (PROCFa, line 9470); to load, five of them with the chosen one in the
 * middle
 */
static void file_panels(struct sr *g, uint8_t *px, const struct front *f)
{
  char        text[20][48];
  const char *a[20];
  const char *kind;
  int         k;
  int         i;
  int         j;
  int         n;
  int         m;

  kind = f->drivers ? "Driver" : "Video";
  for (i = 0; i < 20; i++)
    a[i] = text[i];
  /* a$(1), line 9240: the count, centred in 37 */
  snprintf(text[1], sizeof text[1], "%d %s%s%s", f->listed, kind, f->listed > 1 ? "s " : " ",
           f->saving ? "On Disc" : "Available");
  k = (37 - (int)strlen(text[1])) / 2;
  snprintf(text[0], sizeof text[0], "#12%*s%s%*s", k, "", text[1], 37 - k - (int)strlen(text[1]), "");
  text[1][0] = '\0';
  if (!f->saving)
  {
    if (f->listed == 0)
    {
      warning(g, px, 1, 1, 654, "  No Files Available");  /* j$ "!  No Files Available" */
      return;
    }
    panel(px, 4, 640, 512, 800, 320);   /* line 9320: a$(1) and a$(2) still set */
    lines(g, px, 640, 512, 320, a, 2, 0);
    box(px, 240 >> 2, (1023 - 480 - 128) >> 2, 800 >> 2, 256 >> 2, 3);
    for (i = 0; i < 5; i++)
    {
      j = chosen(f) + i - 2;
      if (j < 0 || j >= f->listed)
        text[i][0] = '\0';
      else
        snprintf(text[i], sizeof text[i], "%s%-2d: %-10s", i == 2 ? "Load >" : "      ", j + 1, f->list[j]);
    }
    lines(g, px, 640, 480, 256, a, 5, 3);
    return;
  }
  if (f->listed == 0)
  {
    warning(g, px, 4, 0, 256, "No Files On Disc");
  }
  else
  {
    for (n = 2, i = 0; i < f->listed && n < 20; n++)  /* lines 9250-9270: columns 9, 18 and 27 */
    {
      text[n][0] = '\0';
      for (k = 0; k < 4 && i < f->listed; k++, i++)
      {
        m = (int)strlen(text[n]);
        snprintf(text[n] + m, sizeof text[n] - (size_t)m, "%*s%s", m < 9 * k ? 9 * k - m : 0, "", f->list[i]);
      }
    }
    if (f->listed <= 39)
    {
      panel(px, 4, 640, 256, 37 * 32 + 32, n * 36 + 32);
      lines(g, px, 640, 256, n * 36 + 32, a, n, 0);
    }
    else
    {
      panel(px, 4, 640, 256, 1200, 470);
      lines(g, px, 640, 256, 470, a, 13, 0);
    }
  }
  panel(px, 1, 640, 654, 1180, 156);
  if (f->drivers)
    snprintf(text[0], sizeof text[0], "Save Driver %d", f->who + 1);
  else
    snprintf(text[0], sizeof text[0], "Save Video ");
  lines(g, px, 640, 654, 156, a, 1, 0);
  box(px, 416 >> 2, (1023 - 650) >> 2, 448 >> 2, 40 >> 2, 9);
  box(px, 408 >> 2, (1023 - 658) >> 2, 448 >> 2, 40 >> 2, 1);
  snprintf(text[0], sizeof text[0], "Save >%s", f->file);
  put(g, px, 416 >> 2, (1023 - 642) >> 2, 9, text[0]);
  put(g, px, 408 >> 2, (1023 - 650) >> 2, WHITE, text[0]);
  cursor(g, px, f, 408, text[0], 8);
}

/* PROCka (lines 2620-2660) over the main menu: "New Driver n" in a panel
 * of style 1, the player's glyph (CHR$ 252 + n) under PROCk(30, 40) in 2
 * or 8 with a copy in 9 up and left of it, and PROCFa's "Name >" field in
 * 10 or 6
 */
static void new_driver(struct sr *g, uint8_t *px, const struct front *f)
{
  char        text[48];
  const char *a[1];
  const char *glyph;
  int         field;

  a[0] = text;
  snprintf(text, sizeof text, "New Driver %d", f->who + 1);
  panel(px, 1, 640, 654, 1180, 156);
  lines(g, px, 640, 654, 156, a, 1, 0);
  glyph = f->who ? "\xFE" : "\xFD";
  enlarged(g, px, 146, 716, f->who ? 8 : RED, glyph, 30, 40, 0);
  enlarged(g, px, 138, 724, 9, glyph, 30, 40, 0);
  field = f->who ? 6 : 10;
  box(px, 428 >> 2, (1023 - 650) >> 2, 480 >> 2, 40 >> 2, 9);
  box(px, 420 >> 2, (1023 - 658) >> 2, 480 >> 2, 40 >> 2, field);
  snprintf(text, sizeof text, "Name >%s", f->name);
  put(g, px, 428 >> 2, (1023 - 642) >> 2, 9, text);
  put(g, px, 420 >> 2, (1023 - 650) >> 2, WHITE, text);
  cursor(g, px, f, 420, text, 9);
}

/* Line 7330's PROCd, or PROCab's (line 16750): a$(1-3) in a panel of
 * style 1 at 640, 654
 */
static void notice(struct sr *g, uint8_t *px, int renamed)
{
  static const char *const suspended[] =
  {
    "Race Marshalls have suspended this", "Driver for posession of a suspect", "        Track I.D Card"
  };
  static const char *const misuse[] =
  {
    " Race Marshalls cannot allow", " Racing on this track due to", "Misuse of the #12*Rename #15Command"
  };

  panel(px, 1, 640, 654, 1180, 156);
  lines(g, px, 640, 654, 156, renamed ? misuse : suspended, 3, 0);
}

/* PROCd(j$, style, 640, cy, 0, 0, 0, TRUE, 0, TRUE) (lines 8460-9100):
 * j$ in a framed panel 156 high at cy, a "!" title 1180 wide with the
 * ERROR sprite to its left and the "!" left as a space, any other 32 a
 * letter and 64 more; j$ in 15 over its shadow in 9
 */
static void warning(struct sr  *g,
                    uint8_t    *px,
                    int         style,
                    int         bang,
                    int         cy,
                    const char *s)
{
  int half;

  half = ((int)strlen(s) + bang) * 16;  /* the "!" counted */
  panel(px, style, 640, cy, bang ? 1180 : 2 * half + 64, 156);
  if (bang)
    sprite(g, px, "error", 640 - half - 72, cy - 68, 1);
  shadowed_at(g, px, 640 - half, cy, s);
}

/* PROCRa (lines 11030-11130): the marshals' penalty, FNd's lines padded to
 * 36 letters
 */
static void penalty(struct sr *g, uint8_t *px, const struct front *f)
{
  const struct result *r;
  char                 lap[16];
  int                  n;
  int                  i;
  const char          *ink;
  char                 a[16];
  char                 b[16];
  char                 line[5][80];
  const char          *text[5];
  int                  most;
  const char          *c;
  int                  m;

  r = &f->r;
  warning(g, px, 4, 1, 812, "    Race Marshalls Issue Penalty");
  decimals(lap, sizeof lap, r->least / 100 / rd8(g, 0x5A84Cu + 13));   /* S$ */
  for (n = 0, i = 0; i < 2; i++)  /* Bl%: player 2's after a blank line, in colour 8 */
  {
    if (!r->penalty[i])
      continue;
    if (n > 0)
      line[n++][0] = '\0';
    ink = i == 0 ? "02" : "08";
    decimals(a, sizeof a, r->miles[i] / 100.0);
    decimals(b, sizeof b, r->least / 100 / rd8(g, 0x5A84Cu + 13) * r->laps[i]);
    snprintf(line[n++], sizeof line[0], "#%s%s Completed #15%s #%sMiles", ink, i == 0 ? f->d.name : f->other.name, a, ink);
    snprintf(line[n++], sizeof line[0], "#15Minimum =%d laps * %sM = #%s%s M", r->laps[i], lap, ink, b);
  }
  for (i = 0, most = 0; i < n; i++)  /* p% TRUE: the panel fitted */
  {
    text[i] = line[i];
    for (c = line[i], m = 0; *c != '\0'; c++)
      m += *c == '#' ? -2 : 1;
    if (m > most)
      most = m;
  }
  panel(px, 3, 640, 312, most * 32 + 32, n * 36 + 32);
  lines(g, px, 640, 312, n * 36 + 32, text, n, 0);
  decimals(a, sizeof a, r->least / 100);
  snprintf(line[0], sizeof line[0], "#05Minimum distance (Race) \x89#15%s #05Miles", a);
  snprintf(line[1], sizeof line[1], "#05Minimum distance (Lap)  \x89#12%s #05Miles", lap);
  snprintf(line[0] + strlen(line[0]), sizeof line[0] - strlen(line[0]), "%*s", 36 + 9 - (int)strlen(line[0]), "");
  snprintf(line[1] + strlen(line[1]), sizeof line[1] - strlen(line[1]), "%*s", 36 + 9 - (int)strlen(line[1]), "");
  panel(px, 1, 640, 562, 36 * 32 + 32, 2 * 36 + 32);
  lines(g, px, 640, 562, 2 * 36 + 32, text, 2, 0);
}

/* FNs with Ll% TRUE (lines 11290-11430): the qualifying (Jl%) or race
 * table in a style 6 panel moved up 20, then a race's advance (line 4690)
 * or the marshals' suspension
 */
static void ranking(struct sr *g, uint8_t *px, const struct front *f)
{
  static const char *const why[4] =
  {
    "#12\xB3#15 Race Marshalls have suspended #12\xB3", "this racing session out of respect",
    "for the high number of casualties", "#15 incurred."
  };
  const struct result *r;
  char                 t[16];
  char                 nth[8];
  char                 line[4][64];
  const char          *text[4];
  const char          *p;
  int                  q;
  int                  m;
  int                  i;
  int                  y;

  r = &f->r;
  q = f->kind == GAME_QUALIFY || f->screen == ADJUST;
  panel(px, 6, 640, 276, 1200, 464);
  enlarged(g, px, 60, 480, WHITE, "DRIVER", 16, 8, 2);
  enlarged(g, px, 582, 480, 8, "TIME", 16, 8, 2);
  enlarged(g, px, 896, 480, GREEN, "PLACE", 16, 8, 2);
  for (i = 0; i < r->n; i++)
  {
    y = 400 - i * (q ? 40 : 48);
    if (r->wrecked[i])  /* line 11330: zg%, unshadowed */
      os_put(g, px, 864, y, YELLOW, "\xB3");
    if (i < (q ? 6 : 3))
      ringed(g, px, 554, y, WHITE, "\xB8", 8);
    shadowed(g, px, 64, y, WHITE, r->name[i]);
    if (r->time[i] >= 35998)
      strcpy(t, "\xFF\xFF\xFF\xFF\xFF\xFF\xFF");
    else
      game_time(t, r->time[i]);
    shadowed(g, px, 600, y, YELLOW, t);
    snprintf(nth, sizeof nth, "%d\x8C", i + 1);   /* FNr(i + 1, Jl%) */
    shadowed(g, px, 900, y, WHITE, i == 0 && q ? "\x90\x91\x92\x93\x94\x95" : i < 6 ? place[i] : q ? "\x96\x97\x98\x99" : nth);
  }
  if (r->suspended)
  {
    for (i = 0; i < 4; i++)  /* FNd(..., 0, 38, " "): centred in 38 */
    {
      for (p = why[i], m = 0; *p != '\0'; p++, m++)
        if (*p == '#')
          p += 2, m--;
      snprintf(line[i], sizeof line[i], "%*s%s%*s", (38 - m) / 2, "", why[i], 38 - m - (38 - m) / 2, "");
      text[i] = line[i];
    }
    panel(px, 1, 640, 812, 38 * 32 + 32, 4 * 36 + 32);
    lines(g, px, 640, 812, 4 * 36 + 32, text, 4, 0);
    return;
  }
  /* `$ and H$ (lines 4610-4690), by player 1's league and track before
   * PROCGa (line 4790): none in the final
   */
  if ((r->advance || r->advance2) && f->d.league - (r->advance && f->d.track == 1) != 5)
  {
    snprintf(line[0], sizeof line[0], "%s Advance \x89 %s%s%s", (r->advance ? f->d.track == 1 : f->d.track == 4) ? "League" : "Track",
             r->advance ? f->d.name : "", r->advance && r->advance2 ? " & " : "", r->advance2 ? f->other.name : "");
    centred(g, px, 640, 96, WHITE, line[0]);
  }
}

/* PROCT (lines 5960-6620) for player k at OS units x: PROCZa's labels
 * (line 6640) and the player's name, result, speed and distance and, but in
 * Killer, the award, best lap and laps; at y[] PROCT's _% to wg%, in c[]
 * PROCYa's yg%, zg%, Ag%, Z% and Bg%
 */
static void column(struct sr          *g,
                   uint8_t            *px,
                   const struct front *f,
                   int                 k,
                   int                 x,
                   const int           y[9],
                   const int           c[5])
{
  const struct result *r;
  char        a[16];
  char        line[32];
  const char *m;
  int         n;
  int32_t     award;

  r = &f->r;
  n = k ? r->place2 : r->place;
  award = k ? r->award2 : r->award;
  if (f->kind == GAME_PRACTICE)
    m = "n/a";
  else if (f->kind == GAME_KILLER)
    m = r->place < 0 ? "DRAW" : r->place == k ? "WINNER" : "LOSER";
  else if (f->kind == GAME_QUALIFY ? n >= 6 : n >= 3)
    m = (k ? r->crashed2 : r->crashed) ? "CRASHED" : "FAILED";
  else
    m = n == 0 && f->kind == GAME_QUALIFY ? "\x90\x91\x92\x93\x94\x95" : place[n];
  shadowed(g, px, x, y[0], c[0], k ? f->other.name : f->d.name);
  shadowed(g, px, x, y[1], c[3], m);
  decimal(a, sizeof a, r->speed[k]);
  snprintf(line, sizeof line, "%s Mph", a);
  shadowed(g, px, x, y[2], c[1], line);
  decimal(a, sizeof a, r->miles[k]);
  snprintf(line, sizeof line, "%s Miles", a);
  shadowed(g, px, x, y[3], c[1], line);
  if (f->kind == GAME_KILLER)
    return;
  if (f->kind == GAME_RACE && r->suspended)  /* u$ (lines 4040-4570) */
    snprintf(line, sizeof line, "None");
  else if (award > 0 && f->kind == GAME_QUALIFY)
    snprintf(line, sizeof line, "Bonus \xA3 %ld", (long)award);
  else if (award > 0)
    snprintf(line, sizeof line, "\xA3 %ld", (long)award);
  else
    snprintf(line, sizeof line, "Nil");
  shadowed(g, px, x, y[4], c[3], line);
  if (r->lap[k] >= 35999)
    strcpy(a, "\xFF\xFF\xFF\xFF\xFF\xFF\xFF");
  else
    game_time(a, r->lap[k]);
  shadowed(g, px, x, y[5], c[2], a);
  if (r->laps[k] == 1)
    snprintf(line, sizeof line, "1 Lap");
  else if (r->laps[k] > 0)
    snprintf(line, sizeof line, "%ld Laps", (long)r->laps[k]);
  else
    snprintf(line, sizeof line, "No laps");
  shadowed(g, px, x, y[8], c[4], line);
}

/* FNM (line 16690): no lap finished, so nothing counts. The ABORT sprite
 * twice over the race's last frame, then the PROCa lines.
 */
static void results(struct sr *g, uint8_t *px, const struct front *f)
{
  sprite(g, px, "abort", 200, 300, 1);
  sprite(g, px, "abort", 1280 - 344, 300, 1);
  centred(g, px, 640, 400, WHITE, f->kind == GAME_QUALIFY ? "Qualify Incomplete" : "Race Incomplete");
  centred(g, px, 640, 340, YELLOW, "PRESS A KEY");
}

/* PROCT's page: PROCZa's heading and labels, then player 1's column or, on
 * page 1, player 2's; both together when they share a picture (line 6430).
 * Without a picture PROCXa's places and PROCYa(9)'s colours (line 6630),
 * with one PROCT's and PROCYa(13)'s (6240).
 */
static void summary(struct sr *g, uint8_t *px, const struct front *f)
{
  static const int bare[9] = { 900, 820, 740, 660, 580, 500, 350, 300, 420 };
  static const int shown[9] = { 900, 860, 820, 780, 740, 700, 600, 550, 660 };
  static const char *const label[9] =
  {
    "Player", "Result", "Avg Speed", "Distance", "Cash Award", "Best Lap", "", "", "Completed"
  };
  static const int ink[9] = { 3, 3, 1, 1, 2, 2, 0, 0, 3 };  /* PROCZa's: Z%, zg% or Ag% */
  static const int mode9[5] = { RED, YELLOW, 8, WHITE, GREEN };  /* PROCYa (line 16720) */
  static const int mode13[5] =
  {
    FRONT_MODE13 | FRONT_TINT | 3, FRONT_MODE13 | FRONT_TINT | 15, FRONT_MODE13 | FRONT_TINT | 56,
    FRONT_MODE13 | FRONT_TINT | 63, FRONT_MODE13 | FRONT_TINT | 8
  };
  const int       *y;
  const int       *c;
  char             type[16];
  char             line[48];
  int              i;
  int              apart;

  y = front_picture(f) ? shown : bare;
  c = front_picture(f) ? mode13 : mode9;
  fnk(g, type, f->kind);
  snprintf(line, sizeof line, "\xB8 %d Player %s \xB8", 1 + f->two, type);
  centred(g, px, 640, 992, c[3], line);
  for (i = 0; i < (f->kind == GAME_KILLER ? 4 : 9); i++)
    if (label[i][0] != '\0')
      shadowed(g, px, 32, y[i], c[ink[i]], label[i]);
  apart = f->two && shot(f, 0) != shot(f, 1);
  if (f->page == 0)
    column(g, px, f, 0, shot(f, 0) >= 5 && shot(f, 0) <= 7 ? 840 : 400, y, c);
  if (f->two && (f->page == 1 || !apart))
    column(g, px, f, 1, apart && (shot(f, 1) < 5 || shot(f, 1) > 7) ? 400 : 840, y, c);
  if (f->kind == GAME_RACE && f->r.suspended)
    centred(g, px, 640, y[6], c[3], "RACE SUSPENDED");
}

void front_draw(struct sr          *g,
                const struct front *f,
                uint8_t            *px,
                const char *const   bound[BINDINGS])
{
  const struct driver *d;
  char    line[48];
  int     i;
  int     y;
  uint8_t digits[5];
  struct front under;

  d = &f->d;
  if (f->screen == VIDEO || f->screen == NAME)
  {
    under = *f;
    under.screen = f->screen == NAME ? MAIN : f->back;
    under.warn = NULL;
    front_draw(g, &under, px, bound);
    if (f->screen == NAME)
      new_driver(g, px, f);
    else
      file_panels(g, px, f);
    return;
  }
  memset(px, BLACK, FRONT_W * FRONT_H);
  switch (f->screen)
  {
  case MAIN:
    grid(g, px, f);
    main_menu(g, px, f);
    break;
  case PRACTICE:    /* PROCna's title and text (lines 3000-3030) */
    grid(g, px, f);
    if (f->two)
      snprintf(line, sizeof line, "2 PLAYER PRACTICE");
    else
      snprintf(line, sizeof line, "PLAYER %d PRACTICE", f->who + 1);
    titled(g, px, 680, WHITE, line);
    snprintf(line, sizeof line, "Practice - #12League %ld Track %ld#15 Series %ld", (long)f->practice_league,
             (long)f->practice_track, (long)d->series);
    {
      const char *const a[] = { line };

      lines(g, px, 640, 256, 470, a, 1, 0);
    }
    break;
  case KILLER:    /* PROCva's text, cars (PROCOa) and lives (PROCPa) (lines 3300 and 3360) */
    grid(g, px, f);
    {
      const char *const a[] = { "#12Killer #15(Select Lives)" };

      lines(g, px, 640, 256, 470, a, 1, 0);
    }
    procoa(g, px, 732, 676, 2, 168);
    procoa(g, px, -64, 676, 0, 12);
    big(g, px, 384, 648, digits, fnl(digits, f->lives));
    break;
  case STORY:   /* PROCgb (line 12510): the driver's name over the view, a \xEC mark either side */
    memset(px, BLACK, FRONT_W * FRONT_H);
    if (f->teller)
      d = &f->other;
    titled(g, px, 900, YELLOW, d->name);
    snprintf(line, sizeof line, "\xEC %*s \xEC", (int)strlen(d->name), "");
    titled(g, px, 900, WHITE, line);
    break;
  case RESULTS:
    if (f->page == 2)
      ranking(g, px, f);
    else if (f->r.incomplete)
      results(g, px, f);
    else
      summary(g, px, f);
    break;
  case GARAGE:
    grid(g, px, f);
    garage(g, px, f);
    break;
  case GEARS:
    grid(g, px, f);
    gears(g, px, f);
    break;
  case KEYS:
    for (i = 0, y = 32; i < BINDINGS; i++, y += 11)
    {
      snprintf(line, sizeof line, "%s %s", set_name[i / CONTROLS], front_control[i % CONTROLS]);
      row(g, px, f, i, y, line);
      put(g, px, 168, y, f->bind == i ? YELLOW : GREEN, f->bind == i ? "Press a key" : bound[i]);
    }
    row(g, px, f, BINDINGS, y, "Show Keys");
    row(g, px, f, BINDINGS + 1, y + 11, "Back");
    break;
  case SHOW:    /* PROCua: the scroll alone over the view */
    memset(px, BLACK, FRONT_W * FRONT_H);
    break;
  case OPTIONS:
    grid(g, px, f);
    options(g, px, f);
    break;
  case SERIES:
    if (f->page == 0)
    {
      grid(g, px, f);
      series(g, px, f);
    }
    else
    {
      grid(g, px, f);
      stats(g, px, &f->d, f->page);
    }
    break;
  case INFO:
    info(g, px);
    break;
  case PENALTY:
    penalty(g, px, f);
    break;
  case ADJUST:    /* PROCAa: PROCd's panel over FNs's table */
    warning(g, px, 1, 1, 854, "  Adjusted racing positions");
    ranking(g, px, f);
    break;
  case NOTICE:
    notice(g, px, f->renamed);
    break;
  case MAP:
    map(g, px, f);
    break;
  }
  if (f->warn != NULL)
    warning(g, px, f->warn_style, f->warn != hiya, f->warn != hiya ? 654 : 512, f->warn);
}
