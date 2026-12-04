/* runimage.c -- the game's shell: intro, front end, sessions and attract modes */

/* !RunImage, the original's BASIC shell, around the engine: the intro, the
 * front end's screens over the pictures, the entrant browser, the sessions,
 * the wipes and the attract modes. The front-end loop runs at 50 Hz; the race
 * loop runs at 10 Hz. It runs on a host's callbacks (sr2000.h) and knows
 * nothing of the platform.
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <sys/stat.h>
#ifdef _MSC_VER
#include "win_dirent.h"
#else
#include <dirent.h>
#endif
#ifdef _MSC_VER
#define strcasecmp _stricmp
#else
#include <strings.h>
#endif

#include "front.h"
#include "game.h"
#include "intro.h"
#include "load.h"
#include "addr.h"
#include "mem.h"
#include "music.h"
#include "race.h"
#include "sound.h"
#include "sr2000.h"

#define W SR_W
#define H SR_H

#define MENU_FRAME_MS 20  /* front-end frames at 50 Hz */
#define RACE_FRAME_MS 100 /* the race loop waits for 5 vsyncs at 50 Hz */
#define BACKDROP_FRAME_MS 100 /* track-view camera zoom at 10 Hz */
#define ZOOM_PITCH 3328 /* FNk (line 13230): qb% = 3, FNH's fast machine (else 2560) */
#define SCREEN_BASE 0x5ACBCu
#define BANK 0x5AD78u
#define NO_TUNE -2
#define PIC1_MS 5000    /* Intro/Pic1 shows while runimage loads the game */
#define BORDER 8        /* the frame standing for the border, in pixels */

/* The race palette as VIDC1 words (&BGR, 4 bits a gun), from the kernel's
 * copy at &1388 in an emulator dump.
 */
static const uint16_t vidc[16] =
{
  0x008, 0x00A, 0x00F, 0x050, 0x0A0, 0x0F0, 0x500, 0xA00,
  0xF44, 0x000, 0x555, 0x666, 0x0FF, 0xF83, 0x181, 0xFFF
};

/* PROClb's wipe (lb_frame). */
struct lb
{
  uint32_t   at;
  int      times;
  int      done;   /* the steps shown, up to 128 times `times` */
  uint32_t src[W * H];
  uint32_t dst[W * H];
};

/* FNk (line 13140): the entrant browser before a race, from the camera car
 * (Qf%!24) over the grid. vn%'s flight from one car to another is a path
 * of 24 frames, one each pass of the main loop.
 */
enum { FLIGHT = 24 };
struct browse
{
  int     on;
  int     info;   /* 1: PROCib's table is showing, 2: the advice, 3: PROCjb */
  int     slot;   /* J%: the car looked at */
  int     to;     /* sn%: the car the flight goes to */
  int     step;   /* the flight's frame, or -1 */
  int     player;   /* a%(i%, 25): the player's grid slot */
  int     player2;  /* a%(2, 25) when two race (FNe's Yb% = 2), else -1 */
  int     button;   /* the button chosen (front_browse_key) */
  int     league;
  int     track;
  int32_t path[FLIGHT][5];  /* Ac%: w%!56, !100, !104, !60 and !240 */
  int32_t saved[4];   /* PROChb: wn%, xn%, yn% and zn% */
};

/* FNk(TRUE) (lines 13170-13260): the view behind a screen such as Track
 * information. Car 0 is the camera, turned to 180 * 16 on the grid, and it
 * zooms in over 17 frames, its distance (w%!240) from 3 + 16 * 16 to 3 and
 * its height (w%!60) from 200 + 16 * 16 to 200.
 */
struct backdrop
{
  int on;
  int step;   /* on%: 16 down to 0, then -1 */
  int still;  /* FNk(FALSE): one frame, no zoom or its sounds */
};

/* The shell's state, apart from the game's. */
struct runimage
{
  struct sr            *g;
  const struct sr_host *h;
  uint32_t              pal[16];
  char                  driver_path[1024];
  char                  driver2_path[1024];
  char                  options_path[1024];
  char                  config_path[1024];  /* the player's Code.Config */
  uint8_t               pic[9][W * H]; /* picture's */
  int                   pic_state[9];  /* 0 not tried, 1 loaded, -1 failed */
  struct lb             lb;
  uint32_t              px[W * H];  /* the screen last shown */
  uint32_t              out[W * H]; /* px with the pointer over it */
  uint8_t               ptr[256];   /* Code.Ptr's shape, or 0s */
  int                   ptr_x;      /* the pointer, or -1 before the mouse moves */
  int                   ptr_y;
  uint32_t              was[W * H]; /* the screen before a reveal */
  uint32_t              reveal_at;  /* when the reveal started, or 0 */
  int                   typing;     /* the next screen shown has PROCa's typed titles */
  uint32_t              typed_at;   /* when PROCa's typing started, or 0 */
  int                   clicked;    /* the letters typed so far */
  uint32_t              fade_at;    /* when PROCia's fade started, or 0 */
  uint32_t              slide_at;   /* when h% A%=6's slide started, or 0 */
  uint32_t              wb_at;      /* when wb%'s wipe started, or 0 */
  uint32_t              scroll_at;  /* when h% A%=8's scroll started, or 0 */
  uint32_t              strips_at;  /* when h% A%=5's strips started, or 0 */
  int                   wb_next;    /* wb% once the race's results are shown */
  int                   wb_done;    /* wb%'s steps run on was */
  int                   playing;    /* the tune playing */
  struct intro          intro;
  uint8_t               intro_px[INTRO_W * INTRO_H];
  uint32_t              intro_argb[INTRO_W * INTRO_H];
  int32_t               attract_frames;
  struct browse         browse;
  struct backdrop       backdrop;
  struct front          f;
  uint8_t               menu[W * H];
  uint8_t               text[W * H]; /* the menu's text, to outline over the view */
};

/* ----- the host ----- */

static uint32_t ticks(const struct runimage *p)
{
  return p->h->ticks(p->h->opaque);
}

static void show(const struct runimage *p,
                 const uint32_t        *px,
                 int                    w,
                 int                    save)
{
  p->h->draw(p->h->opaque, px, w, save);
}

static void delay(const struct runimage *p, uint32_t ms)
{
  p->h->delay(p->h->opaque, ms);
}

static void lock(const struct runimage *p)
{
  p->h->lock(p->h->opaque);
}

static void unlock(const struct runimage *p)
{
  p->h->unlock(p->h->opaque);
}

/* ----- the shell ----- */

/* The Options screen's settings (runimage keeps them with its config, PROCZ). */
static void save_options(const char *path, const struct front *f)
{
  FILE *o;

  o = fopen(path, "w");
  if (o == NULL)
    return;
  fprintf(o, "%d %d %d %d %d %d %d %d %d %d %d %d\n", f->menu_music, f->drive_music, f->tune, f->pictures,
          (int)f->series, f->detail, f->car_detail, f->volume, f->sound_fx, f->fast, f->speaker, f->save_status);
  fclose(o);
}

static void load_options(const char *path, struct front *f)
{
  FILE *o;
  int v[12];

  o = fopen(path, "r");
  if (o == NULL)
    return;
  if (fscanf(o, "%d %d %d %d", &v[0], &v[1], &v[2], &v[3]) == 4 && v[2] >= 0 && v[2] <= 2)
  {
    f->menu_music = v[0] != 0;
    f->drive_music = v[1] != 0;
    f->tune = v[2];
    f->pictures = v[3] != 0;
    if (fscanf(o, "%d", &v[4]) == 1 && (v[4] == 1 || v[4] == 2))
      f->series = v[4];
    if (fscanf(o, "%d %d", &v[5], &v[6]) == 2 && v[5] >= 0 && v[5] <= 3)
    {
      f->detail = v[5];
      f->car_detail = v[6] != 0;
    }
    if (fscanf(o, "%d %d", &v[7], &v[8]) == 2 && v[7] >= 0 && v[7] <= 4)
    {
      f->volume = v[7];
      f->sound_fx = v[8] != 0;
    }
    if (fscanf(o, "%d", &v[9]) == 1)
      f->fast = v[9] != 0;
    if (fscanf(o, "%d", &v[10]) == 1)
      f->speaker = v[10] != 0;
    if (fscanf(o, "%d", &v[11]) == 1)
      f->save_status = v[11] != 0;
  }
  fclose(o);
}

/* Code.Config's 14 bytes (PROCZ, lines 16100-16110): Ub%, M%, W%, _f%,
 * pp%, ma%, cb%, tp%, ib%, la%, na%, d%, oa% and 1.
 */
static int save_config(const char *path, const struct front *f)
{
  uint8_t c[14];
  FILE   *o;
  int     bad;

  c[0] = (uint8_t)f->save_status;
  c[1] = (uint8_t)f->menu_music;
  c[2] = (uint8_t)f->drive_music;
  c[3] = (uint8_t)f->pictures;
  c[4] = (uint8_t)f->speaker;
  c[5] = (uint8_t)f->fast;
  c[6] = (uint8_t)f->volume;
  c[7] = f->second ? 2 : 1;   /* tp%: a%(2,2) */
  c[8] = (uint8_t)f->tune;
  c[9] = (uint8_t)f->sound_fx;
  c[10] = (uint8_t)f->detail;
  c[11] = (uint8_t)f->series;
  c[12] = (uint8_t)f->car_detail;
  c[13] = 1;
  o = fopen(path, "wb");
  if (o == NULL)
    return -1;
  bad = fwrite(c, 1, sizeof c, o) != sizeof c;
  return fclose(o) != 0 || bad ? -1 : 0;
}

/* PROCV(FALSE) (lines 15880-15930): the player's Code.Config, or the
 * game's; tp% loads no players from the button. ponytail: z%?13 = 0's
 * Auto Config (PROCub) is left out, the settings taken as they are.
 */
static int load_config(const char *path, const char *dir, struct front *f)
{
  uint8_t c[14];
  FILE   *o;
  size_t  got;

  got = 0;
  o = fopen(path, "rb");
  if (o != NULL)
  {
    got = fread(c, 1, sizeof c, o);
    fclose(o);
  }
  if (o == NULL && load_config_file(dir, c) == 0)
    got = sizeof c;
  if (got != sizeof c || c[6] > 4 || c[8] > 2 || c[10] > 3 || c[11] < 1 || c[11] > 2)
    return -1;
  f->save_status = c[0] != 0;
  f->menu_music = c[1] != 0;
  f->drive_music = c[2] != 0;
  f->pictures = c[3] != 0;
  f->speaker = c[4] != 0;
  f->fast = c[5] != 0;
  f->volume = c[6];
  f->tune = c[8];
  f->sound_fx = c[9] != 0;
  f->detail = c[10];
  f->series = c[11];
  f->car_detail = c[12] != 0;
  front_series(f);
  return 0;
}

/* MODE 13's default palette: a byte is B3 G3 G2 R3 B2 R2 and a tint in
 * bits 1-0 that each gun shares.
 */
static uint32_t mode13(int c)
{
  int t;
  int red;
  int green;
  int blue;

  t = c & 3;
  red = (c >> 1 & 8) | (c & 4) | t;
  green = (c >> 3 & 12) | t;
  blue = (c >> 4 & 8) | (c >> 1 & 4) | t;
  return 0xFF000000u | (uint32_t)red * 0x110000u | (uint32_t)green * 0x1100u | (uint32_t)blue * 0x11u;
}

/* Mode 13's byte for GCOL c (%BBGGRR) with tint t (0-3, TINT t << 6) */
static int gcol13(int c, int t)
{
  return (c & 1) << 2 | (c & 14) << 3 | (c & 16) >> 1 | (c & 32) << 2 | t;
}

/* Pictures/Pic2-8 and Intro/Pic1 (picture 1), loaded when first shown;
 * NULL if missing. Pic2-8 get PROCU(TRUE)'s bevelled frame (line 15060):
 * five nested rectangles in GCOL 21, 42, 63, 42 and 21, the outermost
 * from OS units 0, 4 to 1276, 1020, so the bottom row is left bare.
 */
