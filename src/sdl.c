/* sdl.c -- the SDL3 host: window, keys, game controllers and sound */

/* The SDL3 host: the game (sr2000.h) runs on its callbacks.
 *
 * Usage: sr2000 GAMEDIR [LEAGUE TRACK]
 * GAMEDIR holds the original game's Code and Tracks-S1 (and Tracks-S2) directories. Without
 * LEAGUE TRACK it starts at the front end, the driver and the controls kept
 * in the SDL preference directory; with them, a practice on that track of
 * series 1 and nothing else.
 * With SR_SHOT=n in the environment it writes frame n to shot.ppm and stops.
 * The front end starts with the intro and Intro/Pic1; a key skips them.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <SDL3/SDL.h>

#include "sr2000.h"

#define SCALE 3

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
  /* FNm's pointer: ' / Z X as the arrows (lines 14820-14850) */
  { SDL_SCANCODE_APOSTROPHE, 0x4F }, { SDL_SCANCODE_SLASH, 0x68 }, { SDL_SCANCODE_Z, 0x61 },
  { SDL_SCANCODE_X, 0x42 },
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

/* The players' controls (sr2000.h's control bits): keys and game controller buttons,
 * redefinable from the front end and kept in keys.txt. The original's input
 * driver (&7555C) reads fixed keys, a joystick or the mouse. Player 2 has the
 * second game controller. The defaults are the original's: a player alone
 * at the keyboard (&7574C), player 2 (&75898) and player 1 when two share
 * it (&757CC). Set 2 has no game controller buttons; its entries are unused.
 */
static const int default_key[BINDINGS] =
{
  SDL_SCANCODE_Z, SDL_SCANCODE_X, SDL_SCANCODE_APOSTROPHE,
  SDL_SCANCODE_SLASH, SDL_SCANCODE_RETURN, SDL_SCANCODE_SPACE,
  SDL_SCANCODE_KP_2, SDL_SCANCODE_KP_3, SDL_SCANCODE_KP_MINUS,
  SDL_SCANCODE_KP_PLUS, SDL_SCANCODE_KP_ENTER, SDL_SCANCODE_KP_1,
  SDL_SCANCODE_X, SDL_SCANCODE_C, SDL_SCANCODE_A,
  SDL_SCANCODE_Z, SDL_SCANCODE_V, SDL_SCANCODE_SPACE,
};
static const int default_pad[BINDINGS] =
{
  SDL_GAMEPAD_BUTTON_DPAD_LEFT, SDL_GAMEPAD_BUTTON_DPAD_RIGHT, SDL_GAMEPAD_BUTTON_SOUTH,
  SDL_GAMEPAD_BUTTON_EAST, SDL_GAMEPAD_BUTTON_WEST, SDL_GAMEPAD_BUTTON_NORTH,
  SDL_GAMEPAD_BUTTON_DPAD_LEFT, SDL_GAMEPAD_BUTTON_DPAD_RIGHT, SDL_GAMEPAD_BUTTON_SOUTH,
  SDL_GAMEPAD_BUTTON_EAST, SDL_GAMEPAD_BUTTON_WEST, SDL_GAMEPAD_BUTTON_NORTH,
  SDL_GAMEPAD_BUTTON_DPAD_LEFT, SDL_GAMEPAD_BUTTON_DPAD_RIGHT, SDL_GAMEPAD_BUTTON_SOUTH,
  SDL_GAMEPAD_BUTTON_EAST, SDL_GAMEPAD_BUTTON_WEST, SDL_GAMEPAD_BUTTON_NORTH,
};

/* The host's state. */
struct platform
{
  struct sr       *g;
  SDL_Renderer    *ren;
  SDL_Texture     *tex;
  SDL_Texture     *wide;  /* the intro's, twice as wide */
  SDL_AudioStream *dev;
  char             pref_dir[1024];
  char             keys_path[1100];
  int              bind_key[BINDINGS];
  int              bind_pad[BINDINGS];
  SDL_Gamepad     *pad[2];
  SDL_Event        press;  /* the last key or button down */
  char             names[BINDINGS][48];
  float            mouse_x;  /* the mouse in OS units, 0-1279, for the Mouse control method */
};

#define STICK 12000   /* the left stick steers past this */

/* &75A34, the mouse: the pointer, put at 640 as the race starts (line
 * 10560), steers once 64 OS units off; Menu accelerates, Select brakes,
 * Adjust burns nitro. The turbo boost is the player's key. ponytail: the
 * host's mouse moves the pointer a pixel as a mouse step, whatever its
 * speed setting.
 */
static int32_t mouse(struct platform *p, int step, const bool *ks, int b)
{
  float                dx;
  SDL_MouseButtonFlags m;
  int32_t              bits;

  m = SDL_GetRelativeMouseState(&dx, NULL);
  p->mouse_x = SDL_clamp(p->mouse_x + dx * (float)(step * 2), 0.0f, 1279.0f);
  bits = p->mouse_x - 640 <= -64 ? 1 : p->mouse_x - 640 >= 64 ? 2 : 0;
  if (m & SDL_BUTTON_MASK(SDL_BUTTON_MIDDLE))
    bits |= 4;
  if (m & SDL_BUTTON_MASK(SDL_BUTTON_LEFT))
    bits |= 8;
  if (m & SDL_BUTTON_MASK(SDL_BUTTON_RIGHT))
    bits |= 0x10;
  if (ks[p->bind_key[b + 5]])
    bits |= 0x20;
  return bits;
}

