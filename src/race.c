/* Race frame (Control &6F77C-&6F8CC), one-player path. */
#include "race.h"
#include <stddef.h>
#include "car.h"
#include "fixmath.h"
#include "hud.h"
#include "mem.h"
#include "model.h"
#include "view.h"
#include "world.h"

#define R_SLOT 0x6F728u
#define R_RADAR 0x6F734u
#define R_R4 0x6F740u
#define R_R5 0x6F744u
#define R_FROZEN 0x75054u
#define R_ACTIVE 0x75024u
#define R_P1 0x6FB0Cu
#define R_P2 0x6FB10u
#define R_VIEW 0x6FC14u
#define R_DIST1 0x708B8u
#define R_DIST2 0x708BCu
#define R_CARS 0x6ECF0u
#define R_DASH 0x6FC44u
#define C_COLLIDED 0x5ACACu

static uint32_t car_at(int32_t slot)
{
	return (uint32_t)rd32(R_CARS + 4 * (uint32_t)slot);
}

/* &6F904/&6F934: a human player's distance, counted in place of the update. */
static void count(int32_t slot, uint32_t total)
{
	if (rd32(R_FROZEN) != 1)
		wr32(total, rd32(total) + rd32(car_at(slot) + 0x74));
}

static void human(int32_t slot, int32_t view)
{
	if (slot != 0xFF)
		car_update(car_at(slot), slot == view ? 0 : 1, 0);
}

/* &24868: forget the objects inserted last frame and empty the depth-sort list. */
static void world_restart(void)
{
	wr32(0x24394, rd32(0x24398));
	wr32(0x2439C, rd32(0x243A0));
	wr32(0x249AC, rd32(0x249B0));
	model_sort_reset();
}

void race_frame(void)
{
	int32_t slot;
	int32_t view;

	world_restart();
	wr32(C_COLLIDED, 0);
	for (slot = 5; slot >= 0; slot--) {
		wr32(R_SLOT, slot);
		if (slot == rd32(R_P1)) {
			count(slot, R_DIST1);
			continue;
		}
		if (slot == rd32(R_P2)) {
			count(slot, R_DIST2);
			continue;
		}
		if (rd32(R_ACTIVE + 4 * (uint32_t)slot) == 0)
			continue;
		car_update(car_at(slot), slot == rd32(R_VIEW) ? 0 : 1, 0);
	}
	/* ponytail: replay (view 6, &6F9E8) and split screen ([&7BDD8] = 1,
	 * &6F964) paths come with M6.
	 */
	view = rd32(R_VIEW);
	human(rd32(R_P1), view);
	human(rd32(R_P2), view);
	car_collide();
	/* The 10 Hz limiter and the wait for the flip (&6F870-&6F8A8) are the
	 * platform's job.
	 */
	view_draw(car_at(view), 0, (uint32_t)rd32(R_DASH), rd32(R_RADAR), rd32(R_R4), rd32(R_R5));
}

int32_t race_input[2];

#define R_PLAYERS 0x701A4u	/* 1 or 2 human players */
#define R_FRAMES 0x75058u	/* frames since the start */
#define R_BITS 0x75074u		/* control bits for each car this frame */
#define R_LIVE 0x75040u		/* 0 while a replay plays */
#define R_STATE 0x6FC8Cu
#define R_LAPS 0x6FC30u		/* laps done, per player */
#define R_LAP_TIME 0x70418u	/* frames in the current lap, per player */
#define R_BEST 0x71094u		/* best lap in frames, per player */
#define R_GATES 0x71084u	/* 8 bytes per player: &FF for each checkpoint passed */

/* RISC OS INKEY with a negative number: is internal key `key` down? */
static int inkey(int key)
{
	return key_state[key] != 0;
}

/* Edge-triggered toggle of the pause flag [&75054] on `key`, with the key's
 * last state in [&751F0]. Returns the flag.
 */
static int32_t toggle(int key)
{
	int32_t old;
	int32_t paused;

	paused = rd32(R_FROZEN);
	if (!inkey(key)) {
		wr32(0x751F0, 0);
		return paused;
	}
	old = rd32(0x751F0);
	wr32(0x751F0, 0xFF);
	if (old == 0) {
		paused = 1 - paused;
		wr32(R_FROZEN, paused);
	}
	return paused;
}

/* &75200: the keys read once a frame. Escape on its own asks to quit
 * ([&7504C] = &FE). In a race P pauses; in a replay the keys pick a camera
 * into [&75050] and the pause has its own controls.
 */