static const uint8_t *picture(struct runimage *p, int n)
{
  char     name[32];
  uint8_t *pic;
  int      k;
  int      c;
  int      i;

  if (n < 1 || n > 8)
    return NULL;
  if (p->pic_state[n] == 0)
  {
    snprintf(name, sizeof name, n == 1 ? "Intro/Pic%d" : "Pictures/Pic%d", n);
    p->pic_state[n] = load_unpacked(p->h->dir, name, p->pic[n], W * H) == 0 ? 1 : -1;
    pic = p->pic[n];
    for (k = 0; k < 5 && n > 1 && p->pic_state[n] == 1; k++)
    {
      c = gcol13(k == 2 ? 63 : k & 1 ? 42 : 21, 0);
      for (i = k; i < W - k; i++)
        pic[k * W + i] = pic[(H - 2 - k) * W + i] = (uint8_t)c;
      for (i = k; i < H - 1 - k; i++)
        pic[i * W + k] = pic[i * W + W - 1 - k] = (uint8_t)c;
    }
  }
  return p->pic_state[n] == 1 ? p->pic[n] : NULL;
}

/* Vb% (&7460C) and its step &746E4: the screen squeezed to its middle row,
 * one of 32 steps a vsync, from the table at &74550. A step fills the rows
 * 0 to n-1 and f to f+n-1 with colour 9, then copies the source rows whose
 * mask bit is set (the top bit first) to the rows from d down. A%=1 runs
 * the steps 0 to 31, the picture going; A%=2 runs 31 to 0, coming back.
 */
static const struct
{
  int16_t d, f, n;
  unsigned char mask[33];
} wipe_table[32] =
{
  {0, 255, 0, "\xFF\xFF\xFF\xFF\xFF\xFF\xFF\xFF\xFF\xFF\xFF\xFF\xFF\xFF\xFF\xFF\xFF\xFF\xFF\xFF\xFF\xFF\xFF\xFF\xFF\xFF\xFF\xFF\xFF\xFF\xFF\xFF"},
  {1, 255, 1, "\xFF\xFF\xFF\xFF\xFF\xFF\xFF\xFF\xFF\xFF\xFF\xFF\xFF\xFF\xFF\xFF\xFF\xFF\xFF\xFF\xFF\xEF\xFF\xFF\xFF\xFF\xFF\xFF\xFF\xFF\xFF\xFF"},
  {2, 254, 2, "\xFF\xFF\xFF\xFF\xFF\xFF\xFF\xFF\xFF\xFF\xFF\xFF\xFF\xF7\xFF\xFF\xFF\xFF\xFF\xFF\xFF\xFF\xFF\xFF\xFF\xFF\xFF\xFF\xFF\xFF\xBF\xFF"},
  {2, 254, 2, "\xFF\xFF\xFF\xFF\xFF\xFF\xFF\xFF\xFF\xFF\xFE\xFF\xFF\xFF\xFF\xFF\xFE\xFF\xFF\xFF\xFF\xFF\xFF\xFF\xFF\xFF\xFF\xFF\xFF\xFF\xFE\xFF"},
  {3, 252, 3, "\xFF\xFF\xFF\xFF\x7F\xFF\xFF\xFF\xFF\xFF\xFF\xFF\xFF\xBF\xFF\xFF\xFF\xFF\xFF\xFF\xFF\xFF\xEF\xFF\xFF\xFF\xFF\xFF\xFF\xFF\xFF\xF7"},
  {4, 251, 4, "\xFF\xFF\xFF\xFF\xFF\xFF\xBF\xFF\xFF\xF7\xFF\xFF\xFD\xFF\xFF\xFF\xFF\xFF\xFF\xFF\xFF\xFF\xBF\xFF\xFF\xEF\xFF\xFF\xFD\xFF\xFF\xFF"},
  {4, 251, 4, "\xFE\xFF\xFF\xFF\xFE\xFF\xFF\xFF\xFF\xFF\xFF\xFF\xFF\xFF\xFF\x7F\xFF\xFF\xFF\x7F\xFF\xFF\xFF\x7F\xFF\xFF\xFF\xBF\xFF\xFF\xFF\xBF"},
  {6, 249, 6, "\x7F\xFF\xFF\xFF\xFF\xBF\xFF\xFF\xFF\xFF\xDF\xFF\xFB\xFF\xFF\xEF\xFF\xFD\xFF\xFF\xFF\xFF\xFE\xFF\xFF\xFF\x7F\xFF\xEF\xFF\xFF\xBF"},
  {7, 248, 7, "\xFF\xEF\xFF\xFF\xEF\xFF\xFF\xFE\xFF\xFF\xFE\xFF\xFF\xFE\xFF\xEF\xFE\xFF\xEF\xFF\xFF\xEF\xFF\xFF\xEF\xFF\xFF\xFE\xFF\xFF\xFE\xFF"},
  {8, 247, 8, "\xFE\xFF\xFE\xFF\xFE\xFF\xFE\xFF\xFE\xFF\xFE\xFF\xFF\xFF\xFE\xFF\xFF\x7F\xFF\x7F\xFF\x7F\xFF\x7F\xFF\x7F\xFF\x7F\xFF\xBF\xFF\x7F"},
  {10, 245, 10, "\xBF\xFF\xF7\xFF\xFF\xEF\xFF\xFD\xEF\xFF\xFD\xBF\xFF\xFB\x7F\xFF\xFB\x7F\xFF\xEF\xFF\xFE\xDF\xFF\xFE\xDF\xFF\xFB\xDF\xFF\xF7\xFF"},
  {12, 243, 12, "\xFE\xF7\xBF\xFF\xFF\xFB\xDF\xFF\xFF\xFD\xEF\x7F\xFF\xFE\xF7\xBF\x7F\xFF\xFB\xDF\xBF\xFF\xFD\xEF\xDF\xFF\xFE\xF7\xDF\xFF\xFE\xF7"},
  {14, 241, 14, "\xDF\xBF\x7F\xFF\xFE\xFD\xF7\xEF\xDF\xBF\x7F\xFF\xFE\xFD\xFB\xEF\xEF\xBF\x7F\xFF\xFE\xFD\xFB\xF7\xEF\xDF\x7F\xFF\xFF\xFD\xFB\xF7"},
  {17, 238, 17, "\xFD\xFD\xFD\xFD\xFB\xFB\xFB\xFB\xF7\xF7\xF7\xF7\xEF\xEF\xEF\xEF\xDF\xDF\xDF\xEF\xBF\xBF\xBF\xDF\x7F\x7F\x7F\xBF\xFE\xFE\x7E\x7F"},
  {20, 235, 20, "\xBF\xDF\xF7\xFB\xDF\xF7\xFB\x7D\xEF\xFB\xFD\xBE\xFB\xFD\xBE\xDF\xFD\x7E\xDF\xEF\x7E\xDF\xEF\xF7\xBF\xEF\xF7\xFB\xEF\xF7\xFB\x7E"},
  {23, 232, 23, "\xEF\x7B\xDF\xF7\x7B\xDF\xF7\xBD\xDF\xF7\xBD\xEF\xF7\xBD\xEF\x7B\xBD\xEF\x7B\xDF\xEF\xFB\xDE\xF7\xFB\xDE\xF7\xBD\xDE\xF7\xBD\xEF"},
  {26, 229, 26, "\xF7\xDE\x7B\xEF\xDE\x7B\xEF\xBD\x7B\xEF\xBD\xF7\xDE\x7B\xEF\xBD\x7B\xEF\xBD\xF7\xEE\xBD\xF7\xDE\x7B\xEF\xBD\xF7\xEF\xBD\xF7\xDE"},
  {30, 225, 30, "\x7B\x77\xEF\xEE\xEE\xDE\xDD\xBB\xBB\xBB\x77\xF7\xF7\xEE\xDE\xDD\xDD\xBD\xBB\x77\x77\x77\xEF\xEE\xEE\xDD\xBD\xBB\xBB\x7B\x77\xEF"},
  {34, 221, 34, "\xBB\xBB\xDD\xDD\xEE\x76\x77\xB7\xBB\xDD\xDD\xED\x76\x77\xB7\xBB\xDD\xDD\xED\xEE\x77\xB7\xBB\xBB\xDD\xED\xEE\x76\xB7\xBB\xBB\xDD"},
  {39, 216, 39, "\xBB\xED\xB6\xDB\xED\xB6\xDB\x6E\xB6\xDB\x6E\xBB\xDD\x76\xBB\xED\x76\xDB\x6D\xB7\xDB\x6D\xB7\xDD\x6E\xB7\xDD\x76\xBB\xED\xB6\xDB"},
  {44, 211, 44, "\xB6\x6D\xDB\xB6\xDB\xB6\x6D\xDB\xDB\xD6\xB6\x6D\x6D\xDB\xB6\x6D\xB6\x6D\xDB\xB6\xB6\x6D\x5B\xDB\xDB\xB6\x6D\xDB\x6D\xDB\xB6\x6D"},
  {49, 206, 49, "\xB5\xB5\xB5\xB5\xAD\xAD\xAD\xAD\x6D\x6D\x6D\xAD\x6B\x6B\x6B\x6D\x5B\x5B\x6B\x6B\xDA\x5A\x5B\x5B\xD6\xDA\xDA\xDA\xD6\xD6\xD6\xD6"},
  {55, 200, 55, "\xAB\xB5\x5A\xAD\xD5\x6A\xAD\x56\x6A\xB5\x5A\xAB\xB5\x5A\xAD\xD6\x6A\xAD\x56\xAB\xB5\x5A\xAB\xD5\x5A\xAD\xD6\x6A\xAD\x56\xAB\xB5"},
  {61, 194, 61, "\x55\xD5\xAA\xAA\x55\xB5\xAA\x6A\x55\xAD\xAA\x5A\x55\xAB\xAA\x56\xD5\xAA\xAA\x55\xB5\xAA\x6A\x55\xAD\xAA\x5A\x55\xAA\xAA\x56\x55"},
  {67, 188, 67, "\xAA\x52\x55\x55\x55\x55\xA5\xAA\x95\xAA\xAA\x4A\xAA\xAA\x54\x55\x52\x55\x55\xA9\x55\xA5\xAA\xAA\xAA\xAA\x4A\x55\xAA\x54\x55\x55"},
  {74, 181, 74, "\x54\x4A\xA5\x52\x2A\x95\x52\xA9\x95\x4A\xA5\x54\x4A\xA5\x52\x29\x95\x52\xA9\x54\x4A\xA5\x54\x2A\xA5\x52\x29\x95\x4A\xA9\x54\x4A"},
  {82, 173, 82, "\x25\x29\x49\x49\x92\x94\xA4\x24\x49\x4A\x52\x92\x24\x25\x29\x49\x92\x94\x94\xA4\x49\x4A\x52\x92\x24\x25\x29\x49\x92\x92\x94\xA4"},
  {90, 165, 90, "\x48\x22\x89\x24\x24\x89\x24\x92\x91\x44\x12\x49\x48\x22\x49\x24\x22\x89\x24\x92\x91\x44\x92\x48\x44\x12\x49\x24\x22\x89\x24\x92"},
  {98, 157, 98, "\x88\x88\x10\x11\x22\x22\x44\x44\x88\x08\x11\x11\x22\x42\x44\x84\x88\x10\x11\x21\x22\x44\x44\x88\x08\x11\x11\x22\x42\x44\x84\x88"},
  {107, 148, 107, "\x04\x41\x10\x04\x10\x04\x41\x10\x20\x10\x04\x41\x82\x20\x08\x82\x08\x82\x20\x08\x10\x04\x81\x20\x41\x10\x04\x41\x04\x41\x10\x04"},
  {117, 138, 117, "\x00\x04\x20\x00\x00\x02\x10\x80\x00\x01\x08\x40\x40\x00\x02\x10\x20\x00\x01\x08\x10\x80\x00\x04\x04\x20\x00\x01\x02\x10\x80\x00"},
  {127, 128, 127, "\x00\x00\x00\x00\x00\x00\x00\x00\x10\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x01\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00"},
};

