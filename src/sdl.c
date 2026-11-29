/* sdl.c -- SDL3 platform: window, palette, keys, sound and frame clock */

/* SDL3 platform: window, palette, keys, sound and the 10 Hz frame clock.
 *
 * Usage: sr2000 GAMEDIR [LEAGUE TRACK]
 * GAMEDIR holds the original game's Code and Tracks-S1 (and Tracks-S2) directories. Without
 * LEAGUE TRACK it starts at the front end, the driver and the controls kept
 * in the SDL preference directory; with them, a practice on that track of
 * series 1 and nothing else.
 * With SR_SHOT=n in the environment it writes frame n to shot.ppm and stops.
 * The front end starts with the intro and Intro/Pic1; a key skips them.
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <sys/stat.h>
#include <dirent.h>
#include <strings.h>
#include <SDL3/SDL.h>

#include "car.h"
#include "front.h"
#include "game.h"
#include "intro.h"
#include "load.h"
#include "mem.h"
#include "music.h"
#include "race.h"
#include "sound.h"

#define W 320
#define H 256
#define SCALE 3
#define FRAME_MS 100    /* the race loop waits for 5 vsyncs at 50 Hz */
#define SCREEN_BASE 0x5ACBCu
#define BANK 0x5AD78u
#define NO_TUNE -2
#define PIC1_MS 5000    /* Intro/Pic1 shows while runimage loads the game */

/* Milliseconds, 32 bits wide so that the clock arithmetic wraps as it did. */
static Uint32 ticks(void)
{
  return (Uint32)SDL_GetTicks();
}

/* The race palette as VIDC1 words (&BGR, 4 bits a gun), from the kernel's
 * copy at &1388 in an emulator dump.
 */
static const uint16_t vidc[16] =
{
  0x008, 0x00A, 0x00F, 0x050, 0x0A0, 0x0F0, 0x500, 0xA00,
  0xF44, 0x000, 0x555, 0x666, 0x0FF, 0xF83, 0x181, 0xFFF
};

/* SDL scancode to RISC OS internal key number, for the keys the car code reads. */
static const struct
{
  SDL_Scancode sc;
  uint8_t key;
} keymap[] =
{
  { SDL_SCANCODE_F1, 0x71 }, { SDL_SCANCODE_F2, 0x72 }, { SDL_SCANCODE_F3, 0x73 },
  { SDL_SCANCODE_F4, 0x14 }, { SDL_SCANCODE_LEFT, 0x19 }, { SDL_SCANCODE_RIGHT, 0x79 },
  { SDL_SCANCODE_UP, 0x39 }, { SDL_SCANCODE_DOWN, 0x29 }, { SDL_SCANCODE_LCTRL, 0x01 },
  { SDL_SCANCODE_P, 0x37 }, { SDL_SCANCODE_ESCAPE, 0x70 },
  /* the split screen: player 1's camera on I J K L, player 2's on F9-F12 */
  { SDL_SCANCODE_I, 0x25 }, { SDL_SCANCODE_J, 0x45 }, { SDL_SCANCODE_K, 0x46 },
  { SDL_SCANCODE_L, 0x56 }, { SDL_SCANCODE_F9, 0x77 }, { SDL_SCANCODE_F10, 0x1E },
  { SDL_SCANCODE_F11, 0x1C }, { SDL_SCANCODE_F12, 0x1D },
  /* the replay: cameras on 1-7, Space pauses, left Alt rewinds, right
   * Alt steps (with Shift, faster)
   */
  { SDL_SCANCODE_1, 0x30 }, { SDL_SCANCODE_2, 0x31 }, { SDL_SCANCODE_3, 0x11 },
  { SDL_SCANCODE_4, 0x12 }, { SDL_SCANCODE_5, 0x13 }, { SDL_SCANCODE_6, 0x34 },
  { SDL_SCANCODE_7, 0x24 }, { SDL_SCANCODE_SPACE, 0x62 }, { SDL_SCANCODE_LSHIFT, 0x00 },
  { SDL_SCANCODE_LALT, 0x05 }, { SDL_SCANCODE_RALT, 0x08 },
};

/* The players' controls (front_bit): keys and game controller buttons,
 * redefinable from the front end and kept in keys.txt. The original reads a
 * redefinable table in its input driver (&7555C). Player 2 has the second
 * game controller.
 */
static const int default_key[BINDINGS] =
{
  SDL_SCANCODE_Z, SDL_SCANCODE_X, SDL_SCANCODE_APOSTROPHE,
  SDL_SCANCODE_SLASH, SDL_SCANCODE_RETURN, SDL_SCANCODE_SPACE,
  SDL_SCANCODE_N, SDL_SCANCODE_M, SDL_SCANCODE_A,
  SDL_SCANCODE_Q, SDL_SCANCODE_TAB, SDL_SCANCODE_LSHIFT,
};
static const int default_pad[BINDINGS] =
{
  SDL_GAMEPAD_BUTTON_DPAD_LEFT, SDL_GAMEPAD_BUTTON_DPAD_RIGHT, SDL_GAMEPAD_BUTTON_SOUTH,
  SDL_GAMEPAD_BUTTON_EAST, SDL_GAMEPAD_BUTTON_WEST, SDL_GAMEPAD_BUTTON_NORTH,
  SDL_GAMEPAD_BUTTON_DPAD_LEFT, SDL_GAMEPAD_BUTTON_DPAD_RIGHT, SDL_GAMEPAD_BUTTON_SOUTH,
  SDL_GAMEPAD_BUTTON_EAST, SDL_GAMEPAD_BUTTON_WEST, SDL_GAMEPAD_BUTTON_NORTH,
};