static void race_keys(void)
{
	static const struct {
		uint8_t key;
		uint8_t cam;
	} cams[] = { { 0x30, 0 }, { 0x31, 1 }, { 0x11, 2 }, { 0x12, 3 }, { 0x13, 4 }, { 0x34, 5 }, { 0x24, 6 } };
	int k;
	size_t i;
	int32_t shift;

	wr32(0x75050, 0xFF);
	if (inkey(0x70)) {
		for (k = 1; k < 0x7F; k++)
			if (k != 0x70 && inkey(k))
				break;
		if (k == 0x7F)
			wr32(0x7504C, 0xFE);
	}
	if (rd32(R_LIVE) != 0) {
		toggle(0x37);
		return;
	}
	for (i = 0; i < sizeof cams / sizeof cams[0]; i++)
		if (inkey(cams[i].key))
			wr32(0x75050, cams[i].cam);
	if (toggle(0x62) != 1)
		return;
	shift = inkey(0) ? 2 : 0;
	if (inkey(5))
		wr32(0x75050, 0xB + shift);
	if (inkey(8))
		wr32(0x75050, 0xC + shift);
}

/* &753F0: this frame's control bits for every car into &75074. The computer
 * cars play back streams of (bits, frames) byte pairs from [&750C0 + slot*4];
 * [&750A8 + slot*4] is the frame of the last step. The players' bits come
 * from the input driver (&7555C); here the platform supplies them in
 * race_input.
 */
static void race_inputs(int32_t play)
{
	int32_t now;
	int32_t ip;
	uint32_t p;
	int32_t bits;
	int32_t wait;

	wr32(0x753EC, play);
	now = rd32(R_FRAMES);
	/* ponytail: the input driver's key tables, joystick, mouse and replay
	 * recording (&7555C) are the platform's; remapping comes with M5.
	 */
	if (rd32(R_LIVE) != 0) {
		if (rd32(0x7BDD8) == 0 && rd32(0x7503C) != 1)
			wr32(0x753E8, race_input[1]);
		wr32(0x753E4, race_input[0]);
		if (rd32(0x7BDD8) != 0)
			wr32(0x753E8, race_input[1]);
	}
	if (rd32(0x753EC) == 1) {
		for (ip = 5; ip >= 0; ip--) {
			p = (uint32_t)rd32(0x750C0u + (uint32_t)ip * 4);
			if (rd32(R_ACTIVE + (uint32_t)ip * 4) != 1)
				continue;
			bits = rd8(p);
			wait = rd8(p + 1);
			if (bits != 0xFF && (wait == 0 || rd32(0x750A8u + (uint32_t)ip * 4) + wait <= now)) {
				wr32(0x750A8u + (uint32_t)ip * 4, now);
				p += 2;
				wr32(0x750C0u + (uint32_t)ip * 4, (int32_t)p);
				bits = rd8(p);
			}
			wr32(R_BITS + (uint32_t)ip * 4, bits == 0xFF ? 0 : bits);
		}
	}
	if (rd32(R_LIVE) != 0 && rd32(0x7503C) != 0) {
		wr32(R_BITS + (uint32_t)rd32(0x75068) * 4, rd32(0x753E4));
		if (rd32(0x7503C) != 1)
			wr32(R_BITS + (uint32_t)rd32(0x7506C) * 4, rd32(0x753E8));
	}
}

/* &6F618: add a tenth of a second to the lap time digits at `t`
 * (bytes m m : s s : t, as digit values).
 */
static void time_tick(uint32_t t)
{
	static const struct {
		uint8_t at;
		uint8_t base;
	} d[] = { { 6, 10 }, { 4, 10 }, { 3, 6 }, { 1, 10 }, { 0, 6 } };
	size_t i;
	int v;

	for (i = 0; i < sizeof d / sizeof d[0]; i++) {
		v = rd8(t + d[i].at) + 1;
		if (v < d[i].base) {
			wr8(t + d[i].at, (uint8_t)v);
			return;
		}
		wr8(t + d[i].at, 0);
	}
}

/* &6EFC4: zero the lap time digits of player `which` (1 or 2, 0 for both). */
static void time_clear(int32_t which)
{
	static const uint8_t at[] = { 0, 1, 3, 4, 6 };
	size_t i;

	for (i = 0; i < sizeof at; i++) {
		if (which == 1 || which == 0)
			wr8(0x6F00Cu + at[i], 0);
		if (which == 2 || which == 0)
			wr8(0x6F014u + at[i], 0);
	}
}