static void wipe(uint32_t *dst, const uint32_t *src, int step, uint32_t fill)
{
  int i;
  int j;
  int row;

  for (i = 0; i < wipe_table[step].n; i++)
    for (j = 0; j < W; j++)
      dst[i * W + j] = dst[(wipe_table[step].f + i) * W + j] = fill;
  row = wipe_table[step].d;
  for (i = 0; i < H; i++)
    if (wipe_table[step].mask[i >> 3] & 0x80 >> (i & 7))
      memcpy(dst + row++ * W, src + i * W, W * sizeof *dst);
}

/* PROClb (line 14470), an attract mode: h% (&749F8) A%=3 B%=2 copies the
 * screen to the other bank, Vb% A%=1 wipes it away, h% A%=7 turns the other
 * bank upside down, Vb% A%=2 brings it back; then the same again, the right
 * way up. 4 times 32 vsyncs; keys wait for it. PROCtb (line 15720), "Do
 * not press" pressed again, does it five times. `at` is when it started,
 * or 0.
 */
static void lb_frame(struct runimage *p)
{
  struct lb *lb;
  uint32_t   row[W];
  int        target;
  int        i;

  lb = &p->lb;
  if (lb->done == 0)
  {
    memcpy(lb->src, p->px, sizeof lb->src);
    memcpy(lb->dst, p->px, sizeof lb->dst);
  }
  target = (int)((ticks(p) - lb->at) / 20);
  for (; lb->done <= target && lb->done < 128 * lb->times; lb->done++)
  {
    if (lb->done % 64 == 32)
      for (i = 0; i < H / 2; i++)   /* h% A%=7 (&74CB4) */
      {
        memcpy(row, lb->src + i * W, sizeof row);
        memcpy(lb->src + i * W, lb->src + (H - 1 - i) * W, sizeof row);
        memcpy(lb->src + (H - 1 - i) * W, row, sizeof row);
      }
    wipe(lb->dst, lb->src, lb->done & 32 ? 31 - (lb->done & 31) : lb->done & 31, p->pal[FRONT_CLEAR]);
  }
  memcpy(p->px, lb->dst, sizeof lb->dst);
}

/* Vb% with A%=1 (line 3940 before a session, 2940 after a video's panel,
 * 14560 before PROCmb's replay): the screen last shown wiped away, 32
 * vsyncs while keys wait. With A%=2 (`back`) the steps run the other way and
 * bring px back.
 */
static void wipe_run(struct runimage *p, int back)
{
  int step;

  memcpy(p->lb.src, p->px, sizeof p->lb.src);
  for (step = 0; step < 32; step++)
  {
    wipe(p->px, p->lb.src, back ? 31 - step : step, p->pal[FRONT_CLEAR]);
    show(p, p->px, W, 0);
    delay(p, 20);
  }
}

static void wipe_away(struct runimage *p)
{
  wipe_run(p, 0);
}

/* h% A%=1 B%=1 (&74A44): the next screens shown over the one last shown in
 * 8 by 8 blocks, 36 vsyncs. Each vsync shows the even rows of the blocks on
 * diagonals d and d + 36 (column + row), d from 35 down to 0, and the odd
 * rows of the blocks opposite them through the centre. With Fast Menu on
 * (!rp% = ma% = 1) it is a plain copy, shown at once.
 */
static void reveal(struct runimage *p)
{
  if (p->f.fast)
    return;
  memcpy(p->was, p->px, sizeof p->was);
  p->reveal_at = ticks(p) | 1;
}

static void reveal_frame(struct runimage *p)
{
  int done;
  int y;
  int x;
  int s;

  done = (int)((ticks(p) - p->reveal_at) / 20) + 1;
  if (done >= 36)
  {
    p->reveal_at = 0;
    return;
  }
  for (y = 0; y < H; y++)
    for (x = 0; x < W; x++)
    {
      s = x / 8 + y / 8;
      if (y & 1)
        s = 70 - s;
      if (35 - s % 36 >= done)
        p->px[y * W + x] = p->was[y * W + x];
    }
}

/* PROCia (line 8240), u% = 3: PROCdb fades the screen last shown to black,
 * each palette entry's 4-bit components down 1 a vsync for 16, then PROCcb
 * brings the next up from black over 15. Not with Fast Menu (ma%).
 */
static void fade(struct runimage *p)
{
  if (p->f.fast)
    return;
  memcpy(p->was, p->px, sizeof p->was);
  p->fade_at = ticks(p) | 1;
  p->reveal_at = 0;
  p->slide_at = 0;
}

/* h% A%=6 B%=1 (&74C24), u% = 1 (line 840): the main menu slides in over
 * the screen last shown in 8 strips of 32 rows, the even ones from the left
 * and the odd ones from the right, 16 pixels a vsync for 20. Not with Fast
 * Menu (ma%).
 */
static void slide(struct runimage *p)
{
  if (p->f.fast)
    return;
  memcpy(p->was, p->px, sizeof p->was);
  p->slide_at = ticks(p) | 1;
  p->reveal_at = 0;
  p->fade_at = 0;
  p->wb_at = 0;
}

/* wb% (&73DDC), u% = 5 (line 880): 220 steps, two a vsync. Step n takes
 * the screen's odd pixels a colour darker (the table at &73DB0) on rows
 * n - 6j, j from 0 to 6, of the top half (0 to 128), and its even pixels on
 * rows 255 - n + 6j of the bottom half, then shows the next screen's rows
 * n - 42 and 297 - n of each half. So two dark fronts meet in the middle.
 */
static void wb(struct runimage *p)
{
  memcpy(p->was, p->px, sizeof p->was);
  p->wb_at = ticks(p) | 1;
  p->wb_done = 0;
  p->reveal_at = 0;
  p->fade_at = 0;
  p->slide_at = 0;
}

/* h% A%=8 (&74D60), u% = 6 (line 890): the display start moves 4 rows a
 * vsync for 64 (OS_Word 22), so the screen last shown scrolls up and the
 * hidden bank, the next screen, comes up after it from below; A%=3 copies
 * it and A%=9 sets the start back. Not with Fast Menu (ma%).
 */
static void scroll(struct runimage *p)
{
  if (p->f.fast)
    return;
  memcpy(p->was, p->px, sizeof p->was);
  p->scroll_at = ticks(p) | 1;
}

static void scroll_frame(struct runimage *p)
{
  int k;

  k = 4 * (int)((ticks(p) - p->scroll_at) / 20 + 1);
  if (k >= H)
  {
    p->scroll_at = 0;
    return;
  }
  memmove(p->px + (H - k) * W, p->px, (size_t)k * W * sizeof *p->px);
  memcpy(p->px, p->was + k * W, (size_t)(H - k) * W * sizeof *p->px);
}

/* h% A%=5 (&74BC4): the 8 strips of 32 rows in pairs from the bottom, 20
 * vsyncs a pair; in each, the even strip comes in from the right and the
 * odd one from the left, 16 pixels a vsync, over the screen last shown. Not
 * with Fast Menu (ma%).
 */
static void strips(struct runimage *p)
{
  if (p->f.fast)
    return;
  memcpy(p->was, p->px, sizeof p->was);
  p->strips_at = ticks(p) | 1;
}

static void strips_frame(struct runimage *p)
{
  int      k;
  int      y;
  int      pair;
  int      shift;
  uint32_t row[W];
  int      x;

  k = (int)((ticks(p) - p->strips_at) / 20);
  if (k >= 80)
  {
    p->strips_at = 0;
    return;
  }
  for (y = 0; y < H; y++)
  {
    pair = 3 - y / 64;
    if (pair > k / 20)
    {
      memcpy(p->px + y * W, p->was + y * W, sizeof row);
      continue;
    }
    if (pair < k / 20)
      continue;
    memcpy(row, p->px + y * W, sizeof row);
    shift = (y / 32 & 1 ? 1 : -1) * 8 * (38 - 2 * (k % 20));
    for (x = 0; x < W; x++)
      p->px[y * W + x] = x - shift < 0 || x - shift >= W ? p->was[y * W + x] : row[x - shift];
  }
}

static void darker(struct runimage *p, int y, int odd)
{
  static const uint8_t down[16] = { 8, 0, 1, 2, 3, 4, 9, 6, 7, 9, 9, 10, 5, 2, 12, 12 };
  uint32_t            *v;
  int                  x;
  int                  c;

  for (x = odd; x < W; x += 2)
  {
    v = &p->was[y * W + x];
    for (c = 0; c < 16 && p->pal[c] != *v; c++)
      ;
    if (c < 16)
      *v = p->pal[down[c]];
  }
}

static void wb_frame(struct runimage *p)
{
  int target;
  int j;
  int y;

  target = (int)((ticks(p) - p->wb_at) / 20) * 2 + 1;
  if (target > 221)
  {
    p->wb_at = 0;
    return;
  }
  for (; p->wb_done < target && p->wb_done < 220; p->wb_done++)
    for (j = 0; j < 7; j++)
    {
      if (p->wb_done - 6 * j >= 0 && p->wb_done - 6 * j <= 128)
        darker(p, p->wb_done - 6 * j, 1);
      if (255 - p->wb_done + 6 * j > 128 && 255 - p->wb_done + 6 * j <= 255)
        darker(p, 255 - p->wb_done + 6 * j, 0);
    }
  for (y = 0; y < H; y++)
    if (y <= 128 ? y + 43 > p->wb_done : p->wb_done < 298 - y)
      memcpy(p->px + y * W, p->was + y * W, W * sizeof *p->px);
}

static void slide_frame(struct runimage *p)
{
  int      k;
  int      y;
  uint32_t row[W];
  int      shift;
  int      x;

  k = (int)((ticks(p) - p->slide_at) / 20) + 1;
  if (k > 20)
  {
    p->slide_at = 0;
    return;
  }
  for (y = 0; y < H; y++)
  {
    memcpy(row, p->px + y * W, sizeof row);
    shift = (y / 32 & 1 ? 1 : -1) * 8 * (40 - 2 * k);
    for (x = 0; x < W; x++)
      p->px[y * W + x] = x - shift < 0 || x - shift >= W ? p->was[y * W + x] : row[x - shift];
  }
}

static void fade_frame(struct runimage *p)
{
  const uint32_t *src;
  int             k;
  int             i;
  int             c;
  uint32_t        v;
  uint32_t        out;
  int             n;

  k = (int)((ticks(p) - p->fade_at) / 20) + 1;
  if (k > 31)
  {
    p->fade_at = 0;
    return;
  }
  src = k <= 16 ? p->was : p->px;
  for (i = 0; i < W * H; i++)
  {
    v = src[i];
    out = 0xFF000000u;
    for (c = 0; c < 24; c += 8)
    {
      n = (int)(v >> (c + 4) & 15);
      n = k <= 16 ? (n > k ? n - k : 0) : (n < k - 16 ? n : k - 16);
      out |= (uint32_t)(n * 17) << c;
    }
    p->px[i] = out;
  }
}

/* The screen last shown in a border of colour rgb, &RRGGBB (VDU 19,0,24).
 * The port has no border, so a frame round the screen stands for it.
 */
static void border(struct runimage *p, uint32_t rgb)
{
  uint32_t *px;
  int       x;
  int       y;

  px = p->lb.dst;
  memcpy(px, p->px, sizeof p->lb.dst);
  for (y = 0; y < H; y++)
    for (x = 0; x < W; x++)
      if (x < BORDER || x >= W - BORDER || y < BORDER || y >= H - BORDER)
        px[y * W + x] = 0xFF000000u | rgb;
  show(p, px, W, 0);
}

/* PROCta (lines 1510-1560): Quit turns the border red (VDU 19,0,24) for a
 * second, and Return or a button pressed again in it confirms; then the
 * red fades to black over 16 vsyncs. Otherwise the border goes back. 1 to
 * quit (or the window closed).
 */
static int confirm(struct runimage *p)
{
  struct sr_event ev;
  uint32_t        start;
  int             yes;
  int             t;

  border(p, 0xFF0000u);
  start = ticks(p);
  yes = 0;
  while (!yes && ticks(p) - start <= 1000)
  {
    while (p->h->event(p->h->opaque, &ev))
      if (ev.type == SR_QUIT || (ev.type == SR_PRESS && front_button(ev.key) && !ev.repeat))
        yes = 1;
    delay(p, 20);
  }
  if (!yes)
  {
    show(p, p->px, W, 0);
    return 0;
  }
  for (t = 15; t >= 0; t--)
  {
    border(p, (uint32_t)t * 16 << 16);
    delay(p, 20);
  }
  memcpy(p->px, p->lb.dst, sizeof p->px);
  return 1;
}

