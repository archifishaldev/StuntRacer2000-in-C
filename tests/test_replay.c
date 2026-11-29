/* The instant replay against the race it recorded: a race on track 1 of
 * league 1 with scripted controls, then its replay and the replay rewound
 * must put every car in the same place on every frame. Needs the game
 * files: test_replay GAMEDIR.
 */
#include <stdio.h>
#include <string.h>
#include "../src/game.h"
#include "../src/load.h"
#include "../src/mem.h"
#include "../src/race.h"

#define FRAMES 1500
#define WORDS 8			/* the start of each car: view angles and position */

extern uint8_t key_state[256];

static uint32_t live[FRAMES][6 * WORDS];

static void snap(uint32_t *o)
{
	uint32_t car;
	int k;
	int i;

	for (k = 0; k < 6; k++) {
		car = (uint32_t)rd32(0x6ECF0u + (uint32_t)k * 4);
		for (i = 0; i < WORDS; i++)
			o[k * WORDS + i] = (uint32_t)rd32(car + (uint32_t)i * 4);
	}
}

/* Replay frames from..n-1 of the recording; returns the mismatches. */
static int compare(int from, int n)
{
	uint32_t now[6 * WORDS];
	int f;
	int bad;

	bad = 0;
	for (f = from; f < n; f++) {
		snap(now);
		bad += memcmp(now, live[f], sizeof now) != 0;
		race_loop();
	}
	return bad;
}

int main(int argc, char **argv)
{
	struct driver d;
	uint32_t seed;
	int f;
	int n;
	int bad;

	if (argc != 2 || load_race(argv[1], 1, 1, 1) != 0) {
		fprintf(stderr, "usage: test_replay GAMEDIR\n");
		return 1;
	}
	game_new(&d, "Test");
	d.grid = 3;
	game_setup(&d, GAME_RACE, 1, 1, 0);
	if (!race_start())
		return 1;
	seed = 12345;
	for (f = 0; f < FRAMES; f++) {
		if (f % 25 == 0) {
			seed = seed * 1103515245 + 12345;
			race_input[0] = 4 | (seed >> 16 & 3) | (seed >> 20 & 8);
		}
		snap(live[f]);
		if (!race_loop())
			break;
	}
	n = f;
	key_state[0x70] = 1;		/* Escape ends the race */
	race_loop();
	key_state[0x70] = 0;
	race_input[0] = 0;

	game_replay();
	if (!race_start())
		return 1;
	bad = compare(0, n);
	race_loop();
	race_loop();
	if (rd32(0x75054) != 1)
		bad++;			/* paused at the end */
	race_rewind();
	wr32(0x75054, 0);
	bad += compare(1, n);
	if (bad != 0) {
		printf("replay FAIL: %d frames differ\n", bad);
		return 1;
	}
	printf("replay ok\n");
	return 0;
}