static void controls(void         *opaque,
                     const int32_t method[2],
                     uint8_t       key_state[256],
                     int32_t       race_input[2])
{
  struct platform *p;
  const bool  *ks;
  size_t       i;
  int          grab;
  int          n;
  int32_t      bits;
  int          b;
  int          m;
  SDL_Gamepad *c;
  int          k;
  int          x;
  SDL_Window  *win;

  p = opaque;
  ks = SDL_GetKeyboardState(NULL);
  for (i = 0; i < sizeof keymap / sizeof keymap[0]; i++)
    key_state[keymap[i].key] = ks[keymap[i].sc];
  grab = 0;
  for (n = 0; n < 2; n++)
  {
    bits = 0;
    b = n * CONTROLS;
    m = method != NULL ? method[n] : CONTROL_KEYBOARD;
    c = m == CONTROL_JOYSTICK ? p->pad[n] : NULL;
    if (m >= CONTROL_MOUSE && m < CONTROL_JOYSTICK)
    {
      bits = mouse(p, m - CONTROL_MOUSE + 1, ks, b);
      grab = 1;
    }
    else if (m == CONTROL_KEYBOARD || m == CONTROL_SHARED)
    {
      /* device 0 reads set 0 whoever plays; device 1 sets 2 and 1 */
      k = m == CONTROL_KEYBOARD ? 0 : n == 0 ? 2 * CONTROLS : CONTROLS;
      for (i = 0; i < CONTROLS; i++)
        if (ks[p->bind_key[k + (int)i]])
          bits |= 1 << i;
    }
    else if (c != NULL)
    {
      for (i = 0; i < CONTROLS; i++)
        if (SDL_GetGamepadButton(c, (SDL_GamepadButton)p->bind_pad[b + (int)i]))
          bits |= 1 << i;
      x = SDL_GetGamepadAxis(c, SDL_GAMEPAD_AXIS_LEFTX);
      bits |= x < -STICK ? 1 : x > STICK ? 2 : 0;
    }
    race_input[n] = bits;
  }
  if (!grab)
  {
    p->mouse_x = 640;   /* MOUSETO 640, 512 for the next race */
    SDL_GetRelativeMouseState(NULL, NULL);
  }
  win = SDL_GetRenderWindow(p->ren);
  if (SDL_GetWindowRelativeMouseMode(win) != (grab != 0))
    SDL_SetWindowRelativeMouseMode(win, grab != 0);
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

static void shot(const uint32_t *px, int w)
{
  FILE *f;
  int   i;

  f = fopen("shot.ppm", "wb");
  if (f == NULL)
    return;
  fprintf(f, "P6 %d %d 255\n", w, SR_H);
  for (i = 0; i < w * SR_H; i++)
  {
    putc(px[i] >> 16 & 0xFF, f);
    putc(px[i] >> 8 & 0xFF, f);
    putc(px[i] & 0xFF, f);
  }
  fclose(f);
}

/* Show w by SR_H pixels of ARGB, stretched to the window (MODE 8 pixels
 * are half as wide).
 */
static void draw(void *opaque, const uint32_t *px, int w, int save)
{
  struct platform *p;
  SDL_Texture     *t;

  p = opaque;
  if (w != SR_W && p->wide == NULL)
    p->wide = SDL_CreateTexture(p->ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, w, SR_H);
  t = w == SR_W ? p->tex : p->wide;
  if (save)
    shot(px, w);
  SDL_UpdateTexture(t, NULL, px, w * 4);
  SDL_SetTextureScaleMode(t, SDL_SCALEMODE_NEAREST);
  SDL_RenderClear(p->ren);   /* the letterbox bars, else stale buffers show */
  SDL_RenderTexture(p->ren, t, NULL, NULL);
  SDL_RenderPresent(p->ren);
}

static void delay(void *opaque, uint32_t ms)
{
  (void)opaque;
  SDL_Delay(ms);
}

static uint32_t ticks(void *opaque)
{
  (void)opaque;
  return (uint32_t)SDL_GetTicks();
}

static void lock(void *opaque)
{
  SDL_LockAudioStream(((struct platform *)opaque)->dev);
}

static void unlock(void *opaque)
{
  SDL_UnlockAudioStream(((struct platform *)opaque)->dev);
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
  case SDL_SCANCODE_LSHIFT:
  case SDL_SCANCODE_RSHIFT:
    return KEY_ALL;
  case SDL_SCANCODE_SPACE:
    return KEY_SELECT;
  default:
    return 0;
  }
}