/* PROCka (line 2780): a cheat's name flashes the border a random red and
 * blue (RND(255) each) for half a second, then puts it back.
 */
static void cheat_flash(struct runimage *p)
{
  uint32_t start;

  start = ticks(p);
  while (ticks(p) - start <= 500)
  {
    border(p, (uint32_t)(rand() % 255 + 1) << 16 | (uint32_t)(rand() % 255 + 1));
    delay(p, 20);
  }
  show(p, p->px, W, 0);
}

/* PROCfb(?Ma%) (line 16670): colours 13 and 14, the sky and the ground,
 * from the track type's 8 bytes at Zp% (Control's word 126): Country,
 * Arctic, Desert or Lunar. COLOUR's 8 bits a gun are cut to VIDC1's 4.
 * PROCq (line 10500: start) and FNk (line 13140: browse_begin and
 * backdrop_begin) call it; the colours stay until the next call.
 */
static void procfb(struct runimage *p)
{
  uint32_t eq;
  int      c;

  eq = rdptr(p->g, 0x6DE54u + 504) + (uint32_t)rd8(p->g, 0x5A84Cu + 4) * 8;  /* Zp%, ?Ma% */
  for (c = 0; c < 2; c++, eq += 4)
    p->pal[13 + c] = 0xFF000000u | (rd8(p->g, eq) >> 4) * 0x110000u | (rd8(p->g, eq + 1) >> 4) * 0x1100u |
                     (rd8(p->g, eq + 2) >> 4) * 0x11u;
}

/* The race screen, or the front end's screen `menu` over the picture `pic`
 * (or none), into px.
 */
static void paint(struct runimage *p,
                  const uint8_t   *menu,
                  const uint8_t   *pic)
{
  const uint8_t *src;
  int            i;

  src = screen_at(p->g, rdptr(p->g, SCREEN_BASE) + (uint32_t)rd32(p->g, BANK) * 0xA000);
  for (i = 0; i < W * H / 2; i++)
  {
    p->px[2 * i] = p->pal[menu != NULL ? menu[2 * i] & 15 : src[i] & 15];
    p->px[2 * i + 1] = p->pal[menu != NULL ? menu[2 * i + 1] & 15 : src[i] >> 4];
  }
  for (i = 0; pic != NULL && i < W * H; i++)
    if (menu[i] == FRONT_CLEAR)
      p->px[i] = mode13(pic[i]);
    else if (menu[i] & FRONT_MODE13)
      p->px[i] = mode13(gcol13(menu[i] & 63, menu[i] & FRONT_TINT ? 3 : 0));
}

/* PROCi(TRUE) (line 11760): pointer shape 2 over the screen, its hot spot
 * at its top left, in MOUSECOLOUR 1-3's greens (0 shows through).
 */
static const uint32_t *pointer(struct runimage *p)
{
  static const uint32_t green[4] = { 0, 0xFF008000u, 0xFF00C400u, 0xFF00FF00u };
  int                   r;
  int                   c;
  int                   v;
  int                   x;
  int                   y;

  memcpy(p->out, p->px, sizeof p->out);
  for (r = 0; r < 32; r++)
    for (c = 0; c < 32; c++)
    {
      v = p->ptr[r * 8 + c / 4] >> (c & 3) * 2 & 3;
      x = p->ptr_x + c;
      y = p->ptr_y + r;
      if (v != 0 && x >= 0 && x < W && y >= 0 && y < H)
        p->out[y * W + x] = green[v];
    }
  return p->out;
}

/* The racing players' control methods (FNJ, line 2580) into m. Two
 * players both on the keys share them, as the race start's device 1
 * (stream_reset) does.
 */
static const int32_t *method(const struct front *f, int32_t m[2])
{
  const struct driver *d[2];
  int                  n;

  d[0] = &f->d;
  d[1] = &f->other;
  for (n = 0; n < 2; n++)
  {
    m[n] = d[n]->control == 1 ? CONTROL_MOUSE + d[n]->mouse - 1 : d[n]->control == 2 ? CONTROL_JOYSTICK : CONTROL_KEYBOARD;
  }
  if (!f->two)
    m[1] = CONTROL_KEYBOARD;
  else if (m[0] == CONTROL_KEYBOARD && m[1] == CONTROL_KEYBOARD)
    m[0] = m[1] = CONTROL_SHARED;
  return m;
}

/* FNm (lines 1000-1040, FNz, FNA, FNV and FNW at 14820-14850): while
 * an arrow, ', /, Z or X is held the pointer moves 16 OS units (4 pixels)
 * a vsync, five a frame. 1 if it moved. ponytail: the host's mouse is not
 * moved with it (MOUSETO), so the mouse's next move puts it back.
 */
static int arrows(struct runimage *p)
{
  const uint8_t *k;
  int            dx;
  int            dy;

  k = p->g->key_state;
  dx = (k[0x79] || k[0x42]) - (k[0x19] || k[0x61]);
  dy = (k[0x29] || k[0x68]) - (k[0x39] || k[0x4F]);
  if (dx == 0 && dy == 0)
    return 0;
  if (p->ptr_x < 0)
  {
    p->ptr_x = W / 2;
    p->ptr_y = H / 2;
  }
  p->ptr_x += dx * 4 * MENU_FRAME_MS / 20;
  p->ptr_y += dy * 4 * MENU_FRAME_MS / 20;
  p->ptr_x = p->ptr_x < 0 ? 0 : p->ptr_x > W - 1 ? W - 1 : p->ptr_x;
  p->ptr_y = p->ptr_y < 0 ? 0 : p->ptr_y > H - 1 ? H - 1 : p->ptr_y;
  return 1;
}

/* Show the race screen, or the front end's screen `menu` over the picture
 * `pic` (or none).
 */
static void present(struct runimage *p,
                    int              save,
                    const uint8_t   *menu,
                    const uint8_t   *pic)
{
  paint(p, menu, pic);
  if (p->lb.at && menu != NULL)
    lb_frame(p);
  if (p->reveal_at)
    reveal_frame(p);
  if (p->fade_at)
    fade_frame(p);
  if (p->slide_at)
    slide_frame(p);
  if (p->wb_at)
    wb_frame(p);
  if (p->scroll_at)
    scroll_frame(p);
  if (p->strips_at)
    strips_frame(p);
  p->wb_next = p->wb_next && front_typed(&p->f);
  if (p->wb_next && !p->reveal_at && !p->typed_at && (!p->backdrop.on || p->backdrop.step < 0))
  {
    /* ponytail: the original wipes from the results to the results with
     * the Advance line, the port has drawn that already, so only the
     * darkening fronts show
     */
    p->wb_next = 0;
    wb(p);
  }
  if (menu == NULL || save || p->ptr_x < 0)
    show(p, p->px, W, save);
  else
    show(p, pointer(p), W, 0);
}

/* Play tune (-1 the intro's, NO_TUNE: stop), from the top unless it already plays: runimage's
 * PROCJ attaches ExtensionMod to channels 1-4 and loads the tune.
 */
static void play(struct runimage *p, int tune)
{
  int32_t ch;

  lock(p);
  if (tune == NO_TUNE)
  {
    music_stop(p->g);
  }
  else if (tune != p->playing || !music_playing(p->g))
  {
    for (ch = 1; ch <= 4; ch++)
      snd_attach(p->g, ch, "ExtensionMod");
    if (music_load(p->g, p->h->dir, tune) != 0)
      tune = NO_TUNE;
  }
  unlock(p);
  p->playing = tune;
}

/* Events while the intro shows: 1 for a key or button, *quit for the window. */
static int skip_key(const struct runimage *p, int *quit)
{
  struct sr_event ev;
  int             skip;

  skip = 0;
  while (p->h->event(p->h->opaque, &ev))
  {
    if (ev.type == SR_QUIT)
      *quit = 1;
    if (ev.type == SR_PRESS)
      skip = 1;
  }
  return skip;
}

/* Intro.Intro at 50 Hz, then Intro/Pic1 with the intro's tune while
 * runimage would load the game. Returns 1 to quit (the window closed or
 * the shot taken).
 */
static int intro(struct runimage *p, int shot_at, int *frame)
{
  int            run;
  int            quit;
  int            skip;
  int            i;
  const uint8_t *pic;
  uint32_t       end;

  lock(p);
  run = intro_init(p->g, &p->intro, p->h->dir) == 0;
  unlock(p);
  quit = 0;
  skip = 0;
  while (run && !skip && !quit)
  {
    lock(p);
    run = intro_step(p->g, &p->intro);
    unlock(p);
    intro_pixels(&p->intro, p->intro_px);
    for (i = 0; i < INTRO_W * INTRO_H; i++)
      p->intro_argb[i] = 0xFF000000u | intro_rgb[p->intro_px[i]];
    show(p, p->intro_argb, INTRO_W, *frame == shot_at);
    quit = (*frame)++ == shot_at;
    skip = skip_key(p, &quit);
    delay(p, 20);
  }
  lock(p);
  snd_control(p->g, 1, 0, 0x100, 0);  /* the Fuzz off, if skipped */
  snd_voices(p->g, 4);  /* PROCp: VOICES 4 for the menus */
  unlock(p);
  if (quit)
    return 1;
  play(p, -1);   /* line 420: ExS_MusicStart */
  pic = picture(p, 1);
  end = ticks(p) + PIC1_MS;
  skip = 0;
  while (pic != NULL && !skip && !quit && (int32_t)(end - ticks(p)) > 0)
  {
    for (i = 0; i < W * H; i++)
      p->intro_argb[i] = mode13(pic[i]);
    show(p, p->intro_argb, W, *frame == shot_at);
    quit = (*frame)++ == shot_at;
    skip = skip_key(p, &quit);
    delay(p, MENU_FRAME_MS);
  }
  return quit;
}

/* PROCL's !Ba% (&230DC): the scene's detail, 31 V.High, 30 High, 2 Medium
 * or 1 Low (a model's radius less radius >> it; at 31 the models' distance
 * is halved), and PROCq's !rk% (&6E9F4): 10 more on the cars' models for
 * the Amiga ones. The track's load leaves the words as the files have them.
 */
static void detail(struct sr *g, int na, int oa)
{
  static const int32_t level[4] = { 31, 30, 2, 1 };

  wr32(g, 0x230DC, level[na]);
  wr32(g, 0x6E9F4, (1 - oa) * 10);
}

/* A file's date as OS_ConvertStandardDateAndTime gives it. */
static void video_date(char *out, size_t n, const char *path)
{
  struct stat st;
  time_t t;

  out[0] = '\0';
  if (stat(path, &st) != 0)
    return;
  t = st.st_mtime;
  strftime(out, n, "%a,%d %b %Y.%H:%M:%S", localtime(&t));
}

/* Driver 1 to driver.txt, driver 2 to driver2.txt, whichever is chosen;
 * no driver2.txt without a player 2 (a%(2,2)).
 */
static void save_drivers(const struct front *f,
                         const char         *path1,
                         const char         *path2)
{
  game_save(&f->d, f->who == 0 ? path1 : path2);
  if (f->second)
    game_save(&f->other, f->who == 0 ? path2 : path1);
  else
    remove(path2);
}

/* A video's or driver's name from a file name: <sub>.<name> in the
 * preference directory, or <name>,ffd (or <name>) in the game's <sub>
 * directory (Recorder or Drivers). Empty if it is not one.
 */
static void file_name(char *out, const char *file, const char *sub, int game)
{
  size_t n;

  out[0] = '\0';
  n = strlen(sub);
  if (!game && (strncmp(file, sub, n) != 0 || file[n] != '.'))
    return;
  file += game ? 0 : n + 1;
  n = strcspn(file, ",");
  if (file[0] != '.' && n > 0 && n <= 10)
    snprintf(out, 11, "%.*s", (int)n, file);
}

static int by_name(const void *a, const void *b)
{
  return strcasecmp((const char *)a, (const char *)b);
}

