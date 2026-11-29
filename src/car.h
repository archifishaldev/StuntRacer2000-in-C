/* car.h -- car physics, camera and per-frame car work (Car_code) */

#ifndef SR_CAR_H
#define SR_CAR_H

#include <stdint.h>

/* Seven car records of &124 bytes from &6E0BC; the table of pointers is at &6ECF0. */
#define CAR_RECORDS 0x6E0BCu
#define CAR_SIZE 0x124u

/* Car record offsets (bytes). Words unless noted. */
enum
{
  CAR_VIEW_ANG = 0x00,  /* +00..+14: view angles (table offsets) and position >> 10 */
  CAR_VIEW = 0x18,  /* camera mode: 0 cockpit, 2 chase, 3 track-side */
  CAR_DRAW = 0x1C,  /* +1C..+30: angles and position passed to the model insert */
  CAR_MODEL = 0x34, /* model type */
  CAR_CAM = 0x38,   /* +38 camera angle, +3C distance, +40..+4C */
  CAR_INPUT = 0x54, /* control bits: 2/1 steer, 4 accelerate, 8 brake, &10, &20, &40 */
  CAR_YAW = 0x58,   /* angles << 10, a full turn is &5A0000 */
  CAR_PITCH = 0x5C,
  CAR_ROLL = 0x60,
  CAR_X = 0x64,
  CAR_Y = 0x68,
  CAR_Z = 0x6C,   /* height, negative is up */
  CAR_STEER = 0x70,
  CAR_SPEED = 0x74,
  CAR_SPEED2 = 0x78,
  CAR_VX = 0x7C,
  CAR_VY = 0x80,
  CAR_VZ = 0x84,
  CAR_AIR = 0x88,   /* 1 when airborne */
  CAR_SURFACE = 0xA0, /* collision type under the centre probe */
  CAR_REVS = 0xEC,
  CAR_WRECK = 0xFC, /* crash counter, 0 when racing */
  CAR_GEARS = 0x100 /* +100..+10C gear change speeds */
};

/* &5BA5C: one physics step for a car. ai is 1 for computer cars; otherwise
 * the keys of player 1 or 2 move the camera first.
 */
void car_update(uint32_t car, int32_t ai, int32_t player);

/* &5D35C (entry &5ACC0): once a frame after all cars have moved, push apart
 * cars that touch, then move the sparks.
 */
void car_collide(void);

/* &5D068: angle of the vector (ip, fp) as a table offset, &1680 a turn.
 * ret is the caller's return address, which the original keeps at &5D15C.
 */
int32_t car_angle(int32_t fp, int32_t ip, uint32_t ret);

/* &5D830: the nearest other car on each side of `car`, or 0. */
void car_nearest(uint32_t car, uint32_t *l, uint32_t *r);

/* Keys down, by RISC OS internal key number. Filled in by the platform. */
extern uint8_t key_state[256];

#endif
