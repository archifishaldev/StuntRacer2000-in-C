/* SDL2 platform: window, palette, keys, sound and the 10 Hz frame clock.
 *
 * Usage: sr2000 GAMEDIR [LEAGUE TRACK]
 * GAMEDIR holds the original game's Code and Tracks-S1 directories. Without
 * LEAGUE TRACK it starts at the front end, the driver and the controls kept
 * in the SDL preference directory; with them, a practice on that track of
 * series 1 and nothing else.
 * With SR_SHOT=n in the environment it writes frame n to shot.ppm and stops.
 */
#include <stdio.h>
#include <stdlib.h>
#include <SDL.h>

#include "car.h"
#include "front.h"
#include "game.h"
#include "load.h"
#include "mem.h"
#include "music.h"
#include "race.h"
#include "sound.h"

#define W 320
#define H 256
#define SCALE 3
#define FRAME_MS 100		/* the race loop waits for 5 vsyncs at 50 Hz */
#define SCREEN_BASE 0x5ACBCu
#define BANK 0x5AD78u

/* The race palette as VIDC1 words (&BGR, 4 bits a gun), from the kernel's
 * copy at &1388 in an emulator dump.
 */
static const uint16_t vidc[16] = {
	0x008, 0x00A, 0x00F, 0x050, 0x0A0, 0x0F0, 0x500, 0xA00,
	0xF44, 0x000, 0x555, 0x666, 0x0FF, 0xF83, 0x181, 0xFFF
};

/* SDL scancode to RISC OS internal key number, for the keys the car code reads. */
static const struct {
	SDL_Scancode sc;
	uint8_t key;
} keymap[] = {
	{ SDL_SCANCODE_F1, 0x71 }, { SDL_SCANCODE_F2, 0x72 }, { SDL_SCANCODE_F3, 0x73 },
	{ SDL_SCANCODE_F4, 0x14 }, { SDL_SCANCODE_LEFT, 0x19 }, { SDL_SCANCODE_RIGHT, 0x79 },
	{ SDL_SCANCODE_UP, 0x39 }, { SDL_SCANCODE_DOWN, 0x29 }, { SDL_SCANCODE_LCTRL, 0x01 },
	{ SDL_SCANCODE_P, 0x37 }, { SDL_SCANCODE_ESCAPE, 0x70 },
	/* the split screen: player 1's camera on I J K L, player 2's on F9-F12 */
	{ SDL_SCANCODE_I, 0x25 }, { SDL_SCANCODE_J, 0x45 }, { SDL_SCANCODE_K, 0x46 },
	{ SDL_SCANCODE_L, 0x56 }, { SDL_SCANCODE_F9, 0x77 }, { SDL_SCANCODE_F10, 0x1E },
	{ SDL_SCANCODE_F11, 0x1C }, { SDL_SCANCODE_F12, 0x1D },
};

/* The players' controls (front_bit): keys and game controller buttons,
 * redefinable from the front end and kept in keys.txt. The original reads a
 * redefinable table in its input driver (&7555C). Player 2 has the second
 * game controller.
 */
static int bind_key[BINDINGS] = {
	SDL_SCANCODE_Z, SDL_SCANCODE_X, SDL_SCANCODE_APOSTROPHE,
	SDL_SCANCODE_SLASH, SDL_SCANCODE_RETURN, SDL_SCANCODE_SPACE,
	SDL_SCANCODE_N, SDL_SCANCODE_M, SDL_SCANCODE_A,
	SDL_SCANCODE_Q, SDL_SCANCODE_TAB, SDL_SCANCODE_LSHIFT,
};
static int bind_pad[BINDINGS] = {
	SDL_CONTROLLER_BUTTON_DPAD_LEFT, SDL_CONTROLLER_BUTTON_DPAD_RIGHT, SDL_CONTROLLER_BUTTON_A,
	SDL_CONTROLLER_BUTTON_B, SDL_CONTROLLER_BUTTON_X, SDL_CONTROLLER_BUTTON_Y,
	SDL_CONTROLLER_BUTTON_DPAD_LEFT, SDL_CONTROLLER_BUTTON_DPAD_RIGHT, SDL_CONTROLLER_BUTTON_A,
	SDL_CONTROLLER_BUTTON_B, SDL_CONTROLLER_BUTTON_X, SDL_CONTROLLER_BUTTON_Y,
};
static SDL_GameController *pad[2];

#define STICK 12000		/* the left stick steers past this */