/* FNy: list the videos or drivers (f->drivers) in f->list, and when
 * `name` is given find the file with that name, any case, in `out`. A new
 * file goes in the preference directory.
 */
static void files(struct runimage *p,
                  const char      *name,
                  char            *out,
                  size_t           size)
{
  struct front *f;
  const char *sub;
  char        where[1024];
  char        got[11];
  struct dirent *e;
  DIR *d;
  int  game;
  int  found;

  f = &p->f;
  sub = f->drivers ? "Drivers" : "Recorder";
  f->listed = 0;
  found = 0;
  if (name != NULL)
    snprintf(out, size, "%s%s.%s", p->h->pref_dir, sub, name);
  for (game = 0; game < 2; game++)
  {
    if (game)
      snprintf(where, sizeof where, "%s/%s/", p->h->dir, sub);
    else
      snprintf(where, sizeof where, "%s", p->h->pref_dir[0] != '\0' ? p->h->pref_dir : "./");
    d = opendir(where);
    while (d != NULL && (e = readdir(d)) != NULL)
    {
      file_name(got, e->d_name, sub, game);
      if (got[0] == '\0')
        continue;
      if (f->listed < (int)(sizeof f->list / sizeof f->list[0]))
        snprintf(f->list[f->listed++], sizeof f->list[0], "%s", got);
      if (name != NULL && !found && strcasecmp(got, name) == 0)
      {
        snprintf(out, size, "%s%s", where, e->d_name);
        found = 1;  /* the player's own first */
      }
    }
    if (d != NULL)
      closedir(d);
  }
  qsort(f->list, (size_t)f->listed, sizeof f->list[0], by_name);
}

/* Kb% (&74F80), which FNm (line 980) calls each 10 cs from 20 to 27.5 s
 * idle: each pixel of the screen's first &28A4 bytes (65 rows and 8 pixels)
 * through a table, `n` times, at most 75. Colours 0, 12, 15, 13, 8, 7 and 2
 * cycle and the pattern's 9 and 10 stay.
 */
static void shimmer(uint8_t *menu, int n)
{
  static const uint8_t next[16] = { 12, 0, 0, 0, 0, 0, 6, 2, 7, 9, 10, 11, 15, 8, 14, 13 };
  uint8_t              map[16];
  int                  c;
  int                  k;
  int                  i;

  if (n > 75)
    n = 75;
  for (c = 0; c < 16; c++)
    for (map[c] = (uint8_t)c, k = 0; k < n; k++)
      map[c] = next[map[c]];
  for (i = 0; i < 0x28A4 * 2; i++)
    menu[i] = map[menu[i] & 15];
}

/* PROCmb's loop, after each frame of the attract mode: the next camera
 * every 32 frames, the replay from the start again at its end. Returns 0
 * after 2000 frames.
 */
static int attract_step(struct runimage *p)
{
  struct sr *g;
  uint32_t car;
  int32_t  v;
  int32_t  slot;

  g = p->g;
  /* every 32 frames the next camera (0, 2 or 3) for player 1, or in
   * a two-player replay alternately for player 2
   */
  if ((p->attract_frames & 31) == 31)
  {
    slot = (p->attract_frames & 32) == 32 || rd32(g, 0x7BDE8) == 1 ? rd32(g, 0x7BDE0) : rd32(g, 0x7BDE4);
    car = rdptr(g, R_CARS + (uint32_t)slot * 4);
    v = (rd32(g, car + 0x18) + 1) % 4;
    wr32(g, car + 0x18, v == 1 ? 2 : v);
  }
  p->attract_frames++;
  /* at the end of the recording, from the start again */
  if (rd32(g, R_FROZEN) == 1 && rd32(g, R_FRAMES) >= rd32(g, 0x7BDF0))
  {
    race_rewind(g);
    wr32(g, R_FROZEN, 0);
  }
  return p->attract_frames <= 2000;
}

/* The car sounds, then race_start. */
static int start(struct runimage *p, const struct front *f)
{
  struct sr *g;
  int32_t base;
  int ok;

  g = p->g;
  /* runimage 10510: with music while driving the car sounds move to
   * channels 5-8 (Ok% = 4)
   */
  procfb(p);  /* line 10500 */
  base = f->drive_music ? 4 : 0;
  wr32(g, 0x70D8C, base);
  wr32(g, 0x5ACDC, base);
  lock(p);
  snd_attach(g, base + 1, "Engine");
  snd_attach(g, base + 3, "Engine");
  snd_attach(g, base + 2, "WHEELMD");
  snd_attach(g, base + 4, "Start");
  snd_stereo(g, base + 3, 90);
  snd_stereo(g, base + 1, -90);
  /* FNZ (line 10600): VOICES 4, so the car sounds on 5-8 go unheard
   * unless Sound FX gives VOICES 8; with neither music nor Sound FX,
   * *VOLUME 1
   */
  snd_voices(g, f->drive_music && f->sound_fx ? 8 : 4);
  if (!f->drive_music && !f->sound_fx)
    snd_volume(g, 1);
  /* 2: a loaded video (state 4), its panel to show before race_resume (ud%) */
  detail(g, f->detail, f->car_detail);
  ok = race_start(g) ? 1 : rd32(g, R_STATE) == 4 ? 2 : 0;
  /* &6FDB0's display bank: the grid's frame shown (race_step drew it on the
   * VDU's bank), not what the front end left on the shown one (View Track's
   * plan)
   */
  memcpy(screen_at(g, ARC_SCREEN), screen_at(g, ARC_SCREEN + 0xA000), 0xA000);
  unlock(p);
  return ok;
}

static uint32_t grid_car(struct sr *g, int slot)
{
  return rdptr(g, R_CARS + (uint32_t)slot * 4);
}

/* Lines 13180-13190: PROCq's grid with !Qk% = 1, so od% stops after placing
 * the cars, and the camera on the player's car.
 */
static void browse_begin(struct runimage *p, int league, int track)
{
  struct sr     *g;
  struct browse *b;
  uint32_t       cam;
  int            i;

  g = p->g;
  b = &p->browse;
  b->button = 5;    /* Play */
  procfb(p);        /* line 13140 */
  cam = grid_car(g, 6);
  detail(g, p->f.detail, 1); /* !rk% = 0 */
  wr32(g, 0x6FC5C, 1);
  race_start(g);
  wr32(g, 0x6FC5C, 0);
  wrptr(g, 0x5ACBC, rdptr(g, rdptr(g, 0x703EC))); /* the screen, as a race leaves it */
  wr32(g, cam + 0x38, 130 * 16);
  wr32(g, cam + 0x3C, 120);
  for (i = 0; i <= 6; i++)
    wr32(g, grid_car(g, i) + 0xF0, 3);
  b->slot = b->player;
  wr32(g, cam + 0x64, rd32(g, grid_car(g, b->slot) + 0x64));
  wr32(g, cam + 0x68, rd32(g, grid_car(g, b->slot) + 0x68));
  b->league = league;
  b->track = track;
  b->step = -1;
  b->on = 1;
  b->info = 0;
  p->typing = 1;  /* line 13380 */
  race_view(g, cam);
}

static void click(struct runimage *p,
                  const char      *name,
                  int32_t          amp,
                  int32_t          pitch);

/* A pixel next to the text, across or diagonally. */
static int near_text(const uint8_t *text, int i)
{
  int x;
  int y;
  int dx;
  int dy;

  x = i % W;
  y = i / W;
  for (dy = -1; dy <= 1; dy++)
    for (dx = -1; dx <= 1; dx++)
      if (x + dx >= 0 && x + dx < W && y + dy >= 0 && y + dy < H && text[(y + dy) * W + x + dx])
        return 1;
  return 0;
}

static void backdrop_begin(struct runimage *p)
{
  struct sr *g;
  int        i;

  g = p->g;
  procfb(p);  /* line 13140 */
  detail(g, p->f.detail, 1);
  wr32(g, 0x6FC5C, 1); /* !Qk% = 1: CALL od% */
  race_start(g);
  wr32(g, 0x6FC5C, 0);
  wrptr(g, 0x5ACBC, rdptr(g, rdptr(g, 0x703EC)));
  for (i = 0; i <= 6; i++)
    wr32(g, grid_car(g, i) + 0xF0, 3);
  wr32(g, grid_car(g, 0) + 0x38, 180 * 16);
  p->backdrop.step = p->f.fast ? 0 : 16; /* ma% = 1: nn% = 0, one frame */
  p->backdrop.still = 0;
  p->backdrop.on = 1;
}

/* FNh's panel for an error it names (lines 12320-12340): the text follows
 * the "!" sprite
 */
static void fault(struct front *f, const char *s)
{
  f->warn = s;
  f->warn_style = 4;
}

/* The race marshals' notice over FNk(TRUE)'s view: line 7330's, or with
 * `renamed` PROCab's
 */
static void suspend(struct runimage *p, int renamed)
{
  front_suspended(&p->f, renamed);
  backdrop_begin(p);
  if (!p->f.fast)
    click(p, "Zoom", -15, ZOOM_PITCH);
}

static void backdrop_frame(struct runimage *p)
{
  struct sr *g;
  uint32_t   cam;

  g = p->g;
  cam = grid_car(g, 0);
  wr32(g, cam + 0xF0, 3 + p->backdrop.step * 16);
  wr32(g, cam + 0x3C, 200 + (p->backdrop.step << 4));
  race_view(g, cam);
  if (p->backdrop.step-- == 0 && !p->f.fast && !p->backdrop.still)
    click(p, "Finished", -15, 5376);
}

/* Lines 13290-13330: the path to car `to`, a straight line on the ground
 * while the camera turns 15 degrees a frame, pulls in and rises then falls.
 */
static void browse_fly(struct runimage *p, int to)
{
  struct sr     *g;
  struct browse *b;
  uint32_t cam;
  uint32_t from;
  uint32_t dest;
  double   dx;
  double   dz;
  double   x;
  double   z;
  int32_t  t;
  int32_t  ea;
  double   m;
  int      n;
  int32_t *e;

  g = p->g;
  b = &p->browse;
  cam = grid_car(g, 6);
  from = grid_car(g, b->slot);
  dest = grid_car(g, to);
  dz = (rd32(g, dest + 0x68) - rd32(g, from + 0x68)) / (double)FLIGHT;
  dx = (rd32(g, dest + 0x64) - rd32(g, from + 0x64)) / (double)FLIGHT;
  z = rd32(g, from + 0x68);
  x = rd32(g, from + 0x64);
  t = rd32(g, cam + 0x38);
  ea = t;
  for (n = 1; n <= FLIGHT; n++)
  {
    m = fabs((n - FLIGHT / 2) / (double)FLIGHT * 1000);
    e = b->path[n - 1];
    e[3] = ((int32_t)(700 - m) >> 3) << 2;
    if (n < FLIGHT)
    {
      e[0] = t;
      e[1] = (int32_t)x;
      e[2] = (int32_t)z;
      e[4] = (int32_t)(13 - fabs((n - FLIGHT / 2) / (double)FLIGHT * 20));
    }
    else
    {
      e[0] = ea;
      e[1] = rd32(g, dest + 0x64);
      e[2] = rd32(g, dest + 0x68);
      e[4] = 3;
    }
    t = (t + 240) % 5760;
    x += dx;
    z += dz;
  }
  b->to = to;
  b->step = 0;
}

/* vn% (&6EE54): one frame of the flight. */
static void browse_frame(struct runimage *p)
{
  struct sr      *g;
  struct browse  *b;
  uint32_t        cam;
  const int32_t  *e;

  g = p->g;
  b = &p->browse;
  cam = grid_car(g, 6);
  e = b->path[b->step];
  wr32(g, cam + 0x38, e[0]);
  wr32(g, cam + 0x64, e[1]);
  wr32(g, cam + 0x68, e[2]);
  wr32(g, cam + 0x3C, e[3]);
  wr32(g, cam + 0xF0, e[4]);
  race_view(g, cam);
  if (++b->step == FLIGHT)
  {
    b->step = -1;
    b->slot = b->to;
    p->typing = 1;  /* line 13380 */
  }
}