/* PROClb's wipe (lb_frame). */
struct lb
{
  Uint32   at;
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
};

/* The platform's state, apart from the game's. */
struct platform
{
  struct sr       *g;
  const char      *dir;  /* GAMEDIR */
  SDL_Renderer    *ren;
  SDL_Texture     *tex;
  SDL_AudioStream *dev;
  uint32_t         pal[16];
  char             pref_dir[1024];
  int              bind_key[BINDINGS];
  int              bind_pad[BINDINGS];
  SDL_Gamepad     *pad[2];
  uint8_t          pic[9][W * H]; /* picture's */
  int              pic_state[9];  /* 0 not tried, 1 loaded, -1 failed */
  struct lb        lb;
  uint32_t         px[W * H];  /* the screen last shown */
  int              playing;    /* the tune playing */
  struct intro     intro;
  uint8_t          intro_px[INTRO_W * INTRO_H];
  uint32_t         intro_argb[INTRO_W * INTRO_H];
  int32_t          attract_frames;
  struct browse    browse;
  struct backdrop  backdrop;
  struct front     f;
  uint8_t          menu[W * H];
  uint8_t          text[W * H]; /* the menu's text, to outline over the view */
};

#define STICK 12000   /* the left stick steers past this */

static void read_keys(struct platform *p)
{
  const bool  *ks;
  size_t       i;
  int          n;
  int32_t      bits;
  SDL_Gamepad *c;
  int          b;
  int          x;

  ks = SDL_GetKeyboardState(NULL);
  for (i = 0; i < sizeof keymap / sizeof keymap[0]; i++)
    p->g->key_state[keymap[i].key] = ks[keymap[i].sc];
  for (n = 0; n < 2; n++)
  {
    bits = 0;
    c = p->pad[n];
    for (i = 0; i < CONTROLS; i++)
    {
      b = n * CONTROLS + (int)i;
      if (ks[p->bind_key[b]] || (c != NULL && SDL_GetGamepadButton(c, (SDL_GamepadButton)p->bind_pad[b])))
        bits |= front_bit[i];
    }
    if (c != NULL)
    {
      x = SDL_GetGamepadAxis(c, SDL_GAMEPAD_AXIS_LEFTX);
      bits |= x < -STICK ? 1 : x > STICK ? 2 : 0;
    }
    p->g->race_input[n] = bits;
  }
}

static void save_keys(const struct platform *p, const char *path)
{
  FILE *f;
  int   i;

  f = fopen(path, "w");
  if (f == NULL)
    return;
  for (i = 0; i < BINDINGS; i++)
    fprintf(f, "%d %d\n", p->bind_key[i], p->bind_pad[i]);
  fclose(f);
}

static void load_keys(struct platform *p, const char *path)
{
  FILE *f;
  int   i;
  int   k;
  int   b;

  f = fopen(path, "r");
  if (f == NULL)
    return;
  for (i = 0; i < BINDINGS && fscanf(f, "%d %d", &k, &b) == 2; i++)
    if (k > 0 && k < SDL_SCANCODE_COUNT && b >= 0 && b < SDL_GAMEPAD_BUTTON_COUNT)
    {
      p->bind_key[i] = k;
      p->bind_pad[i] = b;
    }
  fclose(f);
}

/* The Options screen's settings (runimage keeps them with its config, PROCZ). */
static void save_options(const char *path, const struct front *f)
{
  FILE *o;

  o = fopen(path, "w");
  if (o == NULL)
    return;
  fprintf(o, "%d %d %d %d %d %d %d %d %d %d\n", f->menu_music, f->drive_music, f->tune, f->pictures, (int)f->series,
          f->detail, f->car_detail, f->volume, f->sound_fx, f->fast);
  fclose(o);
}

static void load_options(const char *path, struct front *f)
{
  FILE *o;
  int v[10];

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
  }
  fclose(o);
}

static void shot(const uint32_t *px, int w)
{
  FILE *f;
  int   i;

  f = fopen("shot.ppm", "wb");
  if (f == NULL)
    return;
  fprintf(f, "P6 %d %d 255\n", w, H);
  for (i = 0; i < w * H; i++)
  {
    putc(px[i] >> 16 & 0xFF, f);
    putc(px[i] >> 8 & 0xFF, f);
    putc(px[i] & 0xFF, f);
  }
  fclose(f);
}

/* Show w by H pixels of ARGB, stretched to the window (MODE 8 pixels are
 * half as wide).
 */
