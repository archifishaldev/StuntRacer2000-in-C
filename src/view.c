/* Player view (Car_code &5B120): scene, dashboard, needles and radar.
 *
 * State in the Car_code literal pools:
 *   [&5ACBC] screen base, [&5ACE4] screen for this view, [&5AD78] bank,
 *   [&5AD7C] split mode (0 full screen, 1 top, 2 bottom), [&5AD80] dashboard
 *   code, [&5B11C] radar on, [&5BF58] car.
 */
#include "view.h"
#include "armlet.h"
#include "fixmath.h"
#include "mem.h"
#include "model.h"
#include "poly.h"

#define V_BASE 0x5ACBCu
#define V_SCREEN 0x5ACE4u
#define V_PTS 0x5ACE8u
#define V_BANK 0x5AD78u
#define V_SPLIT 0x5AD7Cu
#define V_DASH 0x5AD80u
#define V_RADAR 0x5B11Cu
#define V_R4 0x5BA40u
#define V_R5 0x5BA44u
#define V_DOT 0x5BA48u
#define V_WARN 0x5BA4Cu
#define V_SKY 0x5BA54u
#define V_CAR 0x5BF58u
#define R_ANGLES 0x5D2B4u
#define R_POS 0x5D16Cu
#define R_MATRIX 0x5D32Cu
#define CARS 0x5D808u
#define NCARS 0x5C9CCu
#define SIN 0x524E4u
#define COS 0x51F44u

static int32_t wrap(int32_t a)
{
	while (a < 0)
		a += 0x1680;
	while (a > 0x1680)
		a -= 0x1680;
	return a;
}

/* Store six words (three points) and draw them as a triangle. */
static void tri(int32_t x0, int32_t y0, int32_t x1, int32_t y1, int32_t x2, int32_t y2, int32_t colour)
{
	wr32(V_PTS, x0);
	wr32(V_PTS + 4, y0);
	wr32(V_PTS + 8, x1);
	wr32(V_PTS + 12, y1);
	wr32(V_PTS + 16, x2);
	wr32(V_PTS + 20, y2);
	model_poly(V_PTS, colour, 3);
}

static void line(int32_t x0, int32_t y0, int32_t x1, int32_t y1)
{
	wr32(V_PTS, x0);
	wr32(V_PTS + 4, y0);
	wr32(V_PTS + 8, x1);
	wr32(V_PTS + 12, y1);
	model_poly(V_PTS, 0, 2);
}

/* &5B208-&5B438 */
static void needles(uint32_t car, int32_t split)
{
	int32_t a;
	int32_t s;
	int32_t c;
	int32_t x;
	int32_t y;
	int32_t f;
	int32_t colour;

	/* &5B21C: speed. */
	a = (asr(rd32(car + 0x74), 5) & ~3) - 0x200;
	a = wrap(a);
	s = rd32(SIN + (uint32_t)a);
	c = rd32(COS + (uint32_t)a);
	s -= asr(s, 5);
	c -= asr(c, 5);
	if (split) {
		s -= asr(s, 3);
		c -= asr(c, 3);
		x = -0x85;
		y = 0x2C;
	} else {
		x = -0x80;
		y = 0x68;
	}
	tri(x - asr(s, 7), y - asr(c, 7), x + asr(c, 10), y - asr(s, 10), x - asr(c, 10), y + asr(s, 10), 0x12);

	/* &5B2B0: pitch. */
	a = 0x1680 - ((asr(rd32(car + 0x70), 4) & ~3) + 0x5A0);
	a = wrap(a);
	s = rd32(SIN + (uint32_t)a);
	c = rd32(COS + (uint32_t)a);
	s += asr(s, 1);
	c += asr(c, 1);
	x = split ? -1 : 0;
	y = split ? 0x80 : 0xA5;
	x += asr(s, 6);
	y += asr(c, 6);
	if (split) {
		s -= asr(s, 3);
		c -= asr(c, 3);
	}
	tri(x - asr(s, 10), y - asr(c, 10), x + asr(c, 12), y - asr(s, 12), x - asr(c, 12), y + asr(s, 12), 0xCC);

	/* &5B34C: the dial driven by +&EC. */
	a = (asr(rd32(car + 0xEC), 4) & ~3) - 0x1B8;
	a = wrap(a);
	s = rd32(SIN + (uint32_t)a);
	c = rd32(COS + (uint32_t)a);
	s -= asr(s, 1);
	c -= asr(c, 1);
	x = split ? 0x8A : 0x8B;
	y = split ? 0x2B : 0x5E;
	tri(x - asr(s, 7), y - asr(c, 7), x + asr(c, 10), y - asr(s, 10), x - asr(c, 10), y + asr(s, 10), 0x12);

	/* &5B3C8: damage bar. */
	f = rd32(car + 0x8C);
	if (f < 0)
		f = 0;
	x = split ? 0x4A : 0x73;
	y = split ? 0x32 : 0x7D;
	wr32(V_PTS, x);
	wr32(V_PTS + 4, y);
	wr32(V_PTS + 8, x);
	wr32(V_PTS + 12, y + 2);
	wr32(V_PTS + 16, x + 0x28 - asr(f, 7));
	wr32(V_PTS + 20, y + 2);
	wr32(V_PTS + 24, x + 0x28 - asr(f, 7));
	wr32(V_PTS + 28, y);
	colour = 0x44;
	if (f > 0x1000)
		colour = 0xCC;
	if (f > 0x1200)
		colour = 0x22;
	if (rd32(V_WARN) == 1)
		colour = 0x44;
	model_poly(V_PTS, colour, 4);
}