/* PROCib (lines 13880 and 14020): the screen wiped away and the view of the
 * track wiped back behind Information's table (`open`), the camera moved by
 * the trailer's ?Va% (&5A85B); or after it the same back to the car looked
 * at (PROCkb).
 */
static void browse_info(struct runimage *p, int open)
{
  static const uint32_t field[4] = {0x38, 0x3C, 0x64, 0x68};
  struct sr            *g;
  struct browse        *b;
  uint32_t              cam;
  int32_t               x;
  int                   i;

  g = p->g;
  b = &p->browse;
  cam = grid_car(g, 6);
  wipe_away(p);
  if (open)
  {
    for (i = 0; i < 4; i++)   /* PROChb */
      b->saved[i] = rd32(g, cam + field[i]);
    x = rd8(g, 0x5A85B) == 0 ? -256000 * 15 : rd8(g, 0x5A85B) == 2 ? 256000 * 15 : 0;
    wr32(g, cam + 0x38, 0);
    wr32(g, cam + 0x64, x);
    wr32(g, cam + 0x68, 0);
    wr32(g, cam + 0x3C, 120);
  }
  else
  {
    for (i = 0; i < 4; i++)   /* PROCkb */
      wr32(g, cam + field[i], b->saved[i]);
  }
  lock(p);
  race_view(g, cam);
  unlock(p);
  paint(p, NULL, NULL);
  wipe_run(p, 1);
  b->info = open;
  p->typing = 1;  /* lines 13910-13990, or 13380 */
}

/* PROCp (line 15260): VOICES 4 and PROCB(0)'s *VOLUME, 1 for Sound Off or
 * 95 + cb% * 8.
 */
static void menu_sound(struct runimage *p)
{
  lock(p);
  snd_voices(p->g, 4);
  snd_volume(p->g, p->f.volume == 0 ? 1 : 95 + (p->f.volume << 3));
  unlock(p);
}

/* PROCx (line 15120): a menu sound on channel 1, only with no menu music
 * (M% = 0) and Sound FX on (la% = 1).
 */
static void click(struct runimage *p,
                  const char      *name,
                  int32_t          amp,
                  int32_t          pitch)
{
  if (p->f.menu_music || !p->f.sound_fx)
    return;
  lock(p);
  snd_attach(p->g, 1, name);  /* CHANNELVOICE 1 */
  snd_control(p->g, 1, amp, pitch, -1);
  unlock(p);
}

/* PROCa (line 14130) types a title letter by letter: after each letter a
 * "Start" click one time in 2 and a vsync's wait one time in 8, about 7 ms
 * a letter. Not with Fast Menu (go% = FALSE). The screen's glyphs are
 * typed in the order front_draw puts them.
 */
#define LETTER_MS 7

static void type_start(struct runimage *p)
{
  p->typing = 0;
  p->typed_at = p->f.fast ? 0 : ticks(p) | 1;
  p->clicked = 0;
}

/* The glyphs typed by now, for g->shown. */
static int type_shown(const struct runimage *p)
{
  return p->typed_at ? 1 + (int)((ticks(p) - p->typed_at) / LETTER_MS) : 0;
}

/* After a frame of `letters` glyphs: the clicks of the letters typed in it,
 * and the end of the typing once they all are.
 */
static void type_clicks(struct runimage *p, int letters)
{
  for (; p->clicked < letters && p->clicked < p->g->shown - 1; p->clicked++)
    if (rand() % 2 == 0)
      click(p, "Start", -10, 16640);
  if (p->clicked >= letters)
    p->typed_at = 0;
}

/* Load the track and the session's settings: 4 when the session is ready
 * to start, 3 when a race goes to the entrant browser first, 5 when it
 * shows PROCAa's new grid places first, 0 when the track is missing or a
 * driver lost the grid.
 */
static int session(struct runimage *p)
{
  struct sr    *g;
  struct front *f;
  int           league;
  int           track;
  int           k;
  int           adjusted;

  g = p->g;
  f = &p->f;
  /* practice is of the league and track chosen (O% and `a%) */
  league = f->killer ? 9 : f->kind == GAME_PRACTICE ? f->practice_league : f->d.league;
  track = f->killer ? 6 + f->killer : f->kind == GAME_PRACTICE ? f->practice_track : f->d.track;
  k = load_race(g, p->h->dir, f->d.series, league, track);
  if (k == -2)    /* FNi: PROCab */
    suspend(p, 1);
  else if (k != 0)
    fault(f, f->d.series == 1 ? "  Series 1 Tracks Not Present" : "  Series 2 Tracks Not Present"); /* FNl, line 12410 */
  if (k != 0)
    return 0;
  /* PROCAa: two drivers on one grid place */
  adjusted = f->two && f->kind == GAME_RACE && game_adjust(g, &f->d, &f->other, &f->r);
  if (adjusted && (!f->d.qualified || !f->other.qualified))
  {
    f->warn = "    Racer not qualified for grid"; /* line 4380 */
    f->warn_style = 4;
    return 0;
  }
  p->browse.player2 = -1;
  if (f->two)
  {
    game_setup2(g, &f->d, &f->other, f->kind, league, track, f->others, f->lives);
    p->browse.player = f->d.grid;
    p->browse.player2 = f->other.grid;
  }
  else
  {
    p->browse.player = game_setup(g, &f->d, f->kind, league, track, f->others);
  }
  if (adjusted)
  {
    front_adjusted(f);
    return 5;
  }
  if (f->kind == GAME_RACE)
  {
    lock(p);
    browse_begin(p, league, track);
    unlock(p);
    return 3;
  }
  return 4;
}


/* ----- the loop ----- */

/* The scrolls by Messages entry: PROCua's C% to 42 * 8 (line 1900), and
 * PROCgb's to 64 * 8 (line 12560), 87 * 8 and 82 * 8 (line 12570).
 */
static const int32_t story_rows[8] = { 0, 42 * 8, 42 * 8, 0, 0, 64 * 8, 87 * 8, 82 * 8 };

/* The rows the scroll of `story` has moved from `at`: PROCua's one a vsync,
 * PROCgb's one each 3.
 */
static int32_t story_up(const struct runimage *p, int story, uint32_t at)
{
  int32_t up;

  up = (int32_t)(ticks(p) - at) / (story < 5 ? 20 : 60);
  return up < 0 ? 0 : up > story_rows[story] ? story_rows[story] : up;
}

/* After a key on PROCgb's story: player 2's story, from FNk(TRUE)'s zoom,
 * when PROCGa has one for them (line 4840), else 0.
 */
static int tell_next(struct runimage *p)
{
  if (!front_telling(&p->f))
    return 0;
  backdrop_begin(p);
  if (!p->f.fast)
    click(p, "Zoom", -15, ZOOM_PITCH);
  return front_story(&p->f);
}