static void read_keys(void)
{
	const uint8_t *ks;
	size_t i;
	int p;
	int32_t bits;
	int b;
	SDL_GameController *c;
	int x;

	ks = SDL_GetKeyboardState(NULL);
	for (i = 0; i < sizeof keymap / sizeof keymap[0]; i++)
		key_state[keymap[i].key] = ks[keymap[i].sc];
	for (p = 0; p < 2; p++) {
		bits = 0;
		c = pad[p];
		for (i = 0; i < CONTROLS; i++) {
			b = p * CONTROLS + (int)i;
			if (ks[bind_key[b]] || (c != NULL && SDL_GameControllerGetButton(c, bind_pad[b])))
				bits |= front_bit[i];
		}
		if (c != NULL) {
			x = SDL_GameControllerGetAxis(c, SDL_CONTROLLER_AXIS_LEFTX);
			bits |= x < -STICK ? 1 : x > STICK ? 2 : 0;
		}
		race_input[p] = bits;
	}
}

static void save_keys(const char *path)
{
	FILE *f;
	int i;

	f = fopen(path, "w");
	if (f == NULL)
		return;
	for (i = 0; i < BINDINGS; i++)
		fprintf(f, "%d %d\n", bind_key[i], bind_pad[i]);
	fclose(f);
}

static void load_keys(const char *path)
{
	FILE *f;
	int i;
	int k;
	int b;

	f = fopen(path, "r");
	if (f == NULL)
		return;
	for (i = 0; i < BINDINGS && fscanf(f, "%d %d", &k, &b) == 2; i++)
		if (k > 0 && k < SDL_NUM_SCANCODES && b >= 0 && b < SDL_CONTROLLER_BUTTON_MAX) {
			bind_key[i] = k;
			bind_pad[i] = b;
		}
	fclose(f);
}

static void shot(const uint32_t *px)
{
	FILE *f;
	int i;

	f = fopen("shot.ppm", "wb");
	if (f == NULL)
		return;
	fprintf(f, "P6 %d %d 255\n", W, H);
	for (i = 0; i < W * H; i++) {
		putc(px[i] >> 16 & 0xFF, f);
		putc(px[i] >> 8 & 0xFF, f);
		putc(px[i] & 0xFF, f);
	}
	fclose(f);
}

/* Show the race screen, or the front end's picture `menu`. */
static void present(SDL_Renderer *r, SDL_Texture *t, const uint32_t *pal, int save, const uint8_t *menu)
{
	uint32_t *px;
	int pitch;
	const uint8_t *src;
	int i;

	src = screen_at((uint32_t)rd32(SCREEN_BASE) + (uint32_t)rd32(BANK) * 0xA000);
	SDL_LockTexture(t, NULL, (void **)&px, &pitch);
	for (i = 0; i < W * H / 2; i++) {
		px[2 * i] = pal[menu != NULL ? menu[2 * i] : src[i] & 15];
		px[2 * i + 1] = pal[menu != NULL ? menu[2 * i + 1] : src[i] >> 4];
	}
	if (save)
		shot(px);
	SDL_UnlockTexture(t);
	SDL_RenderCopy(r, t, NULL, NULL);
	SDL_RenderPresent(r);
}

static void audio(void *user, Uint8 *stream, int len)
{
	(void)user;
	snd_mix((int16_t *)(void *)stream, len / 4);
}

/* The front end's key for an event, or 0. */
static int menu_key(const SDL_Event *ev)
{
	if (ev->type == SDL_TEXTINPUT)
		return (unsigned char)ev->text.text[0] < 127 ? ev->text.text[0] : 0;
	if (ev->type == SDL_CONTROLLERBUTTONDOWN)
		switch (ev->cbutton.button) {
		case SDL_CONTROLLER_BUTTON_DPAD_UP: return KEY_UP;
		case SDL_CONTROLLER_BUTTON_DPAD_DOWN: return KEY_DOWN;
		case SDL_CONTROLLER_BUTTON_DPAD_LEFT: return KEY_LEFT;
		case SDL_CONTROLLER_BUTTON_DPAD_RIGHT: return KEY_RIGHT;
		case SDL_CONTROLLER_BUTTON_A: return KEY_OK;
		case SDL_CONTROLLER_BUTTON_B: return KEY_BACK;
		default: return 0;
		}
	if (ev->type != SDL_KEYDOWN)
		return 0;
	switch (ev->key.keysym.scancode) {
	case SDL_SCANCODE_UP: return KEY_UP;
	case SDL_SCANCODE_DOWN: return KEY_DOWN;
	case SDL_SCANCODE_LEFT: return KEY_LEFT;
	case SDL_SCANCODE_RIGHT: return KEY_RIGHT;
	case SDL_SCANCODE_RETURN: case SDL_SCANCODE_KP_ENTER: return KEY_OK;
	case SDL_SCANCODE_ESCAPE: return KEY_BACK;
	case SDL_SCANCODE_BACKSPACE: return KEY_DELETE;
	default: return 0;
	}
}