/* &70FA4: race position of player p, once each time the car reaches a
 * checkpoint or the line. Progress is 6 per lap plus one per checkpoint.
 */
static void position(int32_t p)
{
	int32_t slot;
	uint32_t car;
	int32_t prog;
	int i;
	int32_t rank;

	if (rd32(0x70BE8) == 0)
		return;
	slot = rd32(R_P1 + (uint32_t)p * 4);
	car = car_at(slot);
	if (rd32(car + 0x11C) == 1)
		return;
	wr32(car + 0x11C, 1);
	prog = rd32(R_LAPS + (uint32_t)p * 4) * 6;
	for (i = 0; i < 5; i++)
		prog += rd8(R_GATES + (uint32_t)p * 8 + (uint32_t)i) >> 7;
	prog += 1;
	wr32(car + 0x120, prog);
	rank = 1;
	for (i = 5; i >= 0; i--)
		if (i != slot && rd32(car_at(i) + 0x120) >= prog)
			rank++;
	wr32(car + 0x118, rank);
}

/* &70F0C: the lap is done. Keep the best lap and its time digits, then start
 * the next lap.
 */
static void lap_done(int32_t p, int32_t more)
{
	int32_t t;
	int32_t best;
	uint32_t src;
	uint32_t dst;
	int i;

	t = rd32(R_LAP_TIME + (uint32_t)p * 4);
	best = rd32(R_BEST + (uint32_t)p * 4);
	if (t <= best || best == 0) {
		wr32(R_BEST + (uint32_t)p * 4, t);
		src = (uint32_t)rd32(0x6FC20u + (uint32_t)p * 4);
		dst = (uint32_t)rd32(0x6FC18u + (uint32_t)p * 4) + 1;
		for (i = 7; i >= 0; i--)
			wr8(dst + (uint32_t)i, rd8(src + (uint32_t)i));
	}
	wr32(R_LAP_TIME + (uint32_t)p * 4, 0);
	wr8(0x70B48u + (uint32_t)p * 4 + 1, 0);
	time_clear(p + 1);
	wr32(0x703F4u + (uint32_t)p * 4, 0x96);
	if (more)
		position(p);
}

/* &70D5C: player p's car is on the line. A lap counts once all five
 * checkpoints are passed.
 */
static void line(int32_t p)
{
	uint32_t g;
	int i;
	int32_t laps;
	int32_t total;
	uint32_t car;
	int32_t r4;

	wr32(0x70F6C, 0);
	g = R_GATES + (uint32_t)p * 8;
	for (i = 4; i >= 0; i--)
		if (rd8(g + (uint32_t)i) != 0xFF) {
			position(p);
			return;
		}
	wr32(g, 0);
	wr32(g + 4, 0);
	/* ponytail: the lap sound (SWIs &4018A, &40189) comes with M4. */
	laps = rd32(R_LAPS + (uint32_t)p * 4) + 1;
	wr32(R_LAPS + (uint32_t)p * 4, laps);
	total = rd32(0x70260);
	if (laps < total) {
		wr32(0x70F6C, 1);
		wr8(0x70B68u + (uint32_t)p * 4 + 1, (uint8_t)(total - laps));
		wr32(0x70404u + (uint32_t)p * 4, 0x28);
		lap_done(p, rd32(0x70F6C) == 1);
		return;
	}
	if (laps == total) {
		car = car_at(rd32(R_P1 + (uint32_t)p * 4));
		wr32(car + 0x18, 2);
		r4 = rd32(R_PLAYERS);
		if (r4 == 2) {
			/* &70E1C: the register keeps whatever was loaded last */
			r4 = rd32(car_at(rd32(R_P1 + (uint32_t)(1 - p) * 4)) + 0xFC);
			if (r4 != 0) {
				r4 = 0x701AC;
				wr32(0x701AC, 0x2D);
			}
		}
		if (rd32(R_R4 + (uint32_t)p * 4) == 0) {
			wr32(R_R4 + (uint32_t)p * 4, r4);
			/* ponytail: the finish sound comes with M4. */
			wr32(0x6FC38u + (uint32_t)p * 4, rd32(R_FRAMES));
			wr32(0x703E8, rd32(0x703E8) + 1);
			if (rd32(0x703E8) >= rd32(R_PLAYERS))
				wr32(0x701AC, 0x41);
		}
	}
	wr8(0x70B68u + (uint32_t)p * 4, 0x11);
	wr8(0x70B68u + (uint32_t)p * 4 + 1, 0x11);
	wr32(0x70404u + (uint32_t)p * 4, 0x32);
	lap_done(p, rd32(0x70F6C) == 1);
}

