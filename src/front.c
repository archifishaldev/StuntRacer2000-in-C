/* front.c -- the front end's menus, a rewrite of runimage's in the game's small font */

#include "front.h"
#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "mem.h"
#include "poly.h"
#include "world.h"

#define FONT 0x71A54u   /* 8 by 8 pixels, one word a row, from ' ' */
#define GLYPHS SR_GLYPHS

/* the race palette's colours */
enum { BLACK = FRONT_CLEAR, WHITE = 15, YELLOW = 12, RED = 2, GREEN = 5, GREY = 11, BLUE = 7 };

enum { MAIN, PRACTICE, RESULTS, GARAGE, GEARS, KEYS, NAME, OPTIONS, VIDEO, SERIES, INFO, MAP, STORY };

const char *const front_control[CONTROLS] =
{
  "Steer left", "Steer right", "Accelerate", "Brake", "Nitro", "Turbo boost"
};

static const char *const main_row[] =
{
  "Practice", "Qualify", "Race", "Two players", "Garage", "Series table", "Gear ratios", "Controls", "Driver", "New driver", "Load video", "Options", "Quit"
};
static const char *const practice_row[] =
{
  "Practice alone", "With the other cars", "Demonstration", "League", "Track", "Track information", "View track",
  "Back"
};
static const char *const two_row[] =
{
  "Head to head", "With the other cars", "Killer track 1", "Killer track 2", "Killer lives", "League", "Track",
  "Track information", "View track", "Back"
};
static const char *const garage_row[GARAGE_ITEMS] =
{
  "Extra grip", "Tune engine", "2 units nitro", "Turbo boost", "Scanner", "Masonic help", "Sabotage"
};
static const char *const option_row[] = { "Menu music", "Driving music", "Tune", "Pictures", "Track series", "Detail", "Car detail", "Volume",
                                          "Sound FX", "Fast menu", "", "Load driver", "Save driver", "Back"
                                        };
static const char *const volume_name[] = { "Off", "1", "2", "3", "Full" };
static const char *const detail_name[] = { "V.High", "High", "Medium", "Low" };
static const char *const tune_name[] = { "Fandango", "Burnin' Up", "Crusty Rolls" };
static const char *const kind_name[] = { "Practice", "Qualify", "Race", "", "", "", "", "Killer" };


/* rows on each screen, with Back */
static int rows(const struct front *f, int screen)
{
  switch (screen)
  {
  case MAIN:
    return 13;
  case PRACTICE:
    return f->two ? 10 : 8;
  case GARAGE:
    return GARAGE_ITEMS + 1;
  case GEARS:
    return 10;
  case KEYS:
    return BINDINGS + 1;
  case OPTIONS:
    return 14;
  default:
    return 1;
  }
}

static void go(struct front *f, int screen)
{
  f->screen = screen;
  f->row = 0;
  f->note = NULL;
}