/* Redefine control f->bind from a key or button event; 1 when done. */
static int bind(struct front *f, const SDL_Event *ev)
{
	if (ev->type == SDL_KEYDOWN && ev->key.keysym.scancode != SDL_SCANCODE_ESCAPE)
		bind_key[f->bind] = ev->key.keysym.scancode;
	else if (ev->type == SDL_CONTROLLERBUTTONDOWN)
		bind_pad[f->bind] = ev->cbutton.button;
	else if (ev->type != SDL_KEYDOWN)
		return 0;
	f->bind = -1;
	return 1;
}

static int playing = -1;	/* the tune playing, or -1 */

/* Play tune (-1: stop), from the top unless it already plays: runimage's
 * PROCJ attaches ExtensionMod to channels 1-4 and loads the tune.
 */
static void play(SDL_AudioDeviceID dev, const char *dir, int tune)
{
	int32_t ch;

	SDL_LockAudioDevice(dev);
	if (tune < 0)
		music_stop();
	else if (tune != playing || !music_playing()) {
		for (ch = 1; ch <= 4; ch++)
			snd_attach(ch, "ExtensionMod");
		if (music_load(dir, tune) != 0)
			tune = -1;
	}
	SDL_UnlockAudioDevice(dev);
	playing = tune;
}

/* Load the track and the session's settings, then start it. */
static int session(SDL_AudioDeviceID dev, const char *dir, struct front *f, const struct driver *two)
{
	int league;
	int track;
	int32_t base;
	int ok;

	league = f->killer ? 9 : f->d.league;
	track = f->killer ? 6 + f->killer : f->d.track;
	if (load_race(dir, 1, league, track) != 0)
		return 0;
	if (f->two)
		game_setup2(&f->d, two, f->kind, league, track, f->others, f->lives);
	else
		game_setup(&f->d, f->kind, f->d.league, f->d.track, f->others);
	/* runimage 10510: with music while driving the car sounds move to
	 * channels 5-8 (Ok% = 4)
	 */
	base = f->drive_music ? 4 : 0;
	wr32(0x70D8C, base);
	wr32(0x5ACDC, base);
	SDL_LockAudioDevice(dev);
	snd_attach(base + 1, "Engine");
	snd_attach(base + 3, "Engine");
	snd_attach(base + 2, "WHEELMD");
	snd_attach(base + 4, "Start");
	snd_stereo(base + 3, 90);
	snd_stereo(base + 1, -90);
	ok = race_start();
	SDL_UnlockAudioDevice(dev);
	return ok;
}

