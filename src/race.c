/* Race frame (Control &6F77C-&6F8CC), one-player path. */
#include "race.h"
#include "car.h"
#include "mem.h"
#include "model.h"
#include "view.h"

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