static void show(SDL_Renderer   *r,
                 SDL_Texture    *t,
                 const uint32_t *px,
                 int             w,
                 int             save)
{
  if (save)
    shot(px, w);
  SDL_UpdateTexture(t, NULL, px, w * 4);
  SDL_SetTextureScaleMode(t, SDL_SCALEMODE_NEAREST);
  SDL_RenderTexture(r, t, NULL, NULL);
  SDL_RenderPresent(r);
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

/* Pictures/Pic2-8 and Intro/Pic1 (picture 1), loaded when first shown;
 * NULL if missing.
 */
static const uint8_t *picture(struct platform *p, int n)
{
  char name[32];

  if (n < 1 || n > 8)
    return NULL;
  if (p->pic_state[n] == 0)
  {
    snprintf(name, sizeof name, n == 1 ? "Intro/Pic%d" : "Pictures/Pic%d", n);
    p->pic_state[n] = load_unpacked(p->dir, name, p->pic[n], W * H) == 0 ? 1 : -1;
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
static void lb_frame(struct platform *p)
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
  target = (int)((ticks() - lb->at) / 20);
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
static void wipe_run(struct platform *p, int back)
{
  int step;

  memcpy(p->lb.src, p->px, sizeof p->lb.src);
  for (step = 0; step < 32; step++)
  {
    wipe(p->px, p->lb.src, back ? 31 - step : step, p->pal[FRONT_CLEAR]);
    show(p->ren, p->tex, p->px, W, 0);
    SDL_Delay(20);
  }
}

static void wipe_away(struct platform *p)
{
  wipe_run(p, 0);
}

/* The race screen, or the front end's screen `menu` over the picture `pic`
 * (or none), into px.
 */
static void paint(struct platform *p,
                  const uint8_t   *menu,
                  const uint8_t   *pic)
{
  const uint8_t *src;
  int            i;

  src = screen_at(p->g, (uint32_t)rd32(p->g, SCREEN_BASE) + (uint32_t)rd32(p->g, BANK) * 0xA000);
  for (i = 0; i < W * H / 2; i++)
  {
    p->px[2 * i] = p->pal[menu != NULL ? menu[2 * i] : src[i] & 15];
    p->px[2 * i + 1] = p->pal[menu != NULL ? menu[2 * i + 1] : src[i] >> 4];
  }
  for (i = 0; pic != NULL && i < W * H; i++)
    if (menu[i] == FRONT_CLEAR)
      p->px[i] = mode13(pic[i]);
}

/* Show the race screen, or the front end's screen `menu` over the picture
 * `pic` (or none).
 */
static void present(struct platform *p,
                    int              save,
                    const uint8_t   *menu,
                    const uint8_t   *pic)
{
  paint(p, menu, pic);
  if (p->lb.at && menu != NULL)
    lb_frame(p);
  show(p->ren, p->tex, p->px, W, save);
}

/* The stream's callback, called with the stream locked. */
static void audio(void *user, SDL_AudioStream *stream, int more, int total)
{
  int16_t buf[512 * 2];
  int     frames;

  (void)total;
  while (more > 0)
  {
    frames = more / 4 < 512 ? (more + 3) / 4 : 512;
    snd_mix(user, buf, frames);
    SDL_PutAudioStreamData(stream, buf, frames * 4);
    more -= frames * 4;
  }
}

/* The front end's key for an event, or 0. */
static int menu_key(const SDL_Event *ev)
{
  if (ev->type == SDL_EVENT_TEXT_INPUT)
    return (unsigned char)ev->text.text[0] < 127 ? ev->text.text[0] : 0;
  if (ev->type == SDL_EVENT_GAMEPAD_BUTTON_DOWN)
    switch (ev->gbutton.button)
    {
    case SDL_GAMEPAD_BUTTON_DPAD_UP:
      return KEY_UP;
    case SDL_GAMEPAD_BUTTON_DPAD_DOWN:
      return KEY_DOWN;
    case SDL_GAMEPAD_BUTTON_DPAD_LEFT:
      return KEY_LEFT;
    case SDL_GAMEPAD_BUTTON_DPAD_RIGHT:
      return KEY_RIGHT;
    case SDL_GAMEPAD_BUTTON_SOUTH:
      return KEY_OK;
    case SDL_GAMEPAD_BUTTON_EAST:
      return KEY_BACK;
    default:
      return 0;
    }
  if (ev->type != SDL_EVENT_KEY_DOWN)
    return 0;
  switch (ev->key.scancode)
  {
  case SDL_SCANCODE_UP:
    return KEY_UP;
  case SDL_SCANCODE_DOWN:
    return KEY_DOWN;
  case SDL_SCANCODE_LEFT:
    return KEY_LEFT;
  case SDL_SCANCODE_RIGHT:
    return KEY_RIGHT;
  case SDL_SCANCODE_RETURN:
  case SDL_SCANCODE_KP_ENTER:
    return KEY_OK;
  case SDL_SCANCODE_ESCAPE:
    return KEY_BACK;
  case SDL_SCANCODE_BACKSPACE:
    return KEY_DELETE;
  default:
    return 0;
  }
}

/* Redefine control f->bind from a key or button event; 1 when done. */
static int bind(struct platform *p, const SDL_Event *ev)
{
  if (ev->type == SDL_EVENT_KEY_DOWN && ev->key.scancode != SDL_SCANCODE_ESCAPE)
    p->bind_key[p->f.bind] = ev->key.scancode;
  else if (ev->type == SDL_EVENT_GAMEPAD_BUTTON_DOWN)
    p->bind_pad[p->f.bind] = ev->gbutton.button;
  else if (ev->type != SDL_EVENT_KEY_DOWN)
    return 0;
  p->f.bind = -1;
  return 1;
}

/* Play tune (-1 the intro's, NO_TUNE: stop), from the top unless it already plays: runimage's
 * PROCJ attaches ExtensionMod to channels 1-4 and loads the tune.
 */
static void play(struct platform *p, int tune)
{
  int32_t ch;

  SDL_LockAudioStream(p->dev);
  if (tune == NO_TUNE)
  {
    music_stop(p->g);
  }
  else if (tune != p->playing || !music_playing(p->g))
  {
    for (ch = 1; ch <= 4; ch++)
      snd_attach(p->g, ch, "ExtensionMod");
    if (music_load(p->g, p->dir, tune) != 0)
      tune = NO_TUNE;
  }
  SDL_UnlockAudioStream(p->dev);
  p->playing = tune;
}

/* Open a game controller as it arrives. */
static void add_pad(struct platform *p, const SDL_Event *ev)
{
  int i;

  if (ev->type == SDL_EVENT_GAMEPAD_ADDED)
    for (i = 0; i < 2; i++)
      if (p->pad[i] == NULL)
      {
        p->pad[i] = SDL_OpenGamepad(ev->gdevice.which);
        break;
      }
}

/* Events while the intro shows: 1 for a key or button, *quit for the window. */
static int skip_key(struct platform *p, int *quit)
{
  SDL_Event ev;
  int       skip;

  skip = 0;
  while (SDL_PollEvent(&ev))
  {
    add_pad(p, &ev);
    if (ev.type == SDL_EVENT_QUIT)
      *quit = 1;
    if (ev.type == SDL_EVENT_KEY_DOWN || ev.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN)
      skip = 1;
  }
  return skip;
}

/* Intro.Intro at 50 Hz, then Intro/Pic1 with the intro's tune while
 * runimage would load the game. Returns 1 to quit (the window closed or
 * the shot taken).
 */
static int intro(struct platform *p, int shot_at, int *frame)
{
  SDL_Texture   *wide;
  int            run;
  int            quit;
  int            skip;
  int            i;
  const uint8_t *pic;
  uint32_t       end;

  wide = SDL_CreateTexture(p->ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, INTRO_W, INTRO_H);
  SDL_LockAudioStream(p->dev);
  run = wide != NULL && intro_init(p->g, &p->intro, p->dir) == 0;
  SDL_UnlockAudioStream(p->dev);
  quit = 0;
  skip = 0;
  while (run && !skip && !quit)
  {
    SDL_LockAudioStream(p->dev);
    run = intro_step(p->g, &p->intro);
    SDL_UnlockAudioStream(p->dev);
    intro_pixels(&p->intro, p->intro_px);
    for (i = 0; i < INTRO_W * INTRO_H; i++)
      p->intro_argb[i] = 0xFF000000u | intro_rgb[p->intro_px[i]];
    show(p->ren, wide, p->intro_argb, INTRO_W, *frame == shot_at);
    quit = (*frame)++ == shot_at;
    skip = skip_key(p, &quit);
    SDL_Delay(20);
  }
  if (wide != NULL)
    SDL_DestroyTexture(wide);
  SDL_LockAudioStream(p->dev);
  snd_control(p->g, 1, 0, 0x100, 0);  /* the Fuzz off, if skipped */
  snd_voices(p->g, 4);  /* PROCp: VOICES 4 for the menus */
  SDL_UnlockAudioStream(p->dev);
  if (quit)
    return 1;
  play(p, -1);   /* line 420: ExS_MusicStart */
  pic = picture(p, 1);
  end = ticks() + PIC1_MS;
  skip = 0;
  while (pic != NULL && !skip && !quit && (int32_t)(end - ticks()) > 0)
  {
    for (i = 0; i < W * H; i++)
      p->intro_argb[i] = mode13(pic[i]);
    show(p->ren, p->tex, p->intro_argb, W, *frame == shot_at);
    quit = (*frame)++ == shot_at;
    skip = skip_key(p, &quit);
    SDL_Delay(FRAME_MS);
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

/* Driver 1 to driver.txt, driver 2 to driver2.txt, whichever is chosen. */
static void save_drivers(const struct front *f,
                         const char         *path1,
                         const char         *path2)
{
  game_save(&f->d, f->who == 0 ? path1 : path2);
  game_save(&f->other, f->who == 0 ? path2 : path1);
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
static void files(struct platform *p,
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
    snprintf(out, size, "%s%s.%s", p->pref_dir, sub, name);
  for (game = 0; game < 2; game++)
  {
    if (game)
      snprintf(where, sizeof where, "%s/%s/", p->dir, sub);
    else
      snprintf(where, sizeof where, "%s", p->pref_dir[0] != '\0' ? p->pref_dir : "./");
    d = opendir(where);
    while (d != NULL && (e = readdir(d)) != NULL)
    {
      file_name(got, e->d_name, sub, game);
      if (got[0] == '\0')
        continue;
      if (f->listed < 40)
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

/* PROCmb's loop, after each frame of the attract mode: the next camera
 * every 32 frames, the replay from the start again at its end. Returns 0
 * after 2000 frames.
 */
static int attract_step(struct platform *p)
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
    car = (uint32_t)rd32(g, 0x6ECF0 + (uint32_t)slot * 4);
    v = (rd32(g, car + 0x18) + 1) % 4;
    wr32(g, car + 0x18, v == 1 ? 2 : v);
  }
  p->attract_frames++;
  /* at the end of the recording, from the start again */
  if (rd32(g, 0x75054) == 1 && rd32(g, 0x75058) >= rd32(g, 0x7BDF0))
  {
    race_rewind(g);
    wr32(g, 0x75054, 0);
  }
  return p->attract_frames <= 2000;
}

/* The car sounds, then race_start. */
static int start(struct platform *p, const struct front *f)
{
  struct sr *g;
  int32_t base;
  int ok;

  g = p->g;
  /* runimage 10510: with music while driving the car sounds move to
   * channels 5-8 (Ok% = 4)
   */
  base = f->drive_music ? 4 : 0;
  wr32(g, 0x70D8C, base);
  wr32(g, 0x5ACDC, base);
  SDL_LockAudioStream(p->dev);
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
  ok = race_start(g) ? 1 : rd32(g, 0x6FC8C) == 4 ? 2 : 0;
  SDL_UnlockAudioStream(p->dev);
  return ok;
}

static uint32_t grid_car(struct sr *g, int slot)
{
  return (uint32_t)rd32(g, 0x6ECF0 + (uint32_t)slot * 4);
}

/* Lines 13180-13190: PROCq's grid with !Qk% = 1, so od% stops after placing
 * the cars, and the camera on the player's car.
 */
static void browse_begin(struct platform *p, int league, int track)
{
  struct sr     *g;
  struct browse *b;
  uint32_t       cam;
  int            i;

  g = p->g;
  b = &p->browse;
  cam = grid_car(g, 6);
  detail(g, p->f.detail, 1); /* !rk% = 0 */
  wr32(g, 0x6FC5C, 1);
  race_start(g);
  wr32(g, 0x6FC5C, 0);
  wr32(g, 0x5ACBC, rd32(g, (uint32_t)rd32(g, 0x703EC))); /* the screen, as a race leaves it */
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
  race_view(g, cam);
}

static void click(struct platform *p,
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

static void backdrop_begin(struct platform *p)
{
  struct sr *g;
  int        i;

  g = p->g;
  detail(g, p->f.detail, 1);
  wr32(g, 0x6FC5C, 1); /* !Qk% = 1: CALL od% */
  race_start(g);
  wr32(g, 0x6FC5C, 0);
  wr32(g, 0x5ACBC, rd32(g, (uint32_t)rd32(g, 0x703EC)));
  for (i = 0; i <= 6; i++)
    wr32(g, grid_car(g, i) + 0xF0, 3);
  wr32(g, grid_car(g, 0) + 0x38, 180 * 16);
  p->backdrop.step = p->f.fast ? 0 : 16; /* ma% = 1: nn% = 0, one frame */
  p->backdrop.on = 1;
}

static void backdrop_frame(struct platform *p)
{
  struct sr *g;
  uint32_t   cam;

  g = p->g;
  cam = grid_car(g, 0);
  wr32(g, cam + 0xF0, 3 + p->backdrop.step * 16);
  wr32(g, cam + 0x3C, 200 + (p->backdrop.step << 4));
  race_view(g, cam);
  if (p->backdrop.step-- == 0 && !p->f.fast)
    click(p, "Finished", -15, 5376);
}

/* Lines 13290-13330: the path to car `to`, a straight line on the ground
 * while the camera turns 15 degrees a frame, pulls in and rises then falls.
 */
static void browse_fly(struct platform *p, int to)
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
static void browse_frame(struct platform *p)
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
  }
}

/* PROCib (lines 13880 and 14020): the screen wiped away and the view of the
 * track wiped back behind Information's table (`open`), the camera moved by
 * the trailer's ?Va% (&5A85B); or after it the same back to the car looked
 * at (PROCkb).
 */
static void browse_info(struct platform *p, int open)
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
  SDL_LockAudioStream(p->dev);
  race_view(g, cam);
  SDL_UnlockAudioStream(p->dev);
  paint(p, NULL, NULL);
  wipe_run(p, 1);
  b->info = open;
}

/* PROCp (line 15260): VOICES 4 and PROCB(0)'s *VOLUME, 1 for Sound Off or
 * 95 + cb% * 8.
 */
static void menu_sound(struct platform *p)
{
  SDL_LockAudioStream(p->dev);
  snd_voices(p->g, 4);
  snd_volume(p->g, p->f.volume == 0 ? 1 : 95 + (p->f.volume << 3));
  SDL_UnlockAudioStream(p->dev);
}

/* PROCx (line 15120): a menu sound on channel 1, only with no menu music
 * (M% = 0) and Sound FX on (la% = 1).
 */
static void click(struct platform *p,
                  const char      *name,
                  int32_t          amp,
                  int32_t          pitch)
{
  if (p->f.menu_music || !p->f.sound_fx)
    return;
  SDL_LockAudioStream(p->dev);
  snd_attach(p->g, 1, name);  /* CHANNELVOICE 1 */
  snd_control(p->g, 1, amp, pitch, -1);
  SDL_UnlockAudioStream(p->dev);
}

/* Load the track and the session's settings: 4 when the session is ready
 * to start, 3 when a race goes to the entrant browser first, 0 when the
 * track is missing.
 */
static int session(struct platform *p)
{
  struct sr    *g;
  struct front *f;
  int           league;
  int           track;

  g = p->g;
  f = &p->f;
  /* practice is of the league and track chosen (O% and `a%) */
  league = f->killer ? 9 : f->kind == GAME_PRACTICE ? f->practice_league : f->d.league;
  track = f->killer ? 6 + f->killer : f->kind == GAME_PRACTICE ? f->practice_track : f->d.track;
  if (load_race(g, p->dir, f->d.series, league, track) != 0)
  {
    f->note = f->d.series == 1 ? "Series 1 Tracks Not Present" : "Series 2 Tracks Not Present"; /* FNl, line 12410 */
    return 0;
  }
  if (f->two)
    game_setup2(g, &f->d, &f->other, f->kind, league, track, f->others, f->lives);
  else
    p->browse.player = game_setup(g, &f->d, f->kind, league, track, f->others);
  if (f->kind == GAME_RACE && !f->two)
  {
    SDL_LockAudioStream(p->dev);
    browse_begin(p, league, track);
    SDL_UnlockAudioStream(p->dev);
    return 3;
  }
  return 4;
}

int main(int argc, char **argv)
{
  struct platform *p;
  struct sr       *g;
  struct front    *f;
  uint8_t    *menu;
  uint8_t    *text;
  int         i;
  SDL_Window *win;
  char       *pref;
  char        driver_path[1024];
  char        keys_path[1024];
  char        options_path[1024];
  char        path[1100];
  struct driver loaded; /* a driver from a Drivers file */
  char           driver2_path[1024];
  char           names[BINDINGS][48];
  const char    *bound[BINDINGS];
  int            racing;
  int            panel;    /* a loaded video's panel is showing */
  Uint32         panel_at;
  char           date[40];
  const uint8_t *scr;
  int            replaying;
  int            recorded;
  int            attract;
  Uint32         scroll_at; /* PROCnb's scroll started, or 0 */
  uint32_t       idle;
  struct front quiet;
  int           was_main;   /* the main menu showed before the key */
  int           quit;
  uint32_t      next;
  SDL_Event     ev;
  const char   *env;
  int           shot_at;
  int           frame;
  int           k;
  int           act;
  int           league;
  int           track;
  uint32_t      now;
  SDL_AudioSpec want;

  if (argc != 2 && argc != 4)
  {
    fprintf(stderr, "usage: %s GAMEDIR [LEAGUE TRACK]\n", argv[0]);
    return 1;
  }
  p = calloc(1, sizeof *p);
  g = sr_new();
  if (p == NULL || g == NULL)
    return 1;
  p->g = g;
  p->dir = argv[1];
  memcpy(p->bind_key, default_key, sizeof p->bind_key);
  memcpy(p->bind_pad, default_pad, sizeof p->bind_pad);
  p->playing = NO_TUNE;
  f = &p->f;
  menu = p->menu;
  text = p->text;
  for (i = 0; i < 16; i++)
    p->pal[i] = 0xFF000000u | (vidc[i] & 15u) * 0x110000u | (vidc[i] >> 4 & 15u) * 0x1100u |
             (vidc[i] >> 8 & 15u) * 0x11u;
  if (snd_load(g, argv[1]) != 0 || load_names(argv[1], g->names, sizeof g->names) != 0 ||
      load_race(g, argv[1], 1, 1, 1) != 0)
    return 1;
  front_font(g);
  if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_GAMEPAD))
  {
    fprintf(stderr, "SDL_Init: %s\n", SDL_GetError());
    return 1;
  }
  pref = SDL_GetPrefPath("sr2000", "StuntRacer2000");
  snprintf(driver_path, sizeof driver_path, "%sdriver.txt", pref != NULL ? pref : "");
  snprintf(driver2_path, sizeof driver2_path, "%sdriver2.txt", pref != NULL ? pref : "");
  snprintf(keys_path, sizeof keys_path, "%skeys.txt", pref != NULL ? pref : "");
  snprintf(options_path, sizeof options_path, "%soptions.txt", pref != NULL ? pref : "");
  snprintf(p->pref_dir, sizeof p->pref_dir, "%s", pref != NULL ? pref : "");
  SDL_free(pref);
  load_keys(p, keys_path);
  front_init(f, game_load(&f->d, driver_path) == 0);
  if (game_load(&f->other, driver2_path) != 0)
    game_new(&f->other, "Player 2");
  load_options(options_path, f);
  front_series(f);
  win = SDL_CreateWindow("Stunt Racer 2000", W * SCALE, H * SCALE, SDL_WINDOW_RESIZABLE);
  p->ren = win != NULL ? SDL_CreateRenderer(win, NULL) : NULL;
  if (win == NULL || p->ren == NULL)
  {
    fprintf(stderr, "SDL: %s\n", SDL_GetError());
    return 1;
  }
  SDL_SetRenderVSync(p->ren, 1);
  SDL_SetRenderLogicalPresentation(p->ren, W, H, SDL_LOGICAL_PRESENTATION_INTEGER_SCALE);
  SDL_StartTextInput(win);  /* the front end's typed names */
  p->tex = SDL_CreateTexture(p->ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, W, H);
  SDL_zero(want);
  want.freq = SND_RATE;
  want.format = SDL_AUDIO_S16;
  want.channels = 2;
  SDL_SetHint(SDL_HINT_AUDIO_DEVICE_SAMPLE_FRAMES, "512");
  p->dev = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &want, audio, g); /* SDL resamples */
  if (p->dev == NULL)
    fprintf(stderr, "SDL audio: %s\n", SDL_GetError());
  SDL_ResumeAudioStreamDevice(p->dev);
  env = getenv("SR_SHOT");
  shot_at = env != NULL ? atoi(env) : -1;
  frame = 0;
  if (argc == 2)
  {
    if (intro(p, shot_at, &frame))
    {
      SDL_Quit();
      return 0;
    }
    play(p, f->menu_music ? f->tune : NO_TUNE);
  }
  /* LEAGUE TRACK: a practice there, without the front end */
  racing = 0;
  replaying = 0;
  panel = 0;
  panel_at = 0;
  if (argc == 4)
  {
    league = atoi(argv[2]);
    track = atoi(argv[3]);
    if (load_race(g, argv[1], 1, league, track) != 0)
      return 1;
    detail(g, 0, 1);
    if (!race_start(g))
      return 1;
    racing = 1;
  }
  recorded = 0;
  attract = 0;
  scroll_at = 0;
  quit = 0;
  next = ticks();
  idle = next;
  while (!quit)
  {
    while (SDL_PollEvent(&ev))
    {
      if (ev.type == SDL_EVENT_QUIT)
        quit = 1;
      add_pad(p, &ev);
      if (ev.type == SDL_EVENT_KEY_DOWN || ev.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN)
      {
        idle = ticks();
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
        k = menu_key(&ev);
        if (p->browse.step >= 0)
          continue;
        if (p->browse.info == 1 && (k == KEY_OK || k == KEY_BACK))
        {
          browse_info(p, 0);
          continue;
        }
        if (p->browse.info)
        {
          p->browse.info = k != KEY_OK && k != KEY_BACK ? p->browse.info : 0;
          continue;
        }
        if (k == 'i' || k == 'I') /* Information: PROCib */
        {
          browse_info(p, 1);
        }
        else if (k == 'a' || k == 'A')  /* Advice for Racers: PROCMa */
        {
          p->browse.info = 2;
        }
        else if (k == 'p' || k == 'P')  /* Performance: PROCjb */
        {
          p->browse.info = 3;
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
          recorded = 0;
          play(p, f->menu_music ? f->tune : NO_TUNE);
        }
        continue;
      }
      if (racing)
        continue;
      if (f->bind >= 0)
      {
        if (bind(p, &ev))
          save_keys(p, keys_path);
        continue;
      }
      k = menu_key(&ev);
      was_main = front_main(f);
      act = k != 0 ? front_key(g, f, k) : FRONT_MENU;
      if (k == KEY_OK)  /* FNm's choice (line 1120) */
        click(p, "Start", -13, 16640);
      if (!was_main && front_main(f))  /* PROCha's first drawing, tb% (line 820) */
        click(p, "Finished", -15, 5376);
      if (act == FRONT_QUIT)
      {
        quit = 1;
      }
      else if (act == FRONT_SAVE)
      {
        save_drivers(f, driver_path, driver2_path);
      }
      else if (act == FRONT_MUSIC || act == FRONT_OPTION)
      {
        play(p, f->menu_music ? f->tune : NO_TUNE);
        save_options(options_path, f);
      }
      else if (act == FRONT_WIPE)
      {
        p->lb.at = ticks();
        p->lb.times = 5;
        p->lb.done = 0;
      }
      else if (act == FRONT_INFO)     /* FNi and FNj: the track and its Rec file */
      {
        recorded = 0;
        if (load_race(g, argv[1], f->d.series, f->practice_league, f->practice_track) != 0)
        {
          front_key(g, f, KEY_BACK);
          f->note = f->d.series == 1 ? "Series 1 Tracks Not Present" : "Series 2 Tracks Not Present";
        }
        else if (front_backdrop(f))      /* PROCMa(TRUE) */
        {
          backdrop_begin(p);
          if (!f->fast)
            click(p, "Zoom", -15, 2560);
        }
      }
      else if (act == FRONT_LIST)
      {
        files(p, NULL, NULL, 0);
      }
      else if (act == FRONT_SAVE_DRIVER)    /* PROCP */
      {
        snprintf(path, sizeof path, "%sDrivers.%s", p->pref_dir, f->file);
        f->note = game_save_original(&f->d, path) == 0 ? "Driver saved" : "Cannot save the driver";
      }
      else if (act == FRONT_LOAD_DRIVER)    /* PROCO */
      {
        files(p, f->file, path, sizeof path);
        k = game_load_original(&loaded, path);
        if (k == 0)
        {
          f->d = loaded;
          game_series(&f->d, f->series);
          f->have = 1;
          save_drivers(f, driver_path, driver2_path);
        }
        f->note = k == 0 ? "Driver loaded" : k == -2 ? "Suspended: suspect Track I.D Card" : "Cannot load the driver";
      }
      else if (act == FRONT_SAVE_VIDEO)
      {
        snprintf(path, sizeof path, "%sRecorder.%s", p->pref_dir, f->file);
        f->note = game_save_video(g, path) == 0 ? "Video saved" : "Cannot save the video";
      }
      else if (act == FRONT_REPLAY || act == FRONT_DEMO || act == FRONT_LOAD_VIDEO)
      {
        play(p, f->drive_music ? f->tune : NO_TUNE);
        f->drivers = 0;
        files(p, f->file, path, sizeof path);
        if (act != FRONT_REPLAY)
          recorded = 0; /* kb% = FALSE: the session's recording is gone */
        if (act == FRONT_REPLAY)
        {
          game_replay(g);
        }
        else if (act == FRONT_LOAD_VIDEO && game_load_video(g, argv[1], path) != 0)
        {
          f->note = "Cannot load the video";
          act = FRONT_MENU;
        }
        else if (act == FRONT_DEMO && load_race(g, argv[1], f->d.series, f->practice_league, f->practice_track) == 0)
        {
          game_demo(g);
        }
        else if (act == FRONT_DEMO)
        {
          f->note = f->d.series == 1 ? "Series 1 Tracks Not Present" : "Series 2 Tracks Not Present";
          act = FRONT_MENU;
        }
        if (act != FRONT_MENU && (k = start(p, f)) != 0)
        {
          racing = 1;
          replaying = 1;
          panel = k == 2;
          panel_at = ticks();
          video_date(date, sizeof date, path);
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
        recorded = 0; /* load_race cleared memory, the recording with it */
        play(p, f->menu_music ? f->tune : NO_TUNE);
      }
    }
    if (!racing)
      menu_sound(p);
    if (p->browse.on)
    {
      if (p->browse.step >= 0)
      {
        SDL_LockAudioStream(p->dev);
        browse_frame(p);
        SDL_UnlockAudioStream(p->dev);
      }
      scr = screen_at(g, (uint32_t)rd32(g, SCREEN_BASE) + (uint32_t)rd32(g, BANK) * 0xA000);
      for (i = 0; i < W * H / 2; i++)
      {
        menu[2 * i] = scr[i] & 15;
        menu[2 * i + 1] = scr[i] >> 4;
      }
      if (p->browse.info == 2)
        front_advice(g, menu);
      else if (p->browse.info == 3)
        front_performance(g, menu, &f->d, p->browse.league, p->browse.track, p->browse.slot, p->browse.player);
      else if (p->browse.info)
        front_entrants(g, menu, &f->d, p->browse.league, p->browse.track, p->browse.player);
      else if (p->browse.step < 0)
        front_browse(g, menu, game_entrant(g, &f->d, p->browse.league, p->browse.track, p->browse.slot, p->browse.player),
                     p->browse.slot,
                     game_rating(g, &f->d, p->browse.league, p->browse.track, p->browse.slot, p->browse.player),
                     game_rating_name(game_rating(g, &f->d, p->browse.league, p->browse.track, p->browse.slot,
                                                  p->browse.player)));
      present(p, frame == shot_at, menu, NULL);
    }
    else if (racing && panel && ticks() - panel_at < 5000)
    {
      scr = screen_at(g, (uint32_t)rd32(g, SCREEN_BASE) + (uint32_t)rd32(g, BANK) * 0xA000);
      for (i = 0; i < W * H / 2; i++)
      {
        menu[2 * i] = scr[i] & 15;
        menu[2 * i + 1] = scr[i] >> 4;
      }
      front_video(g, menu, date);
      present(p, frame == shot_at, menu, NULL);
    }
    else if (racing)
    {
      if (panel)
      {
        wipe_away(p);  /* line 2940 */
        SDL_LockAudioStream(p->dev);
        race_resume(g);
        SDL_UnlockAudioStream(p->dev);
        panel = 0;
      }
      read_keys(p);
      SDL_LockAudioStream(p->dev);
      k = race_loop(g);
      if (attract && !attract_step(p))
        attract = racing = replaying = 0;
      SDL_UnlockAudioStream(p->dev);
      present(p, frame == shot_at, NULL, NULL);
      if (!k)
      {
        racing = 0;
        if (argc == 4)
          quit = 1;
        if (replaying)
        {
          replaying = 0;
          play(p, f->menu_music ? f->tune : NO_TUNE);
          continue;
        }
        recorded = 1;
        if (f->two)
          game_finish2(g, &f->d, &f->other, &f->r);
        else
          game_finish(g, &f->d, f->kind, f->d.league, f->d.track, &f->r);
        front_results(f);
        if (front_backdrop(f))   /* PROCXa */
        {
          backdrop_begin(p);
          if (!f->fast)
            click(p, "Zoom", -15, 2560);
        }
        save_drivers(f, driver_path, driver2_path);
        /* PROCp, or the Finale for the championship (line 12610) */
        play(p, front_won(f) ? 3 : f->menu_music ? f->tune : NO_TUNE);
      }
    }
    else
    {
      for (i = 0; i < BINDINGS; i++)
      {
        snprintf(names[i], sizeof names[i], "%s / %s", SDL_GetScancodeName(p->bind_key[i]),
                 SDL_GetGamepadStringForButton((SDL_GamepadButton)p->bind_pad[i]));
        bound[i] = names[i];
      }
      /* PROCja after 30 s in the main menu: RND(3) of PROClb (the
       * wipe), PROCmb (the last session's replay, when there is one)
       * and PROCnb (the title scrolling up over the menu, 480 rows at
       * 50 Hz).
       */
      if (p->lb.at && ticks() - p->lb.at > (Uint32)(128 * p->lb.times + 1) * 20)
        p->lb.at = 0;
      if (scroll_at && (!front_main(f) || ticks() - scroll_at > 481 * 20))
        scroll_at = 0;
      if (front_main(f) && !p->lb.at && !scroll_at && ticks() - idle > 30000)
      {
        idle = ticks();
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
        else if (recorded && rd32(g, 0x7BDF0) >= 300)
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
      front_draw(g, f, menu, bound);
      p->backdrop.on = p->backdrop.on && front_backdrop(f);
      if (p->backdrop.on)
      {
        if (p->backdrop.step >= 0)
        {
          SDL_LockAudioStream(p->dev);
          backdrop_frame(p);
          SDL_UnlockAudioStream(p->dev);
        }
        /* PROCa's outline in colour 9 round the text, then the view */
        scr = screen_at(g, (uint32_t)rd32(g, SCREEN_BASE) + (uint32_t)rd32(g, BANK) * 0xA000);
        for (i = 0; i < W * H; i++)
          text[i] = menu[i] != FRONT_CLEAR;
        for (i = 0; i < W * H; i++)
          if (!text[i] && !near_text(text, i))
            menu[i] = i & 1 ? scr[i / 2] >> 4 : scr[i / 2] & 15;
      }
      if (scroll_at)
        front_scroll(g, menu, (int32_t)((ticks() - scroll_at) / 20));
      present(p, frame == shot_at, menu, picture(p, front_picture(f)));
    }
    if (frame++ == shot_at)
      quit = 1;
    next += FRAME_MS;
    now = ticks();
    if ((int32_t)(next - now) > 0)
      SDL_Delay(next - now);
    else
      next = now;
  }
  SDL_Quit();
  sr_free(g);
  free(p);
  return 0;
}