/* &70C60: player p's car (at x, y) is on a line or checkpoint tile (type -3
 * or -4). The five checkpoints are fine grid cells listed at &5A88C; the car
 * passes one when it is in that cell or one of the eight around it.
 */
static void gates(int32_t p, int32_t type, int32_t x, int32_t y)
{
	uint32_t hdr;
	uint32_t u;
	uint32_t v;
	int32_t w;
	int32_t c;
	int32_t cell;
	int i;
	int dx;
	int dy;
	uint32_t g;
	uint32_t b;

	if (type == -3) {
		line(p);
		return;
	}
	hdr = (uint32_t)rd32(0x70C54);
	u = (uint32_t)(asr(x, 10) - rd32(hdr - 0xC)) >> 13;
	v = (uint32_t)(asr(y, 10) - rd32(hdr - 8)) >> 13;
	w = rd32(hdr - 0x14);
	c = (int32_t)((uint32_t)w * v + u);
	for (i = 4; i >= 0; i--) {
		cell = rd32(0x5A88Cu + (uint32_t)i * 4);
		for (dy = -1; dy <= 1; dy++)
			for (dx = -1; dx <= 1; dx++)
				if (cell == c + dy * w + dx)
					goto hit;
	}
	return;
hit:
	g = R_GATES + (uint32_t)p * 8;
	if (rd8(g + (uint32_t)i) == 0xFF)
		return;
	wr8(g + (uint32_t)i, 0xFF);
	b = 0x70B48u + (uint32_t)p * 4;
	wr8(b, 0x14);
	wr8(b + 1, (uint8_t)(rd8(b + 1) + 1));
	wr32(0x70420u + (uint32_t)p * 4, rd8(b + 1));
	wr32(0x703FCu + (uint32_t)p * 4, 0x1E);
	position(p);
}

/* &6F350: a car on a reset tile (types -&12 to -&1C) goes back to the start
 * point for that tile from the table at [&6FC6C].
 */
static void reset_tile(int32_t p)
{
	uint32_t car;
	int32_t n;
	uint32_t src;

	car = car_at(rd32(R_P1 + (uint32_t)p * 4));
	n = -rd32(car + 0xA0) - 0x12;
	if (n < 0 || n > 10)
		return;
	wr32(0x708E0u + (uint32_t)p * 4, n);
	src = (uint32_t)rd32(0x6FC6C) + (uint32_t)n * 12;
	wr32(car + 0x64, rd32(src));
	wr32(car + 0xC4, rd32(src));
	wr32(car + 0x68, rd32(src + 4));
	wr32(car + 0xC8, rd32(src + 4));
	wr32(car + 0x6C, rd32(src + 8));
	wr32(car + 0xCC, rd32(src + 8));
	wr32(0x6F04C, rd32(0x6F04C) + 4);
	/* ponytail: the reset sound ([&6F188] on) comes with M4. */
}

/* &6F4B8: checkpoints and the line for player p. */
static void lap_check(int32_t p)
{
	uint32_t car;
	int32_t t;

	car = car_at(rd32(R_P1 + (uint32_t)p * 4));
	t = rd32(car + 0xA0);
	if (t == -3 || t == -4)
		gates(p, t, rd32(car + 0x64), rd32(car + 0x68));
	else
		wr32(car + 0x11C, 0);
}

/* &6F758: one frame of play with the camera mode r0. */
static void race_step(int32_t r0, int32_t r1)
{
	wr32(0x6F730, r1);
	if (rd32(0x6F73C) != 2)
		wr32(0x5AD78, rd32(0x6F73C));
	wr32(0x5ACA8, r0);
	wr32(0x6F72C, r0);
	race_frame();
	/* &6F8D0: wait for the flip by the vsync event (the platform's job) */
	if (rd32(0x6F730) != 0 && rd32(0x6F73C) == 2)
		wr32(0x6ED10, 0xFF);
}