int main(int argc, char **argv)
{
	uint32_t pal[16];
	int i;
	SDL_Window *win;
	SDL_Renderer *ren;
	SDL_Texture *tex;
	char *pref;
	char driver_path[1024];
	char keys_path[1024];
	static struct front f;
	static uint8_t menu[W * H];
	static struct driver two;
	char names[BINDINGS][48];
	const char *bound[BINDINGS];
	int racing;
	int quit;
	uint32_t next;
	SDL_Event ev;
	const char *env;
	int shot_at;
	int frame;
	int k;
	int act;
	int league;
	int track;
	uint32_t now;
	SDL_AudioSpec want;
	SDL_AudioDeviceID dev;

	if (argc != 2 && argc != 4) {
		fprintf(stderr, "usage: %s GAMEDIR [LEAGUE TRACK]\n", argv[0]);
		return 1;
	}
	for (i = 0; i < 16; i++)
		pal[i] = 0xFF000000u | (vidc[i] & 15u) * 0x110000u | (vidc[i] >> 4 & 15u) * 0x1100u |
			 (vidc[i] >> 8 & 15u) * 0x11u;
	if (snd_load(argv[1]) != 0 || load_names(argv[1], game_names, LOAD_NAMES) != 0 ||
	    load_race(argv[1], 1, 1, 1) != 0)
		return 1;
	front_font();
	if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_GAMECONTROLLER) != 0) {
		fprintf(stderr, "SDL_Init: %s\n", SDL_GetError());
		return 1;
	}
	pref = SDL_GetPrefPath("sr2000", "StuntRacer2000");
	snprintf(driver_path, sizeof driver_path, "%sdriver.txt", pref != NULL ? pref : "");
	snprintf(keys_path, sizeof keys_path, "%skeys.txt", pref != NULL ? pref : "");
	SDL_free(pref);
	load_keys(keys_path);
	game_new(&two, "Player 2");	/* ponytail: player 2 drives a new car; a second driver file if wanted */
	front_init(&f, game_load(&f.d, driver_path) == 0);
	win = SDL_CreateWindow("Stunt Racer 2000", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, W * SCALE,
			       H * SCALE, SDL_WINDOW_RESIZABLE);
	ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_PRESENTVSYNC);
	if (win == NULL || ren == NULL) {
		fprintf(stderr, "SDL: %s\n", SDL_GetError());
		return 1;
	}
	SDL_RenderSetLogicalSize(ren, W, H);
	SDL_RenderSetIntegerScale(ren, SDL_TRUE);
	tex = SDL_CreateTexture(ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, W, H);
	SDL_zero(want);
	want.freq = SND_RATE;
	want.format = AUDIO_S16SYS;
	want.channels = 2;
	want.samples = 512;
	want.callback = audio;
	dev = SDL_OpenAudioDevice(NULL, 0, &want, NULL, 0);	/* SDL resamples */
	if (dev == 0)
		fprintf(stderr, "SDL audio: %s\n", SDL_GetError());
	SDL_PauseAudioDevice(dev, 0);
	if (argc == 2 && f.menu_music)
		play(dev, argv[1], f.tune);
	env = getenv("SR_SHOT");
	shot_at = env != NULL ? atoi(env) : -1;
	/* LEAGUE TRACK: a practice there, without the front end */
	racing = 0;
	if (argc == 4) {
		league = atoi(argv[2]);
		track = atoi(argv[3]);
		if (load_race(argv[1], 1, league, track) != 0 || !race_start())
			return 1;
		racing = 1;
	}
	frame = 0;
	quit = 0;
	next = SDL_GetTicks();
	while (!quit) {
		while (SDL_PollEvent(&ev)) {
			if (ev.type == SDL_QUIT)
				quit = 1;
			if (ev.type == SDL_CONTROLLERDEVICEADDED)
				for (i = 0; i < 2; i++)
					if (pad[i] == NULL) {
						pad[i] = SDL_GameControllerOpen(ev.cdevice.which);
						break;
					}
			if (racing)
				continue;
			if (f.bind >= 0) {
				if (bind(&f, &ev))
					save_keys(keys_path);
				continue;
			}
			k = menu_key(&ev);
			act = k != 0 ? front_key(&f, k) : FRONT_MENU;
			if (act == FRONT_QUIT)
				quit = 1;
			else if (act == FRONT_SAVE)
				game_save(&f.d, driver_path);
			else if (act == FRONT_MUSIC)
				play(dev, argv[1], f.menu_music ? f.tune : -1);
			else if (act == FRONT_RACE) {
				play(dev, argv[1], f.drive_music ? f.tune : -1);	/* FNZ */
				if (session(dev, argv[1], &f, &two)) {
					racing = 1;
					break;
				}
				play(dev, argv[1], f.menu_music ? f.tune : -1);
			}
		}
		if (racing) {
			read_keys();
			SDL_LockAudioDevice(dev);
			k = race_loop();
			SDL_UnlockAudioDevice(dev);
			present(ren, tex, pal, frame == shot_at, NULL);
			if (!k) {
				racing = 0;
				if (argc == 4)
					quit = 1;
				if (f.two)
					game_finish2(&f.d, &two, &f.r);
				else
					game_finish(&f.d, f.kind, f.d.league, f.d.track, &f.r);
				front_results(&f);
				game_save(&f.d, driver_path);
				play(dev, argv[1], f.menu_music ? f.tune : -1);	/* PROCp */
			}
		} else {
			for (i = 0; i < BINDINGS; i++) {
				snprintf(names[i], sizeof names[i], "%s / %s", SDL_GetScancodeName(bind_key[i]),
					 SDL_GameControllerGetStringForButton(bind_pad[i]));
				bound[i] = names[i];
			}
			front_draw(&f, menu, bound);
			present(ren, tex, pal, frame == shot_at, menu);
		}
		if (frame++ == shot_at)
			quit = 1;
		next += FRAME_MS;
		now = SDL_GetTicks();
		if ((int32_t)(next - now) > 0)
			SDL_Delay(next - now);
		else
			next = now;
	}
	SDL_Quit();
	return 0;
}