/* Redefine control b from the last key or button down, and keep it. */
static void bind(void *opaque, int b)
{
  struct platform *p;
  SDL_Event       *ev;

  p = opaque;
  ev = &p->press;
  if (ev->type == SDL_EVENT_KEY_DOWN && ev->key.scancode != SDL_SCANCODE_ESCAPE)
    p->bind_key[b] = ev->key.scancode;
  else if (ev->type == SDL_EVENT_GAMEPAD_BUTTON_DOWN)
    p->bind_pad[b] = ev->gbutton.button;
  save_keys(p, p->keys_path);
}

static const char *bound(void *opaque, int b)
{
  struct platform *p;

  p = opaque;
  if (b >= 2 * CONTROLS)    /* set 2: keys only */
    snprintf(p->names[b], sizeof p->names[b], "%s", SDL_GetScancodeName((SDL_Scancode)p->bind_key[b]));
  else
    snprintf(p->names[b], sizeof p->names[b], "%s / %s", SDL_GetScancodeName((SDL_Scancode)p->bind_key[b]),
             SDL_GetGamepadStringForButton((SDL_GamepadButton)p->bind_pad[b]));
  return p->names[b];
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

/* The next event the game wants, game controllers opened as they come. */
static int event(void *opaque, struct sr_event *e)
{
  struct platform *p;
  SDL_Event        ev;

  p = opaque;
  while (SDL_PollEvent(&ev))
  {
    add_pad(p, &ev);
    e->key = menu_key(&ev);
    e->repeat = ev.type == SDL_EVENT_KEY_DOWN && ev.key.repeat;
    e->x = -1;
    e->y = -1;
    if (ev.type == SDL_EVENT_QUIT)
    {
      e->type = SR_QUIT;
    }
    else if (ev.type == SDL_EVENT_KEY_DOWN || ev.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN)
    {
      e->type = SR_PRESS;
      p->press = ev;
    }
    else if (ev.type == SDL_EVENT_TEXT_INPUT)
    {
      e->type = SR_TEXT;
    }
    else if (ev.type == SDL_EVENT_MOUSE_MOTION)
    {
      SDL_ConvertEventToRenderCoordinates(p->ren, &ev);
      e->type = SR_MOVE;
      e->x = (int)ev.motion.x;
      e->y = (int)ev.motion.y;
    }
    else if (ev.type == SDL_EVENT_MOUSE_BUTTON_DOWN)
    {
      SDL_ConvertEventToRenderCoordinates(p->ren, &ev);
      e->type = SR_PRESS;
      e->key = ev.button.button == SDL_BUTTON_LEFT ? KEY_SELECT : ev.button.button == SDL_BUTTON_MIDDLE ? KEY_OK : KEY_ALL;
      e->x = (int)ev.button.x;
      e->y = (int)ev.button.y;
      p->press = ev;
    }
    else
    {
      continue;
    }
    return 1;
  }
  return 0;
}

int main(int argc, char **argv)
{
  struct platform *p;
  struct sr       *g;
  struct sr_host   h;
  char         *pref;
  SDL_Window   *win;
  SDL_AudioSpec want;
  const char   *env;
  int           bad;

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
  memcpy(p->bind_key, default_key, sizeof p->bind_key);
  memcpy(p->bind_pad, default_pad, sizeof p->bind_pad);
  if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_GAMEPAD))
  {
    fprintf(stderr, "SDL_Init: %s\n", SDL_GetError());
    return 1;
  }
  pref = SDL_GetPrefPath("sr2000", "StuntRacer2000");
  snprintf(p->pref_dir, sizeof p->pref_dir, "%s", pref != NULL ? pref : "");
  SDL_free(pref);
  snprintf(p->keys_path, sizeof p->keys_path, "%skeys.txt", p->pref_dir);
  load_keys(p, p->keys_path);
  win = SDL_CreateWindow("Stunt Racer 2000", SR_W * SCALE, SR_H * SCALE, SDL_WINDOW_RESIZABLE);
  p->ren = win != NULL ? SDL_CreateRenderer(win, NULL) : NULL;
  if (win == NULL || p->ren == NULL)
  {
    fprintf(stderr, "SDL: %s\n", SDL_GetError());
    return 1;
  }
  SDL_SetRenderVSync(p->ren, 1);
  SDL_HideCursor();   /* the game draws its own (Code.Ptr) */
  SDL_SetRenderLogicalPresentation(p->ren, SR_W, SR_H, SDL_LOGICAL_PRESENTATION_INTEGER_SCALE);
  SDL_StartTextInput(win);  /* the front end's typed names */
  p->tex = SDL_CreateTexture(p->ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, SR_W, SR_H);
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
  SDL_zero(h);
  h.opaque = p;
  h.dir = argv[1];
  h.pref_dir = p->pref_dir;
  h.league = argc == 4 ? atoi(argv[2]) : 0;
  h.track = argc == 4 ? atoi(argv[3]) : 0;
  h.shot_at = env != NULL ? atoi(env) : -1;
  h.draw = draw;
  h.delay = delay;
  h.ticks = ticks;
  h.event = event;
  h.controls = controls;
  h.bind = bind;
  h.bound = bound;
  h.lock = lock;
  h.unlock = unlock;
  bad = sr_run(g, &h);
  SDL_DestroyAudioStream(p->dev);
  SDL_Quit();
  sr_free(g);
  free(p);
  return bad;
}