/* &5B884: radar, a dot for every other car. */
static void radar(int32_t split)
{
	uint32_t car;
	int32_t n;
	uint32_t list;
	int32_t x;
	int32_t y;
	uint32_t other;

	line(0x7F, split ? -0x11 : -0x50, 0x7F, split ? -0x35 : -0x75);
	line(0x6C, split ? -0x24 : -0x64, 0x94, split ? -0x24 : -0x64);
	car = (uint32_t)rd32(V_CAR);
	wr32(R_ANGLES, asr(rd32(car + 0x58), 10) & ~3);
	wr32(R_ANGLES + 4, 0);
	wr32(R_ANGLES + 8, 0);
	model_matrix_from(R_ANGLES, R_MATRIX);
	n = rd32(NCARS);
	list = CARS;
	do {
		car = (uint32_t)rd32(V_CAR);
		other = (uint32_t)rd32(list) - 0x64;
		list += 4;
		if (other == car)
			continue;
		wr32(R_POS + 12, asr(rd32(other + 0x64) - rd32(car + 0x64), 10));
		wr32(R_POS + 16, asr(rd32(other + 0x68) - rd32(car + 0x68), 10));
		wr32(R_POS + 20, 0);
		model_rotate(R_MATRIX, R_POS);
		x = asr(rd32(R_POS), 10);
		y = asr(rd32(R_POS + 4), 10);
		if (y < -0x20 || x < -0x20)
			continue;
		poly_plot(x + 0x7F, -y - (split ? 0x24 : 0x64), rd32(V_DOT));
	} while (--n >= 0);
}

void view_draw(uint32_t car, int32_t split, uint32_t dash, int32_t radar_on, int32_t r4, int32_t r5)
{
	int32_t bank;
	uint32_t screen;
	int32_t ext;
	int32_t h;
	int32_t gear;

	wr32(V_DASH, (int32_t)dash);
	wr32(V_RADAR, radar_on);
	wr32(V_R4, r4);
	wr32(V_R5, r5);
	wr32(V_SPLIT, split);
	wr32(V_CAR, (int32_t)car);
	if (split == 2) {
		wr32(V_SCREEN, rd32(V_SCREEN) + 0x5000);
	} else {
		bank = 1 - rd32(V_BANK);
		wr32(V_BANK, bank);
		wr32(V_SCREEN, rd32(V_BASE) + bank * 0xA000);
	}
	screen = (uint32_t)rd32(V_SCREEN);
	ext = rd32(car + 0x18);
	if (split == 0)
		h = ext == 0 ? 0xE6 : 0xFF;
	else
		h = ext == 0 ? 0x5D : 0x7F;
	model_scene(screen, rd32(car), rd32(car + 4), rd32(car + 8), rd32(car + 0xC), rd32(car + 0x10),
		    rd32(car + 0x14), rd32(V_SKY), 0x13F, h);
	poly_window(screen, 0x13F, split == 0 ? 0xFF : 0x7F);

	if (ext == 0) {
		gear = 3 - asr(rd32(car + 0x70), 12);
		if (gear > 5)
			gear = 5;
		if (gear < 1)
			gear = 1;
		/* The flags from the split test survive &C480. */
		armlet_call((uint32_t)rd32(V_DASH), split ? screen - 0x5000 : screen, (uint32_t)gear, 0);
		needles(car, split);
	}
	/* ponytail: engine and skid sounds (&5B454-&5B880) come with M4; they
	 * run only when [&5ACA4] is not 1.
	 */
	if (rd32(V_RADAR) == 1)
		radar(split);
}
