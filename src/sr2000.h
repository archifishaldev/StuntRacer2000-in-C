/* sr2000.h -- the game's interface to its host */

/* The game, as a host sees it. The host makes a game state, opens its
 * window and sound, and calls sr_run, which keeps the original's loop and
 * calls back to the host for everything outside the game: the screen, the
 * clock, the keys and the sound's lock. The host mixes the sound with
 * snd_mix, under that lock. Nothing here knows of SDL (src/sdl.c is a host).
 */
#ifndef SR_SR2000_H
#define SR_SR2000_H

#include <stdint.h>

struct sr;

#define SR_W 320  /* the screen, in pixels (the intro's are half as wide) */
#define SR_H 256

#define SND_RATE 20833  /* samples a second per channel (48 us, the game's Sound_Configure) */

/* The front end's keys: a printable character or one of these. FNm's
 * three buttons (lines 930-1090) choose with a step p%: KEY_OK is Return or
 * the mouse's Menu (+1), KEY_SELECT Space or Select (-1) and KEY_ALL Shift
 * or Adjust (0, as many as possible in the garage).
 */
enum { KEY_UP = 1, KEY_DOWN, KEY_LEFT, KEY_RIGHT, KEY_OK, KEY_BACK, KEY_DELETE, KEY_ALL, KEY_SELECT };

/* The redefinable controls, bit c of a player's control bits for control
 * c: steer left, steer right, accelerate, brake, nitro and turbo boost.
 * There are three sets, as the original's key drivers have: binding b is
 * set b / CONTROLS's control b % CONTROLS. Set 0 is the keys of a player
 * alone at the keyboard (&7574C), set 1 player 2's and set 2 player 1's
 * when two share it (&757CC). Sets 0 and 1 also hold player 1's and player
 * 2's game controller buttons.
 */
enum { CONTROLS = 6, BINDINGS = 3 * CONTROLS };

/* A player's control method (FNt): the keys, the mouse at speed 1-3
 * (CONTROL_MOUSE + speed - 1) or the player's game controller.
 * CONTROL_SHARED is the keys when both players race on them (device 1).
 */
enum { CONTROL_KEYBOARD, CONTROL_MOUSE, CONTROL_JOYSTICK = 4, CONTROL_SHARED };

/* An event from the host. */
enum
{
  SR_QUIT = 1,  /* the window closed */
  SR_PRESS,     /* a key or button down: key is the KEY_* for it, or 0;
                 * a mouse's Select gives KEY_SELECT, Menu KEY_OK and
                 * Adjust KEY_ALL
                 */
  SR_TEXT,      /* a character typed: key is the character */
  SR_MOVE       /* the mouse moved: x, y is the pointer */
};

struct sr_event
{
  int type;
  int key;
  int repeat;  /* SR_PRESS: the key held down, repeating */
  int x, y;    /* SR_PRESS from the mouse and SR_MOVE: the pointer, in SR_W by SR_H pixels; else -1 */
};

/* The host: what to run, and the callbacks, each passed `opaque`. */
struct sr_host
{
  void       *opaque;
  const char *dir;       /* GAMEDIR: the original game's files */
  const char *pref_dir;  /* the player's files, "" or ending in a separator */
  int         league;    /* with track, a practice there, without the front end; 0 for the front end */
  int         track;
  int         shot_at;   /* the frame drawn with `save` set, after which the game stops; -1 for none */

  /* Show w by SR_H pixels of ARGB (w is SR_W, or twice it for the intro),
   * and with `save` keep them as a screenshot.
   */
  void (*draw)(void *opaque, const uint32_t *argb, int w, int save);
  void (*delay)(void *opaque, uint32_t ms);
  uint32_t (*ticks)(void *opaque); /* milliseconds, wrapping at 32 bits */

  /* The next event into *ev: 0 when there are none. */
  int (*event)(void *opaque, struct sr_event *ev);

  /* The keys the car code reads, by RISC OS internal key number, and the
   * players' control bits from each one's control method (CONTROL_*), or
   * from the keys with method NULL (no race).
   */
  void (*controls)(void *opaque, const int32_t method[2], uint8_t key_state[256], int32_t race_input[2]);

  /* Bind `binding` to the key or button of the last SR_PRESS (Escape
   * leaves it), and its name for the Controls screen.
   */
  void (*bind)(void *opaque, int binding);
  const char *(*bound)(void *opaque, int binding);

  /* The sound's lock, round any change to the sound and snd_mix. */
  void (*lock)(void *opaque);
  void (*unlock)(void *opaque);
};

/* A game state, cleared, with the sound defaults; NULL if out of memory. */
struct sr *sr_new(void);

void sr_free(struct sr *g);

/* Run the game until it quits: 0, or 1 when the game's files will not load. */
int sr_run(struct sr *g, const struct sr_host *h);

/* Mix `frames` stereo frames (left, right) at SND_RATE into out. */
void snd_mix(struct sr *g, int16_t *out, int frames);

#endif