void race_run(int32_t frames, int32_t r1, int32_t play)
{
	int32_t a;
	int32_t b;
	int32_t s;

	/* ponytail: the replay branch ([&6FB18] = 1, &6F0A0) comes with M6. */
	while (--frames >= 0) {
		wr32(0x6F050, frames + 1);
		wr32(0x6F054, r1);
		wr32(0x6F058, play);
		wr32(0x6F040, frames);
		race_keys();
		race_inputs(rd32(0x6F058));
		if (rd32(0x6F058) == 1) {
			world_animate();
			for (s = 5; s >= 0; s--)
				wr32(car_at(s) + 0x54, rd32(R_BITS + (uint32_t)s * 4));
			wr32(R_FRAMES, rd32(R_FRAMES) + 1);
			if (rd32(R_STATE) < 6) {	/* &6F5D8 */
				wr32(0x70418, rd32(0x70418) + 1);
				wr32(0x7041C, rd32(0x7041C) + 1);
				time_tick((uint32_t)rd32(0x6FC20));
				if (rd32(R_PLAYERS) == 2 && rd32(0x7046C) == 0)
					time_tick((uint32_t)rd32(0x6FC24));
			}
			/* ponytail: the timed mode ([&6FCA4] != 0, &6F1C4-&6F30C) with its
			 * car restarts (&6EA40) is not translated yet.
			 */
			a = rd32(car_at(rd32(R_P1)) + 0xFC);
			b = rd32(R_PLAYERS) == 1 ? 0xFF : rd32(car_at(rd32(R_P2)) + 0xFC);
			if (a != 0 && b != 0 && rd32(0x6FCA4) != 1 && rd32(0x6FB18) != 1 &&
			    rd32(0x701AC) == 0xFF)	/* &6F57C */
				wr32(0x701AC, 0x3C);
			if (rd32(0x6FCA4) == 1) {	/* &6F5A8 */
				if (a != 0 && rd32(0x701B8) == 0xFF)
					wr32(0x701B8, 0x32);
				if (b != 0 && rd32(0x701BC) == 0xFF)
					wr32(0x701BC, 0x32);
			}
			if (rd8(0x5A851) == 1) {
				reset_tile(0);
				if (rd32(R_PLAYERS) == 2)
					reset_tile(1);
			}
			if (rd32(R_STATE) < 3) {
				lap_check(0);
				if (rd32(R_PLAYERS) == 2)
					lap_check(1);
			}
		}
		wr32(0x5ACA4, 1 - rd32(0x6F058));
		race_step(rd32(0x6F054), 1);
	}
}

/* &6FFE4: the computer cars on a checkpoint or the line move one step on in
 * the race order (+&120), once per visit (+&11C).
 */
static void ai_progress(void)
{
	int32_t s;
	uint32_t car;
	int32_t t;

	for (s = 5; s >= 0; s--) {
		if (s == rd32(R_P1) || s == rd32(R_P2))
			continue;
		car = car_at(s);
		t = rd32(car + 0xA0);
		if (t != -3 && t != -4) {
			wr32(car + 0x11C, 0);
		} else if (rd32(car + 0x11C) != 1) {
			wr32(car + 0x11C, 1);
			wr32(car + 0x120, rd32(car + 0x120) + 1);
		}
	}
}

int race_loop(void)
{
	int s;
	int32_t c;
	int32_t t;

	/* ponytail: the attract mode exit on any key ([&6FB4C] = 1, &70174) is
	 * the front end's.
	 */
	if (rd32(0x70BE8) != 0)
		ai_progress();
	race_run(1, 0, 1 - rd32(R_FROZEN));
	/* ponytail: the action replay ([&6FC78] = 1 and Tab or a finished
	 * player, &70070-&70200: rerun the race from the start to 75 frames
	 * before now, then pause in replay mode) comes with M6.
	 */
	hud_draw();
	/* &70850: the original holds the frame while left Ctrl is down (a debug
	 * freeze); not kept. &70868: the checkpoint sound (M4) clears its flag.
	 */
	for (s = 1; s >= 0; s--)
		wr32(0x70420u + (uint32_t)s * 4, 0);
	c = rd32(0x701AC);
	if (c == 0) {
		/* &70ADC: the race ends, unless a car is still within its first
		 * &1E frames of +&FC; then wait another &3C.
		 */
		for (s = 5; s >= 0; s--) {
			t = rd32(car_at(s) + 0xFC);
			if (t != 0 && t < 0x1E)
				c = 0x3C;
		}
		wr32(0x701AC, c);
		if (c == 0)
			wr32(0x7504C, 0);
	} else if (c != 0xFF) {
		wr32(0x701AC, c - 1);
	}
	/* ponytail: leaving the race (&709C4: the results copy to &7BD14-&7BDF0
	 * and the return to the front end) is the front end's job.
	 */
	return rd32(0x7504C) == 0xFF;
}