void front_init(struct front *f, int have_driver)
{
  f->bind = -1;
  f->lives = 3;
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
  f->pressed = 0;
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

/* the file screen for a video (PROCma and FNj) or a driver (PROCO and
 * PROCP) */
static int file_screen(struct front *f, int saving, int drivers)
{
  go(f, VIDEO);
  f->saving = saving;
  f->drivers = drivers;
  f->file[0] = '\0';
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

static int pick_main(struct front *f)
{
  int32_t top;

  switch (f->row)
  {
  case 0:
  case 3:
    f->two = f->row == 3;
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
  case 1:
  case 2:
    f->kind = f->row;
    f->others = 1;
    f->two = 0;
    f->killer = 0;
    f->note = game_refuse(&f->d, f->kind);
    return f->note == NULL ? FRONT_RACE : FRONT_MENU;
  case 4:
    go(f, GARAGE);
    return FRONT_MENU;
  case 5:
    go(f, SERIES);
    return FRONT_MENU;
  case 6:
    go(f, GEARS);
    f->full = 1;
    return FRONT_MENU;
  case 7:
    go(f, KEYS);
    return FRONT_MENU;
  case 8:
    front_swap(f);
    return FRONT_MENU;
  case 9:
    go(f, NAME);
    f->name[0] = '\0';
    return FRONT_MENU;
  case 10:
    return file_screen(f, 0, 0);
  case 11:
    go(f, OPTIONS);
    return FRONT_MENU;
  default:
    return FRONT_QUIT;
  }
}

static int name_key(struct front *f, int key)
{
  size_t n;

  n = strlen(f->name);
  if (key == KEY_DELETE && n > 0)
  {
    f->name[n - 1] = '\0';
  }
  else if (key == KEY_BACK && f->have)
  {
    go(f, MAIN);
  }
  else if (key == KEY_OK && n > 0)
  {
    game_new(&f->d, f->name);
    game_series(&f->d, f->series);
    f->have = 1;
    go(f, MAIN);
    return FRONT_SAVE;
  }
  else if (key >= ' ' && key < 127 && n < 15)
  {
    f->name[n] = (char)key, f->name[n + 1] = '\0';
  }
  return FRONT_MENU;
}

/* a file's name, letters and digits only as it is part of a file name */
static int video_key(struct front *f, int key)
{
  size_t n;

  n = strlen(f->file);
  if (key == KEY_DELETE && n > 0)
  {
    f->file[n - 1] = '\0';
  }
  else if (key == KEY_BACK)
  {
    go(f, MAIN);
  }
  else if (key == KEY_OK && n > 0)
  {
    go(f, MAIN);
    if (f->drivers)
      return f->saving ? FRONT_SAVE_DRIVER : FRONT_LOAD_DRIVER;
    return f->saving ? FRONT_SAVE_VIDEO : FRONT_LOAD_VIDEO;
  }
  else if (key < 127 && isalnum(key) && n < 10)
  {
    f->file[n] = (char)key, f->file[n + 1] = '\0';
  }
  return FRONT_MENU;
}

int front_key(struct sr *g, struct front *f, int key)
{
  int n;
  int dir;
  int32_t top;

  if (f->screen == NAME)
    return name_key(f, key);
  if (f->screen == VIDEO)
    return video_key(f, key);
  if (f->screen == STORY)   /* PROCh, line 12580 */
  {
    go(f, RESULTS);
    return FRONT_MENU;
  }
  if (f->screen == INFO && f->starting)   /* PROCh: any key */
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
  if (f->screen == SERIES)
  {
    if (key == KEY_OK || key == KEY_BACK)
      go(f, MAIN);
    return FRONT_MENU;
  }
  if (f->screen == RESULTS)
  {
    if (key == KEY_OK || key == KEY_BACK)
      go(f, MAIN);
    if (key == 's' || key == 'S')
      return file_screen(f, 1, 0);
    return key == 'r' || key == 'R' ? FRONT_REPLAY : FRONT_MENU;
  }
  n = rows(f, f->screen);
  if (key == KEY_UP || key == KEY_DOWN)
  {
    f->row = (f->row + (key == KEY_UP ? n - 1 : 1)) % n;
    f->note = NULL;
    return FRONT_MENU;
  }
  if (key == KEY_BACK || (key == KEY_OK && f->row == n - 1 && f->screen != MAIN))
  {
    dir = f->screen == GARAGE || f->screen == GEARS;
    if (f->screen == MAIN)
      return FRONT_MENU;
    go(f, MAIN);
    return dir ? FRONT_SAVE : FRONT_MENU;
  }
  dir = key == KEY_LEFT ? -1 : key == KEY_RIGHT || key == KEY_OK ? 1 : 0;
  switch (f->screen)
  {
  case MAIN:
    if (f->row == 8 && dir != 0)
      front_swap(f);
    return key == KEY_OK && f->row != 8 ? pick_main(f) : FRONT_MENU;
  case PRACTICE:
    if (f->two && f->row == 4)    /* PROCva: 1 to 99 lives */
    {
      f->lives += key == KEY_LEFT ? -1 : key == KEY_RIGHT ? 1 : 0;
      f->lives = f->lives < 1 ? 1 : f->lives > 99 ? 99 : f->lives;
      return FRONT_MENU;
    }
    n -= 5;   /* the League row */
    if (f->row == n)    /* PROCKa: 1 to the driver's league, at most 4 */
    {
      top = f->d.league;
      if (f->two && f->other.league < top)
        top = f->other.league;
      f->practice_league += dir;
      if (f->practice_league < 1)
        f->practice_league = top < 4 ? top : 4;
      if (f->practice_league > top || f->practice_league > 4)
        f->practice_league = 1;
      return FRONT_MENU;
    }
    if (f->row == n + 1)    /* PROCJa: 1 to 4 */
    {
      f->practice_track = (f->practice_track + dir + 3) % 4 + 1;
      return FRONT_MENU;
    }
    if (f->row == n + 2 && key == KEY_OK)   /* PROCMa, once the track is loaded */
    {
      go(f, INFO);
      return FRONT_INFO;
    }
    if (f->row == n + 3 && key == KEY_OK)   /* PROCLa (line 10670), likewise */
    {
      go(f, MAP);
      f->map_x = 0;
      f->map_y = 0;
      f->map_zoom = 8;
      return FRONT_INFO;
    }
    if (key != KEY_OK)
      return FRONT_MENU;
    if (!f->two && f->row == 2)
    {
      go(f, MAIN);
      return FRONT_DEMO;
    }
    f->killer = f->two && (f->row == 2 || f->row == 3) ? f->row - 1 : 0;
    f->kind = f->killer ? GAME_KILLER : GAME_PRACTICE;
    f->others = f->row == 1;
    go(f, MAIN);
    return FRONT_RACE;
  case GARAGE:
    if (dir != 0 && !game_buy(&f->d, f->row, dir))
      f->note = dir > 0 ? "Not possible" : "Cannot sell that";
    else
      f->note = NULL;
    return FRONT_MENU;
  case GEARS:
    if (f->row < 4)
    {
      if (dir != 0 && key != KEY_OK)
        game_gear(&f->d, f->row, dir);
    }
    else if (key != KEY_OK)
    {
      return FRONT_MENU;
    }
    else if (f->row < 8)    /* PROCVa */
    {
      if (!game_optimise(&f->d, f->row - 3, f->full))
        f->note = "Not enough money";
    }
    else
    {
      f->full = !f->full; /* jf% */
    }
    return FRONT_MENU;
  case KEYS:
    if (key != KEY_OK)
      return FRONT_MENU;
    f->bind = f->row;
    return FRONT_BIND;
  case OPTIONS:
    if (dir == 0 || (f->row >= 10 && key != KEY_OK))
      return FRONT_MENU;
    if (f->row == 10)   /* PROCtb (line 15710): fb% = 1, or the wipes and fb% = 0 */
    {
      f->pressed = !f->pressed;
      return f->pressed ? FRONT_MENU : FRONT_WIPE;
    }
    if (f->row >= 11)
      return file_screen(f, f->row == 12, 1);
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
    else if (f->row == 4)
    {
      f->series = 3 - f->series;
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
  return FRONT_MENU;
}

int front_won(const struct front *f)
{
  return front_story(f) == 7;
}

int front_story(const struct front *f)
{
  if (f->kind != GAME_RACE || !f->r.advance || f->d.league != 5)
    return 0;
  if (f->d.track == 1)
    return 5;
  return f->r.place == 0 ? 7 : 6;
}

int front_faded(const struct front *f)
{
  return f->screen == NAME || f->screen == VIDEO;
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
  const struct result *r;

  r = &f->r;
  if (f->screen != RESULTS || !f->pictures || (f->kind != GAME_QUALIFY && f->kind != GAME_RACE))
    return 0;
  if (front_won(f))
    return 8; /* the championship won (line 12640) */
  if (r->incomplete)
    return 0; /* FNM ends the PROC before PROCT */
  if (r->suspended)
    return 4; /* line 6140 */
  if (f->kind == GAME_QUALIFY ? r->place < 6 : r->place < 3)  /* lines 5980-6050 */
    return f->kind == GAME_QUALIFY ? 2 : 5 + r->place;
  return r->crashed ? 4 : 3;
}

int front_backdrop(const struct front *f)
{
  /* PROCMa(TRUE), and PROCT's PROCXa (line 6200) when there is no picture */
  return f->screen == INFO || f->screen == STORY || (f->screen == RESULTS && front_picture(f) == 0);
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

void front_results(struct front *f)
{
  go(f, RESULTS);
}

void front_font(struct sr *g)
{
  int glyph;
  int r;

  for (glyph = 0; glyph < GLYPHS; glyph++)
    for (r = 0; r < 8; r++)
      g->font[glyph][r] = (uint32_t)rd32(g, FONT + (uint32_t)(glyph * 32 + r * 4));
}

/* Text at pixel x, y in colour c, each glyph's pixels recoloured. */
static void put(struct sr  *g,
                uint8_t    *px,
                int         x,
                int         y,
                int         c,
                const char *s)
{
  int      ch;
  int      r;
  int      b;
  uint32_t w;

  for (; *s != '\0' && x <= FRONT_W - 8; s++, x += 8)
  {
    ch = (unsigned char)*s - 32;
    if (ch < 0 || ch >= GLYPHS)
      continue;
    g->letters++;
    for (r = 0; r < 8; r++)
    {
      w = g->font[ch][r];
      for (b = 0; b < 8; b++)
        if (w >> (b * 4) & 15)
          px[(y + r) * FRONT_W + x + b] = (uint8_t)c;
    }
  }
}

static void centre(struct sr *g, uint8_t *px, int y, int c, const char *s)
{
  put(g, px, (FRONT_W - 8 * (int)strlen(s)) / 2, y, c, s);
}

/* PROCd's text: "#nn" sets the colour; centred when x < 0. */
static void coded(struct sr  *g,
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
      c = (p[1] - '0') * 10 + p[2] - '0';
      p += 2;
      continue;
    }
    one[0] = *p;
    put(g, px, x, y, c, one);
    x += 8;
  }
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

/* PROCMa (line 10860): the loaded track's advice and information, from
 * the track's trailer (Ia% = &5A84C, the prizes at Ka% = &5A7BC) and the
 * Rec file's times at de% (&7BCD8, qualifying), ge% (&7BCF0, race) and
 * distances at fe% (&7BE1C, 1/100 mile).
 */
/* PROCLa (line 10710): the plan in a window of 257 x 160 at (32, 78) on
 * colour 14, drawn on the game's screen by &C480 and gl% then copied, with
 * the compass, the zoom and the offsets (Tk% and Uk% / 81731) over it.
 */
static void map(struct sr *g, uint8_t *px, const struct front *f)
{
  const uint32_t win = 0x1FEC000u + 160 * 78 + 16;
  const uint8_t *s;
  char line[48];
  char text[49];
  int x;
  int y;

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
  snprintf(line, sizeof line, "League %ld  Track %ld", (long)f->practice_league, (long)f->practice_track);
  centre(g, px, 28, YELLOW, line);
  text_at(g, text, sizeof text, 0x5A84Cu + 24);
  snprintf(line, sizeof line, "'%s'", text);
  centre(g, px, 44, WHITE, line);
  snprintf(line, sizeof line, "Zoom %d", (int)f->map_zoom - 6);
  put(g, px, 34, 80, WHITE, line);
  put(g, px, 157, 80, WHITE, "N");
  put(g, px, 157, 228, WHITE, "S");
  put(g, px, 34, 154, WHITE, "W");
  put(g, px, 278, 154, WHITE, "E");
  snprintf(line, sizeof line, "%.1f  %.1f", fabs(f->map_x / 81731.0), fabs(f->map_y / 81731.0));
  centre(g, px, 60, GREEN, line);
  centre(g, px, 244, GREY, "Arrows move  +/- zoom  Escape back");
}

static void info(struct sr *g, uint8_t *px)
{
  static const char *const rating[] =
  {
    "Novice", "Easy", "Medium", "Tricky", "Hard", "Difficult", "Expert", "Stunt Racer"
  };
  static const char *const place[] = { "1st", "2nd", "3rd" };
  char    line[64];
  char    text[49];
  char    t[16];
  int32_t slowest;
  int32_t total;
  double  miles;
  double  hours;
  int     laps;
  int     i;
  int     y;

  text_at(g, text, sizeof text, 0x5A84Cu + 24);
  snprintf(line, sizeof line, "'%s'", text);
  centre(g, px, 24, WHITE, line);
  centre(g, px, 40, WHITE, "Advice for racers");
  for (i = 0, y = 54; i < 5; i++)
  {
    text_at(g, text, sizeof text, 0x5A84Cu + 96 + (uint32_t)i * 48);
    if (text[0] == '\0')
      continue;
    coded(g, px, -1, y, YELLOW, text);
    y += 10;
  }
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
  centre(g, px, 116, WHITE, "Track Information");
  text_at(g, text, sizeof text, 0x6E05Cu + (uint32_t)rd8(g, 0x5A84Cu + 4) * 16);  /* FN_: Yp% */
  put(g, px, 8, 132, 8, "Track type");
  put(g, px, 136, 132, WHITE, text);
  put(g, px, 8, 142, 8, "Number of laps");
  snprintf(line, sizeof line, "%d", laps);
  put(g, px, 136, 142, WHITE, line);
  put(g, px, 8, 152, 8, "Track Length");
  decimals(text, sizeof text, laps > 0 ? miles / laps : 0);
  snprintf(line, sizeof line, "%s M", text);
  put(g, px, 136, 152, WHITE, line);
  put(g, px, 8, 162, 8, "Track Rating");
  put(g, px, 136, 162, WHITE, rating[rd8(g, 0x5A84Cu + 14) & 7]);
  put(g, px, 248, 132, WHITE, "Awards");
  for (i = 0; i < 3; i++)
  {
    snprintf(line, sizeof line, "%s %ld", place[i], (long)rd32(g, 0x5A7BCu + (uint32_t)i * 4));
    put(g, px, 240, 142 + i * 10, GREEN, line);
  }
  put(g, px, 8, 182, YELLOW, "Slowest Qual time");
  game_time(t, slowest);
  put(g, px, 176, 182, WHITE, t);
  put(g, px, 8, 192, YELLOW, "Average race time");
  game_time(t, total / 6);
  put(g, px, 176, 192, WHITE, t);
  put(g, px, 8, 202, YELLOW, "Average speed");
  hours = total / 216000.0;
  decimals(text, sizeof text, miles / (hours == 0 ? 1 : hours));
  snprintf(line, sizeof line, "%s Mph", text);
  put(g, px, 176, 202, RED, line);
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

static void status(struct sr *g, uint8_t *px, const struct driver *d)
{
  char line[48];

  snprintf(line, sizeof line, "%s  %ld cr", d->name, (long)d->money);
  centre(g, px, 32, WHITE, line);
  if (d->league == 5 && d->track > 1)
    snprintf(line, sizeof line, "Season complete");
  else if (d->league == 5)
    snprintf(line, sizeof line, "The Final");
  else
    snprintf(line, sizeof line, "League %ld  Track %ld  Series %ld", (long)d->league, (long)d->track, (long)d->series);
  centre(g, px, 44, GREEN, line);
  if (d->qualified)
    snprintf(line, sizeof line, "Qualified: grid %ld", (long)d->grid + 1);
  else
    snprintf(line, sizeof line, "Not qualified");
  centre(g, px, 56, d->qualified ? GREEN : GREY, line);
}

static void results(struct sr *g, uint8_t *px, const struct front *f)
{
  static const char *const nth[] = { "1st", "2nd", "3rd", "4th", "5th", "6th", "7th" };
  const struct result *r;
  char line[48];
  char t[16];
  int i;
  int y;

  r = &f->r;
  centre(g, px, 24, YELLOW, kind_name[f->kind]);
  if (r->incomplete)
  {
    centre(g, px, 100, RED, f->kind == GAME_QUALIFY ? "Qualify Incomplete" : "Race Incomplete");
    return;
  }
  for (i = 0, y = 56; i < r->n; i++, y += 14)
  {
    if (f->kind == GAME_KILLER)
      snprintf(t, sizeof t, "%ld lives", (long)r->time[i]);
    else
      game_time(t, r->time[i]);
    put(g, px, 24, y, i == r->place ? YELLOW : WHITE,
        f->kind == GAME_KILLER ? (i == r->place ? "Winner" : "") : f->kind == GAME_PRACTICE ? "Best lap" : nth[i]);
    put(g, px, 72, y, i == r->place ? YELLOW : WHITE, r->name[i]);
    put(g, px, 224, y, i == r->place ? YELLOW : WHITE, t);
  }
  y += 14;
  if (r->suspended)
  {
    centre(g, px, y, RED, "Race Marshalls have suspended");
    centre(g, px, y + 10, RED, "this session for the casualties");
    return;
  }
  if (r->award > 0)
  {
    snprintf(line, sizeof line, "%s %ld cr", f->kind == GAME_QUALIFY ? "Bonus" : "Prize", (long)r->award);
    centre(g, px, y, GREEN, line);
  }
  if (r->advance)
    centre(g, px, y + 12, GREEN, f->d.track == 1 ? "League Advance" : "Track Advance");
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

/* FNf: at most two decimals, cut off. */
static void decimal(char *out, size_t n, int32_t hundredths)
{
  snprintf(out, n, "%ld.%02ld", (long)(hundredths / 100), (long)(hundredths % 100));
  if (out[strlen(out) - 1] == '0')
    out[strlen(out) - 1] = '\0';
  if (out[strlen(out) - 1] == '0')
    out[strlen(out) - 2] = '\0';
}

/* PROCla: the race series table, a row of the 17 tracks for each series
 * coloured by league, the tracks reached marked, the grid place once
 * qualified; then the driver statistics (the original shows them one page
 * after another).
 */
static void series(struct sr *g, uint8_t *px, const struct front *f)
{
  static const int now[5] = { RED, GREEN, 8, WHITE, WHITE };
  static const int then[5] = { 0, 3, BLUE, YELLOW, GREY };
  static const char *const nth[] = { "Pole", "2nd", "3rd", "4th", "5th", "6th" };
  static const char *const label[14] =
  {
    "Driving time", "Distance driven", "Crashes", "Best average speed", "Practice sessions",
    "Qualify sessions", "Race sessions", "Pole positions", "Race 1st places", "Race 2nd places",
    "Race 3rd places", "Killer games played", "Killer games won", "Killer win percentage"
  };
  const struct driver *d;
  int32_t s[5];
  char line[48];
  char num[16];
  int32_t v[14];
  int n;
  int t;
  int x;
  int y;
  int at;
  int i;

  d = &f->d;
  centre(g, px, 24, WHITE, "RACE SERIES TABLE");
  for (i = 0; i < 4; i++)
  {
    snprintf(line, sizeof line, "L%d", i + 1);
    put(g, px, 80 + i * 48, 40, GREY, line);
  }
  put(g, px, 272, 40, GREY, "F");
  for (n = 1; n <= 2; n++)
  {
    y = 40 + n * 14;
    game_season(d, n, s);
    snprintf(line, sizeof line, "Series %d", n);
    put(g, px, 8, y, n == d->series ? WHITE : GREY, line);
    at = (s[0] - 1) * 4 + s[1];
    for (t = 1; t <= 17; t++)
    {
      x = 80 + (t - 1) * 12;
      box(px, x + 2, y + 2, 10, 8, BLACK);
      box(px, x, y, 10, 8, (n == d->series ? now : then)[(t - 1) / 4]);
      if (t <= at)
        box(px, x + 3, y + 2, 4, 4, BLACK);
      if (t == at)
        box(px, x + 4, y - 3, 2, 3, s[3] ? YELLOW : WHITE);
    }
    if (s[3] && s[2] >= 0 && s[2] < 6)
      put(g, px, 288, y, n == d->series ? YELLOW : GREY, nth[s[2]]);
  }
  centre(g, px, 92, WHITE, "DRIVER STATISTICS");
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
  for (i = 0, y = 108; i < (d->killers > 0 ? 14 : 12); i++, y += 10)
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
    snprintf(line, sizeof line, "%s%s", num, i == 1 ? " M" : i == 3 ? " Mph" : i == 13 ? "%" : "");
    put(g, px, 16, y, i < 4 ? WHITE : i < 11 ? YELLOW : GREEN, label[i]);
    put(g, px, 208, y, i < 4 ? WHITE : i < 11 ? YELLOW : GREEN, line);
  }
}

void front_scroll(struct sr *g, uint8_t *px, int entry, int32_t up)
{
  uint8_t  top[8 * FRONT_W];
  char     text[64];
  uint32_t p;
  int32_t  y;
  int      n;
  int      i;

  memcpy(top, px, sizeof top);  /* Zb% draws no glyph rows into the top 0x500 bytes */
  p = 0x6C254u + (uint32_t)rd32(g, 0x6C254u + (uint32_t)entry * 4);
  for (; rd8(g, p) != 0xFF; p += 3 + (uint32_t)n)
  {
    n = rd8(g, p + 2);
    y = rd8(g, p) * 8 - up;
    if (y < 0 || y >= 0xF6)
      continue;
    for (i = 0; i < n && i < 63; i++)
      text[i] = (char)(rd8(g, p + 3 + (uint32_t)i) + 32);
    text[i] = '\0';
    put(g, px, rd8(g, p + 1) * 2, y, WHITE, text);
  }
  memcpy(px, top, sizeof top);
}

void front_browse(struct sr  *g,
                  uint8_t    *px,
                  const char *name,
                  int         slot,
                  int         rating,
                  const char *word)
{
  static const char *const nth[] = { "1st", "2nd", "3rd", "4th", "5th", "6th" };
  char line[48];

  snprintf(line, sizeof line, "Entrant : %s", name);  /* line 13380 */
  centre(g, px, 70, YELLOW, line);
  snprintf(line, sizeof line, "POSITION %s", nth[slot]);
  centre(g, px, 150, WHITE, line);
  snprintf(line, sizeof line, "RATING : %d (%s)", rating, word);
  centre(g, px, 162, 4, line);
  /* PROCb's buttons, as keys */
  put(g, px, 8, 220, WHITE, slot > 0 ? "< Previous" : "");
  put(g, px, 264, 220, WHITE, slot < 5 ? "Next >" : "");
  centre(g, px, 236, WHITE, "Return Play I Info P Perf A Advice");
}

void front_entrants(struct sr           *g,
                    uint8_t             *px,
                    const struct driver *d,
                    int                  league,
                    int                  track,
                    int                  player)
{
  static const char *const nth[] = { "1st", "2nd", "3rd", "4th", "5th", "6th" };
  char    line[48];
  char    text[49];
  int32_t s[6][STATS];
  int32_t best_engine;
  int32_t best_grip;
  int     i;
  int     y;

  memset(px, FRONT_CLEAR, FRONT_W * FRONT_H);
  text_at(g, text, sizeof text, 0x5A84Cu + 24);
  snprintf(line, sizeof line, "Track : %s", text);  /* line 13910 */
  centre(g, px, 28, YELLOW, line);
  best_engine = -1;
  best_grip = -1;
  for (i = 0; i < 6; i++)   /* u and v: the best engine / 3 and tyres / 2 */
  {
    game_stats(g, d, i, player, s[i]);
    if (s[i][0] / 3 > best_engine)
      best_engine = s[i][0] / 3;
    if (s[i][1] / 2 > best_grip)
      best_grip = s[i][1] / 2;
  }
  put(g, px, 8, 76, GREY, "Pos Rating Engine Tyres Nitro");
  put(g, px, 8, 88, GREY, "Red: the best engine and tyres");
  put(g, px, 8, 100, GREY, "and nitro with a turbo boost");
  for (i = 0; i < 6; i++)
  {
    y = 124 + i * 16;
    put(g, px, 8, y, WHITE, nth[i]);
    snprintf(line, sizeof line, "%4d", game_rating(g, d, league, track, i, player));
    put(g, px, 40, y, GREY, line);
    snprintf(line, sizeof line, "%3d", (int)(s[i][0] / 3));
    put(g, px, 96, y, s[i][0] / 3 >= best_engine ? RED : YELLOW, line);
    snprintf(line, sizeof line, "%3d", (int)(s[i][1] / 2));
    put(g, px, 144, y, s[i][1] / 2 >= best_grip ? RED : GREEN, line);
    snprintf(line, sizeof line, "%3d", (int)s[i][2]);
    put(g, px, 192, y, s[i][3] == 1 ? RED : WHITE, line);
    put(g, px, 232, y, WHITE, game_entrant(g, d, league, track, i, player));
  }
  centre(g, px, 236, WHITE, "Return or Escape: back");
}

void front_performance(struct sr           *g,
                       uint8_t             *px,
                       const struct driver *d,
                       int                  league,
                       int                  track,
                       int                  slot,
                       int                  player)
{
  static const char *const item[] = { "Engine", "Tyres", "Nitro", "Turbo boost", "Rating" };
  char    line[48];
  int32_t s[STATS];
  int32_t v[5];
  struct gear_run run;
  int i;

  memset(px, FRONT_CLEAR, FRONT_W * FRONT_H);
  game_stats(g, d, slot, player, s);
  game_gear_run(s + 4, s[0], 1, &run);  /* FNq: N%!12 = 1 */
  snprintf(line, sizeof line, "Entrant : %s", game_entrant(g, d, league, track, slot, player));
  centre(g, px, 28, YELLOW, line);
  v[0] = s[0] / 3;  /* line 14050 */
  v[1] = s[1] / 2;
  v[2] = s[2];
  v[3] = s[3];
  v[4] = game_rating(g, d, league, track, slot, player);
  for (i = 0; i < 5; i++)
  {
    put(g, px, 64, 64 + i * 16, GREY, item[i]);
    snprintf(line, sizeof line, "%4ld", (long)v[i]);
    put(g, px, 208, 64 + i * 16, i == 0 ? WHITE : i == 1 ? 8 : i == 3 ? YELLOW : GREEN, line);
  }
  for (i = 0; i < 4; i++)
  {
    snprintf(line, sizeof line, "Gear %d at %3ld mph", i + 2, (long)s[4 + i]);
    centre(g, px, 160 + i * 12, WHITE, line);
  }
  snprintf(line, sizeof line, "Top speed %ld mph", (long)run.top);
  centre(g, px, 212, GREEN, line);
  centre(g, px, 236, WHITE, "Return or Escape: back");
}

void front_advice(struct sr *g, uint8_t *px)
{
  memset(px, FRONT_CLEAR, FRONT_W * FRONT_H);
  info(g, px);
  centre(g, px, 236, WHITE, "Return or Escape: back");
}

void front_video(struct sr *g, uint8_t *px, const char *date)
{
  char     line[48];
  char     type[16];
  uint32_t at;
  int      i;
  int32_t  n;

  /* FNK: the name at ap% (&715D8) + 16 * !pd%, up to a character below '0' */
  at = 0x715D8u + (uint32_t)rd32(g, 0x7BCD4) * 16;
  for (i = 0; i < 15 && rd8(g, at + (uint32_t)i) > 47; i++)
    type[i] = (char)rd8(g, at + (uint32_t)i);
  type[i] = '\0';
  box(px, 37, 80, 250, 125, 1);
  box(px, 34, 77, 250, 125, 3);
  box(px, 34, 77, 250, 1, BLACK);
  box(px, 34, 201, 250, 1, BLACK);
  box(px, 34, 77, 1, 125, BLACK);
  box(px, 283, 77, 1, 125, BLACK);
  snprintf(line, sizeof line, "Video type : %s", type);
  centre(g, px, 85, YELLOW, line);
  snprintf(line, sizeof line, "DATED %s", date);
  centre(g, px, 110, WHITE, line);
  snprintf(line, sizeof line, "Number of players : %d", (int)rd32(g, 0x7BDE8));
  centre(g, px, 123, YELLOW, line);
  snprintf(line, sizeof line, "Player 1 : %s", name_at(g, 0x7BDF4));
  centre(g, px, 148, RED, line);
  if (rd32(g, 0x7BDE8) == 2)
  {
    snprintf(line, sizeof line, "Player 2 : %s", name_at(g, 0x7BE04));
    centre(g, px, 160, RED, line);
  }
  snprintf(line, sizeof line, "(Series %d)", (int)rd32(g, 0x7BD10));
  centre(g, px, 175, YELLOW, line);
  n = rd32(g, 0x7BDF0);  /* FNn(!sd%) */
  snprintf(line, sizeof line, "Recording Length %02d:%02d.%d", (int)(n / 600 % 60), (int)(n / 10 % 60), (int)(n % 10));
  centre(g, px, 185, 8, line);
}

void front_draw(struct sr          *g,
                const struct front *f,
                uint8_t            *px,
                const char *const   bound[BINDINGS])
{
  static const char *const gear_name[] = { "2nd gear", "3rd gear", "4th gear", "5th gear" };
  static const char *const optimise_name[] = { "High top speed", "Acceleration", "Mid range power", "Top range power" };
  const struct driver *d;
  char    line[48];
  int32_t v[GARAGE_ITEMS];
  int     i;
  int     y;
  struct gear_run run;

  d = &f->d;
  memset(px, BLACK, FRONT_W * FRONT_H);
  centre(g, px, 8, RED, "STUNT RACER 2000");
  switch (f->screen)
  {
  case MAIN:
    status(g, px, d);
    for (i = 0; i < rows(f, MAIN); i++)
      row(g, px, f, i, 74 + i * 12, main_row[i]);
    snprintf(line, sizeof line, "%d of 2", f->who + 1);
    put(g, px, 152, 74 + 8 * 12, GREEN, line);
    break;
  case PRACTICE:
    status(g, px, d);
    for (i = 0; i < rows(f, PRACTICE); i++)
      row(g, px, f, i, 80 + i * 14, f->two ? two_row[i] : practice_row[i]);
    if (f->two)
    {
      snprintf(line, sizeof line, "%2ld", (long)f->lives);
      put(g, px, 232, 80 + 4 * 14, GREEN, line);
    }
    i = rows(f, PRACTICE) - 5;
    snprintf(line, sizeof line, "%ld", (long)f->practice_league);
    put(g, px, 232, 80 + i * 14, GREEN, line);
    snprintf(line, sizeof line, "%ld", (long)f->practice_track);
    put(g, px, 232, 80 + (i + 1) * 14, GREEN, line);
    break;
  case STORY:   /* PROCgb (line 12510): the driver's name over the view */
    memset(px, BLACK, FRONT_W * FRONT_H);
    centre(g, px, 24, YELLOW, d->name);
    break;
  case RESULTS:
    results(g, px, f);
    centre(g, px, 236, GREY, "Return: menu  R: replay  S: save");
    break;
  case GARAGE:
    status(g, px, d);
    v[0] = d->grip;
    v[1] = d->engine;
    v[2] = d->nitro;
    v[3] = d->turbo;
    v[4] = d->scanner;
    v[5] = d->qualified ? d->grid + 1 : 0;
    v[6] = d->sabotage;
    for (i = 0, y = 80; i < GARAGE_ITEMS; i++, y += 14)
    {
      row(g, px, f, i, y, garage_row[i]);
      snprintf(line, sizeof line, "%4ld cr", (long)game_price[i]);
      put(g, px, 152, y, GREY, line);
      snprintf(line, sizeof line, "%3ld", (long)v[i]);
      put(g, px, 232, y, GREEN, line);
    }
    row(g, px, f, GARAGE_ITEMS, y, "Back");
    centre(g, px, 220, GREY, "Right buys, left sells");
    break;
  case GEARS:
    status(g, px, d);
    for (i = 0, y = 72; i < 4; i++, y += 13)
    {
      row(g, px, f, i, y, gear_name[i]);
      snprintf(line, sizeof line, "%3ld", (long)d->gear[i]);
      put(g, px, 232, y, GREEN, line);
    }
    for (i = 0; i < 4; i++, y += 13)
      row(g, px, f, 4 + i, y, optimise_name[i]);
    row(g, px, f, 8, y, f->full ? "Nitro (Full)" : "Nitro (1/3)");
    row(g, px, f, 9, y + 13, "Back");
    game_gear_run(d->gear, d->engine, f->full, &run);
    snprintf(line, sizeof line, "Top speed %ld mph", (long)run.top);
    centre(g, px, 204, GREEN, line);
    if (f->row < 8)
      centre(g, px, 220, GREY, f->row < 4 ? "Left and right change speed" : "Search for gears: 50 cr");
    break;
  case KEYS:
    for (i = 0, y = 32; i < BINDINGS; i++, y += 14)
    {
      snprintf(line, sizeof line, "P%d %s", i / CONTROLS + 1, front_control[i % CONTROLS]);
      row(g, px, f, i, y, line);
      put(g, px, 152, y, f->bind == i ? YELLOW : GREEN, f->bind == i ? "Press a key" : bound[i]);
    }
    row(g, px, f, BINDINGS, y, "Back");
    break;
  case OPTIONS:
    /* line 15340: La$ and Ma$ for "Do not press" */
    for (i = 0, y = 66; i < 14; i++, y += 12)
      row(g, px, f, i, y, i != 10 ? option_row[i] : f->pressed ? "Do not press again" : "Do not press");
    put(g, px, 176, 66 + 12 * 10, GREEN, f->pressed ? "!!" : "!");
    put(g, px, 176, 66 + 12 * 9, GREEN, f->fast ? "On" : "Off");
    put(g, px, 176, 66 + 12 * 7, GREEN, volume_name[f->volume]);
    put(g, px, 176, 66 + 12 * 8, GREEN, f->sound_fx ? "On" : "Off");
    put(g, px, 176, 66 + 12 * 5, GREEN, detail_name[f->detail]);
    put(g, px, 176, 66 + 12 * 6, GREEN, f->car_detail ? "High" : "Amiga");
    snprintf(line, sizeof line, "%d", (int)f->series);
    put(g, px, 176, 66 + 12 * 4, GREEN, line);
    put(g, px, 176, 66 + 12 * 3, GREEN, f->pictures ? "On" : "Off");
    put(g, px, 176, 66, GREEN, f->menu_music ? "On" : "Off");
    put(g, px, 176, 66 + 12, GREEN, f->drive_music ? "On" : "Off");
    put(g, px, 176, 66 + 12 * 2, GREEN, tune_name[f->tune]);
    break;
  case NAME:
    centre(g, px, 80, WHITE, "Enter your name");
    snprintf(line, sizeof line, "%s_", f->name);
    centre(g, px, 100, YELLOW, line);
    break;
  case SERIES:
    series(g, px, f);
    break;
  case INFO:
    info(g, px);
    break;
  case MAP:
    map(g, px, f);
    break;
  case VIDEO:
    snprintf(line, sizeof line, f->saving ? "Save %s as" : "Load %s", f->drivers ? "driver" : "video");
    centre(g, px, 80, WHITE, line);
    snprintf(line, sizeof line, "%s_", f->file);
    centre(g, px, 100, YELLOW, line);
    /* FNy: "n Videos On Disc" (saving) or "Available", four a row */
    if (f->listed > 0)
      snprintf(line, sizeof line, "%d %s%s %s", f->listed, f->drivers ? "Driver" : "Video",
               f->listed > 1 ? "s" : "", f->saving ? "On Disc" : "Available");
    else
      snprintf(line, sizeof line, "No Files %s", f->saving ? "On Disc" : "Available");
    centre(g, px, 118, YELLOW, line);
    for (i = 0; i < f->listed; i++)
      put(g, px, i % 4 * 80, 132 + i / 4 * 9, WHITE, f->list[i]);
    centre(g, px, 228, GREY, "Return: OK   Escape: back");
    break;
  }
  if (f->note != NULL)
    centre(g, px, 236, RED, f->note);
}
