/* SDL2 platform: window, palette, keys and the 10 Hz frame clock.
 *
 * Usage: sr2000 DUMP
 * DUMP is a memory image of the game taken in the emulator during a race
 * (logical addresses from 0, at least &80000 bytes).
 * With SR_SHOT=n in the environment it writes frame n to shot.ppm and stops.
 */
#include <stdio.h>
#include <stdlib.h>
#include <SDL.h>

#include "car.h"
#include "mem.h"
#include "race.h"

#define W 320
#define H 256
#define SCALE 3
#define FRAME_MS 100		/* the race loop waits for 5 vsyncs at 50 Hz */
#define SCREEN_BASE 0x5ACBCu
#define BANK 0x5AD78u
#define CARS 0x6ECF0u
#define P1 0x6FB0Cu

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
};

/* ponytail: fixed keys for the player's control bits (car +&54); the original
 * reads a redefinable table in the input driver (&7555C). Remapping is M5.
 */
static const struct {
	SDL_Scancode sc;
	int32_t bit;
} drive[] = {
	{ SDL_SCANCODE_Z, 1 }, { SDL_SCANCODE_X, 2 }, { SDL_SCANCODE_APOSTROPHE, 4 },
	{ SDL_SCANCODE_SLASH, 8 }, { SDL_SCANCODE_RETURN, 0x10 }, { SDL_SCANCODE_SPACE, 0x20 },
};

static int load(const char *path)
{
	FILE *f;
	size_t n;

	f = fopen(path, "rb");
	if (f == NULL)
		return -1;
	n = fread(arc_mem, 1, ARC_MEM_SIZE, f);
	fclose(f);
	return n == ARC_MEM_SIZE ? 0 : -1;
}

static void read_keys(void)
{
	const uint8_t *ks;
	size_t i;
	int32_t bits;
	uint32_t car;

	ks = SDL_GetKeyboardState(NULL);
	for (i = 0; i < sizeof keymap / sizeof keymap[0]; i++)
		key_state[keymap[i].key] = ks[keymap[i].sc];
	bits = 0;
	for (i = 0; i < sizeof drive / sizeof drive[0]; i++)
		if (ks[drive[i].sc])
			bits |= drive[i].bit;
	car = (uint32_t)rd32(CARS + 4 * (uint32_t)rd32(P1));
	wr32(car + 0x54, bits);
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

static void present(SDL_Renderer *r, SDL_Texture *t, const uint32_t *pal, int save)
{
	uint32_t *px;
	int pitch;
	const uint8_t *src;
	int i;

	src = screen_at((uint32_t)rd32(SCREEN_BASE) + (uint32_t)rd32(BANK) * 0xA000);
	SDL_LockTexture(t, NULL, (void **)&px, &pitch);
	for (i = 0; i < W * H / 2; i++) {
		px[2 * i] = pal[src[i] & 15];
		px[2 * i + 1] = pal[src[i] >> 4];
	}
	if (save)
		shot(px);
	SDL_UnlockTexture(t);
	SDL_RenderCopy(r, t, NULL, NULL);
	SDL_RenderPresent(r);
}

int main(int argc, char **argv)
{
	uint32_t pal[16];
	int i;
	SDL_Window *win;
	SDL_Renderer *ren;
	SDL_Texture *tex;
	int quit;
	uint32_t next;
	SDL_Event ev;
	const char *env;
	int shot_at;
	int frame;
	uint32_t now;

	if (argc != 2 || load(argv[1]) != 0) {
		fprintf(stderr, "usage: %s DUMP (a race memory image of at least 512 KB)\n", argv[0]);
		return 1;
	}
	for (i = 0; i < 16; i++)
		pal[i] = 0xFF000000u | (vidc[i] & 15u) * 0x110000u | (vidc[i] >> 4 & 15u) * 0x1100u |
			 (vidc[i] >> 8 & 15u) * 0x11u;
	if (SDL_Init(SDL_INIT_VIDEO) != 0) {
		fprintf(stderr, "SDL_Init: %s\n", SDL_GetError());
		return 1;
	}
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
	env = getenv("SR_SHOT");
	shot_at = env != NULL ? atoi(env) : -1;
	frame = 0;
	quit = 0;
	next = SDL_GetTicks();
	while (!quit) {
		while (SDL_PollEvent(&ev))
			if (ev.type == SDL_QUIT || (ev.type == SDL_KEYDOWN && ev.key.keysym.sym == SDLK_ESCAPE))
				quit = 1;
		read_keys();
		race_frame();
		present(ren, tex, pal, frame == shot_at);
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