/* The original's main loop, from the intro to *QUIT. */
static int run(struct runimage *p)
{
  const struct sr_host *h;
  struct sr            *g;
  enum sr_build         build;
  struct front         *f;
  uint8_t              *menu;
  uint8_t              *text;
  int                   i;
  int                   bad;
  char                  path[1100];
  struct driver         loaded; /* a driver from a Drivers file */
  const char           *bound[BINDINGS];
  int                   racing;
  int                   grid;     /* frames left on the grid before the race loop, -1 unset */
  int                   panel;    /* a loaded video's panel is showing */
  uint32_t              panel_at;
  int32_t               m[2];     /* the racing players' control methods */
  char                  date[40];
  const uint8_t        *scr;
  int                   replaying;
  int                   attract;
  uint32_t              scroll_at; /* PROCnb's scroll started, or 0 */
  int                   story;     /* PROCgb's Messages entry, or 0 */
  uint32_t              story_at;  /* its scroll started, or 0 before the zoom ends */
  uint32_t              idle;
  int                   shown;    /* the screen, page and panel PROCg waits on */
  uint32_t              shown_at; /* when they were first drawn */
  int                   waited;   /* PROCg's time is up */
  struct front          quiet;
  int                   was_main;   /* the main menu showed before the key */
  int                   was_faded;  /* the menu fades in after the screen before the key */
  int                   was_page;   /* PROCla's page before the key */
  int                   was_screen;   /* the screen before the key */
  const char           *was_warn;   /* the panel over the menu before the key */
  int                   left;       /* front_u of the screen last drawn */
  int                   zoom;       /* FNk's zoom, without the panel */
  int                   quit;
  uint32_t              next;
  struct sr_event       ev;
  int                   shot_at;
  int                   frame;
  int                   k;
  int                   fnm;        /* FNm's xb% for the screen showing, or 0 */
  int                   act;
  uint32_t              now;

  h = p->h;
  g = p->g;
  build = (enum sr_build)load_detect_build(h->dir);
  if (build != SR_BUILD_1994 && build != SR_BUILD_1998)
  {
    fprintf(stderr, "%s: unsupported game build (Code/Control has an unknown size or is missing)\n", h->dir);
    return 1;
  }
  p->playing = NO_TUNE;
  p->ptr_x = -1;
  f = &p->f;
  menu = p->menu;
  text = p->text;
  for (i = 0; i < 16; i++)
    p->pal[i] = 0xFF000000u | (vidc[i] & 15u) * 0x110000u | (vidc[i] >> 4 & 15u) * 0x1100u |
                (vidc[i] >> 8 & 15u) * 0x11u;
  lock(p);  /* the sound plays already */
  g->build = build;
  bad = snd_load(g, h->dir) != 0 || load_names(h->dir, g->names, sizeof g->names) != 0 ||
        load_race(g, h->dir, 1, 1, 1) != 0;
  unlock(p);
  if (bad)
    return 1;
  load_text(h->dir, g->text); /* none: the menus' text goes blank */
  if (load_icons(h->dir, g->icons, sizeof g->icons) != 0)
    memset(g->icons, 0, sizeof g->icons); /* no sprites: the buttons go blank */
  if (load_pointer(h->dir, p->ptr) != 0)
    memset(p->ptr, 0, sizeof p->ptr); /* no pointer */
  snprintf(p->driver_path, sizeof p->driver_path, "%sdriver.txt", h->pref_dir);
  snprintf(p->driver2_path, sizeof p->driver2_path, "%sdriver2.txt", h->pref_dir);
  snprintf(p->options_path, sizeof p->options_path, "%soptions.txt", h->pref_dir);
  snprintf(p->config_path, sizeof p->config_path, "%sConfig", h->pref_dir);
  front_init(f, game_load(&f->d, p->driver_path) == 0);
  f->second = game_load(&f->other, p->driver2_path) == 0;
  if (!f->second)
    game_new(&f->other, "Player 2");
  load_options(p->options_path, f);
  detail(g, f->detail, f->car_detail);  /* PROCL after the boot's loads (line 16650): the Killer menu's cars need it */
  front_series(f);
  fade(p);  /* u% = 3 (line 300): the first menu */
  left = 0;
  shot_at = h->shot_at;
  frame = 0;
  if (h->league == 0)
  {
    if (intro(p, shot_at, &frame))
      return 0;
    play(p, f->menu_music ? f->tune : NO_TUNE);
  }
  /* LEAGUE TRACK: a practice there, without the front end */
  racing = 0;
  grid = -1;
  replaying = 0;
  panel = 0;
  panel_at = 0;
  if (h->league != 0)
  {
    if (load_race(g, h->dir, 1, h->league, h->track) != 0)
      return 1;
    procfb(p);
    detail(g, 0, 1);
    if (!race_start(g))
      return 1;
    racing = 1;
  }
  f->recorded = 0;
  attract = 0;
  scroll_at = 0;
  story = 0;
  story_at = 0;
  quit = 0;
  next = ticks(p);
  idle = next;
  shown = -1;
  shown_at = next;
  while (!quit)
  {
    /* PROCg starts after the zoom and the reveal */
    if (f->screen * 4 + f->page + (f->warn != NULL) * 1000 != shown || p->reveal_at || p->strips_at ||
        (p->backdrop.on && p->backdrop.step >= 0))
    {
      shown = f->screen * 4 + f->page + (f->warn != NULL) * 1000;
      shown_at = ticks(p);
    }
    waited = !racing && !p->browse.on && !story && front_wait(f) &&
             ticks(p) - shown_at > (uint32_t)front_wait(f) * 1000;
    while (waited || h->event(h->opaque, &ev))
    {
      if (waited)   /* PROCg's time is up: as for Return */
      {
        ev.type = SR_PRESS;
        ev.key = KEY_OK;
        ev.repeat = 0;
        ev.x = -1;
        ev.y = -1;
        waited = 0;
        shown_at = ticks(p);
      }
      if (ev.type == SR_QUIT)
        quit = 1;
      if (ev.type == SR_MOVE)
      {
        if (ev.x != p->ptr_x || ev.y != p->ptr_y)
        {
          idle = ticks(p);  /* FNm, line 970: the mouse moved */
          scroll_at = 0;    /* PROCnb: so does the mouse (line 14480) */
          if (p->browse.on)
            front_browse_hover(&p->browse.button, p->browse.slot, ev.x, ev.y);
          else if (!racing && !attract && !story && f->bind < 0)
            front_hover(f, ev.x, ev.y);   /* FNm's PROCX (line 920) */
        }
        p->ptr_x = ev.x;
        p->ptr_y = ev.y;
        continue;
      }
      if (ev.type == SR_PRESS)
      {
        idle = ticks(p);
        p->typed_at = 0;  /* PROCa takes no keys: a key ends the typing */
        panel_at -= 5000; /* PROCg(5): a key ends the panel */
        if (p->lb.at)    /* PROClb: keys wait */
          continue;
        if (scroll_at)    /* PROCnb: a key ends it */
        {
          scroll_at = 0;
          continue;
        }
        if (attract)      /* PROCmb: a key ends it */
        {
          attract = 0;
          racing = 0;
          replaying = 0;
          continue;
        }
      }
      if (p->browse.on)
      {
        k = front_button(ev.key) ? KEY_OK : ev.key;  /* FNm's p% unused */
        if (p->browse.step >= 0)
          continue;
        if (p->browse.info == 1 && (k == KEY_OK || k == KEY_BACK))
        {
          browse_info(p, 0);
          continue;
        }
        if (p->browse.info)
        {
          if (p->browse.info == 3 && (k == KEY_OK || k == KEY_BACK))
            reveal(p);  /* line 14070 */
          if (p->browse.info == 2 && (k == KEY_OK || k == KEY_BACK))
            slide(p);   /* line 13460 */
          p->browse.info = k != KEY_OK && k != KEY_BACK ? p->browse.info : 0;
          continue;
        }
        if (ev.x >= 0 && k == KEY_OK)
          k = front_browse_click(&p->browse.button, p->browse.slot, ev.x, ev.y);
        else
          k = front_browse_key(&p->browse.button, p->browse.slot, k);
        if (k == 'i' || k == 'I') /* Information: PROCib */
        {
          browse_info(p, 1);
        }
        else if (k == 'a' || k == 'A')  /* Advice for Racers: PROCMa */
        {
          p->browse.info = 2;
          slide(p);   /* line 13460 */
        }
        else if (k == 'p' || k == 'P')  /* Performance: PROCjb */
        {
          p->browse.info = 3;
          reveal(p);  /* line 14060 */
          p->typing = 1;
        }
        else if (k == KEY_LEFT && p->browse.slot > 0)
        {
          browse_fly(p, p->browse.slot - 1);
        }
        else if (k == KEY_RIGHT && p->browse.slot < 5)
        {
          browse_fly(p, p->browse.slot + 1);
        }
        else if (k == KEY_OK)   /* Play: PROCq again, then the race */
        {
          p->browse.on = 0;
          if (f->two)
            game_setup2(g, &f->d, &f->other, f->kind, p->browse.league, p->browse.track, f->others, f->lives);
          else
            game_setup(g, &f->d, f->kind, p->browse.league, p->browse.track, f->others);
          if (start(p, f))
          {
            racing = 1;
            break;
          }
        }
        if (k == KEY_BACK || (k == KEY_OK && !racing))    /* INKEY-113: Escape */
        {
          p->browse.on = 0;
          f->recorded = 0;
          play(p, f->menu_music ? f->tune : NO_TUNE);
        }
        continue;
      }
      if (racing)
        continue;
      if (f->bind >= 0)
      {
        if (ev.type == SR_PRESS)
        {
          h->bind(h->opaque, f->bind);
          f->bind = -1;
        }
        continue;
      }
      if (story)  /* keys wait for PROCgb's scroll, then PROCh */
      {
        if (ev.type == SR_PRESS && story_at && story_up(p, story, story_at) == story_rows[story])
        {
          front_key(g, f, KEY_OK);
          story = tell_next(p);
          story_at = 0;
        }
        continue;
      }
      k = ev.key;
      was_main = front_main(f);
      was_faded = front_faded(f);
      was_page = f->page;
      was_screen = f->screen;
      was_warn = f->warn;
      act = k == 0 ? FRONT_MENU : ev.x >= 0 ? front_click(g, f, k, ev.x, ev.y) : front_key(g, f, k);
      if (front_button(k) && !was_faded)  /* FNm's choice (line 1120), not FNC's */
        click(p, "Start", -13, 16640);
      if ((!was_faded && front_faded(f)) || f->page > was_page ||
          (f->screen != was_screen && front_entry(f) == 1) || (!was_warn && f->warn))
        reveal(p);  /* lines 2660, 3060, 3890, 4380, 5390, 7640, 7670, 9210, 9660, 10730 and 15310 */
      else if (was_warn && !f->warn && strcmp(was_warn, "    Racer not qualified for grid") == 0)
        slide(p);   /* PROCDa's u% = 1 */
      else if (was_warn && !f->warn)
        reveal(p);  /* u% = 4 */
      else if ((f->screen != was_screen || f->again) && front_entry(f) == 3)
        fade(p);    /* PROCwa's PROCia (line 4980), from the menu or the gearbox */
      else if (f->screen != was_screen && front_entry(f) == 6)
        slide(p);   /* PROCva (line 3360) */
      else if (f->screen != was_screen && front_entry(f) == 5)
        strips(p);  /* PROCla (line 7640) */
      f->again = 0;
      if (!was_main && front_main(f))  /* PROCha's first drawing, tb% (line 820) */
        click(p, "Finished", -15, 5376);
      if (act == FRONT_QUIT && confirm(p))    /* PROCta (line 1620): the menu wiped away */
      {
        wipe_away(p);
        quit = 1;
      }
      else if (act == FRONT_SAVE || act == FRONT_CHEAT)
      {
        if (act == FRONT_CHEAT)
          cheat_flash(p);
        save_drivers(f, p->driver_path, p->driver2_path);
      }
      else if (act == FRONT_LOAD_CONFIG && load_config(p->config_path, h->dir, f) != 0)
      {
        fault(f, "  Cannot load the configuration");
      }
      else if (act == FRONT_SAVE_CONFIG && save_config(p->config_path, f) != 0)
      {
        fault(f, "  Cannot save the configuration");
      }
      else if (act == FRONT_MUSIC || act == FRONT_OPTION || act == FRONT_LOAD_CONFIG)
      {
        play(p, f->menu_music ? f->tune : NO_TUNE);
        save_options(p->options_path, f);
      }
      else if (act == FRONT_RESULTS && front_backdrop(f))  /* PROCT after PROCRa */
      {
        backdrop_begin(p);
        if (!f->fast)
          click(p, "Zoom", -15, ZOOM_PITCH);
      }
      else if (act == FRONT_RESULTS)
      {
        reveal(p);
      }
      else if (act == FRONT_SHOW_KEYS)   /* PROCua: FNk(TRUE) on the track loaded */
      {
        story = front_show_keys(f);
        story_at = 0;
        backdrop_begin(p);
        if (!f->fast)
          click(p, "Zoom", -15, ZOOM_PITCH);
      }
      else if (act == FRONT_WIPE)
      {
        p->lb.at = ticks(p);
        p->lb.times = 5;
        p->lb.done = 0;
      }
      else if (act == FRONT_INFO)     /* FNi and FNj: the track and its Rec file */
      {
        f->recorded = 0;
        k = load_race(g, h->dir, f->d.series, f->practice_league, f->practice_track);
        detail(g, f->detail, f->car_detail); /* the load wipes what the original's leaves */
        if (k != 0)
          front_key(g, f, KEY_BACK);
        if (k == -1)
        {
          fault(f, f->d.series == 1 ? "  Series 1 Tracks Not Present" : "  Series 2 Tracks Not Present");
        }
        else if (k == -2)   /* FNi or FNj: PROCab */
        {
          suspend(p, 1);
        }
        else if (front_fnm(f) == 8)   /* PROCLa's FNk(FALSE) (line 10680) */
        {
          backdrop_begin(p);
          p->backdrop.step = 0;
          p->backdrop.still = 1;
        }
        else if (front_backdrop(f))      /* PROCMa(TRUE) */
        {
          backdrop_begin(p);
          if (!f->fast)
            click(p, "Zoom", -15, ZOOM_PITCH);
        }
      }
      else if (act == FRONT_LIST)
      {
        files(p, NULL, NULL, 0);
      }
      else if (act == FRONT_SAVE_DRIVER)    /* PROCP */
      {
        snprintf(f->d.file, sizeof f->d.file, "%s", f->file);   /* line 7410 */
        snprintf(path, sizeof path, "%sDrivers.%s", p->h->pref_dir, f->file);
        if (game_save_original(&f->d, path) != 0)
          fault(f, "  Cannot save the driver");
      }
      else if (act == FRONT_LOAD_DRIVER)    /* PROCO */
      {
        files(p, f->file, path, sizeof path);
        k = game_load_original(&loaded, path);
        if (k == 0)
        {
          f->d = loaded;
          snprintf(f->d.file, sizeof f->d.file, "%s", f->file);   /* line 7250 */
          game_series(&f->d, f->series);
          f->have = 1;
          f->second = f->second || f->who;  /* Load Player 2 */
          if (f->second && f->d.control == 1 && f->other.control == 1)
            f->d.control = 0;   /* PROCY(eh%, 99): one mouse */
          save_drivers(f, p->driver_path, p->driver2_path);
        }
        if (k == -2)    /* line 7330: FNk(TRUE), then the notice */
          suspend(p, 0);
        else if (k != 0)
          fault(f, "  Cannot load the driver");
      }
      else if (act == FRONT_SAVE_VIDEO)
      {
        snprintf(path, sizeof path, "%sRecorder.%s", p->h->pref_dir, f->file);
        if (game_save_video(g, path) != 0)
          fault(f, "  Cannot save the video");
      }
      else if (act == FRONT_REPLAY || act == FRONT_DEMO || act == FRONT_LOAD_VIDEO)
      {
        play(p, f->drive_music ? f->tune : NO_TUNE);
        f->drivers = 0;
        files(p, f->file, path, sizeof path);
        if (act != FRONT_REPLAY)
          f->recorded = 0; /* kb% = FALSE: the session's recording is gone */
        if (act == FRONT_REPLAY)
        {
          game_replay(g);
        }
        else if (act == FRONT_LOAD_VIDEO && (k = game_load_video(g, h->dir, path)) != 0)
        {
          if (k == -2)    /* FNi: PROCab */
            suspend(p, 1);
          else
            fault(f, "  Cannot load the video");
          act = FRONT_MENU;
        }
        else if (act == FRONT_DEMO && (k = load_race(g, h->dir, f->d.series, f->practice_league, f->practice_track)) == 0)
        {
          game_demo(g);
        }
        else if (act == FRONT_DEMO)
        {
          if (k == -1)
            fault(f, f->d.series == 1 ? "  Series 1 Tracks Not Present" : "  Series 2 Tracks Not Present");
          else
            suspend(p, 1);
          act = FRONT_MENU;
        }
        if (act != FRONT_MENU && (k = start(p, f)) != 0)
        {
          racing = 1;
          replaying = 1;
          panel = k == 2;
          panel_at = ticks(p);
          if (panel)
            reveal(p);  /* line 2940 */
          video_date(date, sizeof date, path);
          break;
        }
        play(p, f->menu_music ? f->tune : NO_TUNE);
      }
      else if (act == FRONT_START)
      {
        wipe_away(p); /* line 3940 */
        if (start(p, f))
        {
          racing = 1;
          break;
        }
        play(p, f->menu_music ? f->tune : NO_TUNE);
      }
      else if (act == FRONT_RACE)
      {
        play(p, f->drive_music ? f->tune : NO_TUNE); /* FNZ */
        k = session(p);
        if (k == 3)   /* FNk opens with PROCib (line 13280) */
        {
          browse_info(p, 1);
          break;
        }
        if (k == 5 || (k == 4 && f->kind == GAME_QUALIFY))    /* line 3930: PROCMa(TRUE), then PROCh */
        {
          f->recorded = 0;
          if (k == 4)
            front_session_info(f);
          backdrop_begin(p);
          if (!f->fast)
            click(p, "Zoom", -15, ZOOM_PITCH);
          continue;
        }
        if (k == 4)   /* line 3940 */
        {
          wipe_away(p);
          k = start(p, f);
        }
        if (k)
        {
          racing = 1;
          break;
        }
        f->recorded = 0; /* load_race cleared memory, the recording with it */
        play(p, f->menu_music ? f->tune : NO_TUNE);
      }
    }
    if (!racing)
      menu_sound(p);
    if (!racing)
      grid = -1;
    if (p->browse.on && p->browse.step >= 0)
    {
      lock(p);
      browse_frame(p);  /* the flight's end types its screen */
      unlock(p);
      idle = ticks(p);  /* FNm(7)'s TIME=0 (line 920) after the flight */
    }
    if (p->typing && !racing)
      type_start(p);
    p->typing = 0;
    g->letters = 0;
    g->shown = type_shown(p);
    /* PROCja after 30 s in any of FNm's menus (line 990), the entrant
     * browser's FNm(7) (line 13390) among them: RND(3) of PROClb (the
     * wipe), PROCmb (the last session's replay, when there is one and the
     * menu is the main one, qo% = 1) and PROCnb (the title scrolling up
     * over the menu, 480 rows at 50 Hz).
     */
    fnm = p->browse.on ? (p->browse.step < 0 && !p->browse.info ? 7 : 0) : front_fnm(f);
    if (!racing)
    {
      if (p->lb.at && ticks(p) - p->lb.at > (uint32_t)(128 * p->lb.times + 1) * 20)
        p->lb.at = 0;
      if (scroll_at && (!fnm || ticks(p) - scroll_at > 481 * 20))
        scroll_at = 0;
      if (fnm && !p->lb.at && !scroll_at && ticks(p) - idle > 30000)
      {
        idle = ticks(p);
        act = rand() % 3;
        if (act == 0)
        {
          p->lb.at = idle;
          p->lb.times = 1;
          p->lb.done = 0;
        }
        else if (act == 2)
        {
          scroll_at = idle;
        }
        else if (fnm == 1 && f->recorded && rd32(g, 0x7BDF0) >= 300)
        {
          game_attract(g);
          p->attract_frames = 0;
          quiet = *f;
          quiet.drive_music = f->menu_music; /* the car sounds keep off the music */
          wipe_away(p);  /* line 14560 */
          if (start(p, &quiet))
          {
            racing = 1;
            replaying = 1;
            attract = 1;
            continue;
          }
        }
      }
    }
    if (p->browse.on)
    {
      const struct driver *ed;  /* FNe's Mn%: the player looked at, and their slot */
      int                  ep;

      ed = p->browse.slot == p->browse.player2 ? &f->other : &f->d;
      ep = p->browse.slot == p->browse.player2 ? p->browse.slot : p->browse.player;
      scr = screen_at(g, rdptr(g, SCREEN_BASE) + (uint32_t)rd32(g, BANK) * 0xA000);
      for (i = 0; i < W * H / 2; i++)
      {
        menu[2 * i] = scr[i] & 15;
        menu[2 * i + 1] = scr[i] >> 4;
      }
      if (p->browse.info == 2)
        front_advice(g, menu, p->browse.slot);
      else if (p->browse.info == 3)
        front_performance(g, menu, ed, p->browse.league, p->browse.track, p->browse.slot, ep);
      else if (p->browse.info)
        front_entrants(g, menu, &f->d, &f->other, p->browse.league, p->browse.track, p->browse.player,
                       p->browse.player2, f->who);
      else if (p->browse.step < 0)
        front_browse(g, menu, game_entrant(g, ed, p->browse.league, p->browse.track, p->browse.slot, ep),
                     p->browse.slot,
                     game_rating(g, ed, p->browse.league, p->browse.track, p->browse.slot, ep),
                     game_rating_name(game_rating(g, ed, p->browse.league, p->browse.track, p->browse.slot, ep)),
                     p->browse.button);
      if (scroll_at)
        front_scroll(g, menu, 0, (int32_t)((ticks(p) - scroll_at) / 20));
      present(p, frame == shot_at, menu, NULL);
    }
    else if (racing && panel && ticks(p) - panel_at < 5000)
    {
      scr = screen_at(g, rdptr(g, SCREEN_BASE) + (uint32_t)rd32(g, BANK) * 0xA000);
      for (i = 0; i < W * H / 2; i++)
      {
        menu[2 * i] = scr[i] & 15;
        menu[2 * i + 1] = scr[i] >> 4;
      }
      front_video(g, menu, date);
      present(p, frame == shot_at, menu, NULL);
    }
    else if (racing && grid != 0)
    {
      if (panel)
      {
        wipe_away(p);  /* line 2940 */
        lock(p);
        race_resume(g);
        unlock(p);
        panel = 0;
      }
      /* &6FE30: below state 10 the first frame stands 1.5 s on the grid */
      if (grid < 0)
        grid = rd32(g, R_STATE) < 10 ? 15 : 0;
      else
        grid--;
      present(p, frame == shot_at, NULL, NULL);
    }
    else if (racing)
    {
      h->controls(h->opaque, attract || replaying ? NULL : method(f, m), g->key_state, g->race_input);
      lock(p);
      k = race_loop(g);
      if (attract && !attract_step(p))
        attract = racing = replaying = 0;
      unlock(p);
      present(p, frame == shot_at, NULL, NULL);
      if (!k)
      {
        racing = 0;
        if (h->league != 0)
          quit = 1;
        if (replaying)
        {
          replaying = 0;
          play(p, f->menu_music ? f->tune : NO_TUNE);
          continue;
        }
        f->recorded = 1;
        if (f->two)
          game_finish2(g, &f->d, &f->other, &f->r);
        else
          game_finish(g, &f->d, f->kind, f->d.league, f->d.track, &f->r);
        front_results(f);
        /* PROCDa's wb% when every lap was finished (lines 4580 and 4740) */
        p->wb_next = f->kind == GAME_RACE && rd32(g, R_LAPS) >= rd8(g, 0x5A84C + 13) &&
                     (!f->two || rd32(g, 0x6FC34) >= rd8(g, 0x5A84C + 13));
        story = front_story(f);
        story_at = 0;
        if (story)
          front_tell(f);
        if (f->r.incomplete)  /* FNM: the race's last frame, A%=3's plain copy */
        {
          p->backdrop.on = 1;
          p->backdrop.step = -2;
        }
        else if (front_backdrop(f))   /* PROCXa, or PROCgb's FNk(TRUE) */
        {
          backdrop_begin(p);
          if (!f->fast)
            click(p, "Zoom", -15, ZOOM_PITCH);
        }
        else if (f->r.penalty[0] || f->r.penalty[1])
        {
          reveal(p);  /* line 11120 */
        }
        save_drivers(f, p->driver_path, p->driver2_path);
        /* PROCp, or the Finale for the final (lines 12540 and 12610) */
        play(p, front_won(f) || story == 5 ? 3 : f->menu_music ? f->tune : NO_TUNE);
      }
    }
    else
    {
      front_settle(f);
      f->time = ticks(p);
      for (i = 0; i < BINDINGS; i++)
        bound[i] = h->bound(h->opaque, i);
      if (front_main(f) && left == 1)
        slide(p);
      else if (front_main(f) && left == 3)
        fade(p);
      else if (front_main(f) && left == 4)
        reveal(p);
      else if (front_main(f) && left == 5)
        wb(p);
      else if (front_main(f) && left == 6)
        scroll(p);
      left = front_u(f);
      front_draw(g, f, menu, bound);
      p->backdrop.on = p->backdrop.on && front_backdrop(f);
      if (p->backdrop.on)
      {
        /* FNk's zoom (line 13260) shows the view alone, PROCMa's panel
         * comes after it (lines 3120 and 3930)
         */
        zoom = p->backdrop.step >= 0 && !f->fast && !p->backdrop.still;
        if (p->backdrop.step == -1)
        {
          reveal(p);
          p->backdrop.step = -2;
          story_at = (ticks(p) + (story >= 6 ? 3000 : 0)) | 1; /* PROCg(3), line 12570 */
          if (front_typed(f))   /* the panel typed from its first frame */
          {
            type_start(p);
            g->letters = 0;
            g->shown = type_shown(p);
            front_draw(g, f, menu, bound);
          }
        }
        if (p->backdrop.step >= 0)
        {
          lock(p);
          backdrop_frame(p);
          unlock(p);
        }
        /* PROCa's outline in colour 9 round the text, then the view */
        scr = screen_at(g, rdptr(g, SCREEN_BASE) + (uint32_t)rd32(g, BANK) * 0xA000);
        for (i = 0; i < W * H; i++)
          text[i] = menu[i] != FRONT_CLEAR;
        for (i = 0; i < W * H; i++)
          if (zoom || (!text[i] && !near_text(text, i)))
            menu[i] = i & 1 ? scr[i / 2] >> 4 : scr[i / 2] & 15;
        /* PROCua's and PROCgb's A%=10:B%=2:CALLh% (&74DD0, lines 1890 and
         * 12510): after the zoom, every other pixel of the view in 9, a
         * checker
         */
        if (!zoom && story)
          for (i = 0; i < W * H; i++)
            if ((i % W + i / W) & 1 && !text[i])
              menu[i] = 9;
      }
      if (story && story_at)
      {
        front_scroll(g, menu, story, story_up(p, story, story_at));
        if (story == 5 && story_up(p, story, story_at) == story_rows[story])
        {
          front_key(g, f, KEY_OK);  /* no PROCh for this one */
          story = tell_next(p);
          story_at = 0;
        }
      }
      if (front_fnm(f) && ticks(p) - idle > 20000)  /* not FNm(7), the browser */
        shimmer(menu, (int)(ticks(p) - idle - 20000) / 100);
      if (scroll_at)
        front_scroll(g, menu, 0, (int32_t)((ticks(p) - scroll_at) / 20));
      present(p, frame == shot_at, menu, picture(p, front_picture(f)));
    }
    if (!racing)    /* the keys for arrows(), and the mouse let go */
      h->controls(h->opaque, NULL, g->key_state, g->race_input);
    if (!racing && !attract && !story && f->bind < 0 && f->warn == NULL &&
        (p->browse.on ? p->browse.step < 0 : front_fnm(f) && front_fnm(f) != 8) && arrows(p))
    {
      idle = ticks(p);  /* as the mouse's move (line 970) */
      scroll_at = 0;
      if (p->browse.on)
        front_browse_hover(&p->browse.button, p->browse.slot, p->ptr_x, p->ptr_y);
      else
        front_hover(f, p->ptr_x, p->ptr_y);
    }
    if (p->typed_at)
      type_clicks(p, g->letters);
    if (frame++ == shot_at)
      quit = 1;
    if (racing)
      next += RACE_FRAME_MS;
    else if (p->backdrop.on && p->backdrop.step >= 0 && !f->fast && !p->backdrop.still)
      next += BACKDROP_FRAME_MS;
    else
      next += MENU_FRAME_MS;
    now = ticks(p);
    if ((int32_t)(next - now) > 0)
      delay(p, next - now);
    else
      next = now;
  }
  return 0;
}

int sr_run(struct sr *g, const struct sr_host *h)
{
  struct runimage *p;
  int              ok;

  p = calloc(1, sizeof *p);
  if (p == NULL)
    return 1;
  p->g = g;
  p->h = h;
  ok = run(p);
  free(p);
  return ok;
}

