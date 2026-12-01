/* race.c -- race frame (Control &6F77C-&6F8CC), one-player path */

#include "race.h"
#include <stddef.h>
#include <string.h>
#include "car.h"
#include "fixmath.h"
#include "hud.h"
#include "mem.h"
#include "model.h"
#include "sound.h"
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
#define R_P1_STREAM 0x75068u  /* the stream slot each player records into */
#define R_P2_STREAM 0x7506Cu
#define R_DASH 0x6FC44u
#define C_COLLIDED 0x5ACACu

static void car_reset(struct sr *g, int32_t full, int32_t which);

static uint32_t car_at(struct sr *g, int32_t slot)
{
  return (uint32_t)rd32(g, R_CARS + 4 * (uint32_t)slot);
}

/* &6F904/&6F934: a human player's distance, counted in place of the update. */
static void count(struct sr *g, int32_t slot, uint32_t total)
{
  if (rd32(g, R_FROZEN) != 1)
    wr32(g, total, rd32(g, total) + rd32(g, car_at(g, slot) + 0x74));
}

static void human(struct sr *g, int32_t slot, int32_t view)
{
  if (slot != 0xFF)
    car_update(g, car_at(g, slot), slot == view ? 0 : 1, 0);
}

/* &24868: forget the objects inserted last frame and empty the depth-sort list. */
static void world_restart(struct sr *g)
{
  wr32(g, 0x24394, rd32(g, 0x24398));
  wr32(g, 0x2439C, rd32(g, 0x243A0));
  wr32(g, 0x249AC, rd32(g, 0x249B0));
  model_sort_reset(g);
}

/* pn% (&6EEC8): FNk's entrant browser, one frame from the camera car (the
 * seventh, Qf%!24): the six cars are placed without moving, then the camera,
 * then the scene with no dashboard. The bank flip and its wait (C% = 1,
 * &6EF90) are the platform's.
 */
void race_view(struct sr *g, uint32_t cam)
{
  int32_t slot;

  wr32(g, cam + 0x18, 2);
  wr32(g, 0x5ACA4, 1);
  world_restart(g);
  wr32(g, C_COLLIDED, 0);
  for (slot = 0; slot < 6; slot++)
    car_update(g, car_at(g, slot), 1, 0);
  wr32(g, 0x5ACA8, 1);
  car_update(g, cam, 0, 0);
  wr32(g, 0x5ACA8, 0);
  /* ponytail: r2-r5 are left over from the car code; with +&18 = 2 only the radar flag counts */
  view_draw(g, cam, 0, 0, 0, 0, 0);
}

/* Car_code &5AD88 (Da%, vector 12): model `type` alone, turned by `angle`,
 * drawn with no sky into a 160 x 128 window at `screen`. The camera stands
 * further off as `shift` grows. The return address &5ADD0 goes to
 * world_insert as the original's BL leaves it. The sky pattern (R10, unused
 * with &2499C set) is the &100000 world_insert leaves there.
 */
void race_model(struct sr *g,
                uint32_t   screen,
                int32_t    type,
                int32_t    angle,
                int32_t    shift)
{
  wr32(g, 0x2499C, 1);
  world_restart(g);
  world_insert(g, angle & ~3, 0, 0, 0x100000, 0x100000, 0, 0, 0, 0, type, 0x5ADD0);
  model_scene(g, screen, 0, 0x154, 0, 0x100000, 0x100000 - (0x201 << shift), -(0x101 << shift), 0x100000, 0x9F,
              0x7F);
  wr32(g, 0x2499C, 0);
}

void race_frame(struct sr *g)
{
  int32_t slot;
  int32_t view;

  world_restart(g);
  wr32(g, C_COLLIDED, 0);
  for (slot = 5; slot >= 0; slot--)
  {
    wr32(g, R_SLOT, slot);
    if (slot == rd32(g, R_P1))
    {
      count(g, slot, R_DIST1);
      continue;
    }
    if (slot == rd32(g, R_P2))
    {
      count(g, slot, R_DIST2);
      continue;
    }
    if (rd32(g, R_ACTIVE + 4 * (uint32_t)slot) == 0)
      continue;
    car_update(g, car_at(g, slot), slot == rd32(g, R_VIEW) ? 0 : 1, 0);
  }
  view = rd32(g, R_VIEW);
  if (view == 6)
  {
    /* &6F9E8: split screen, each player's keys move its own camera.
     * [&7BDD8] = 1 (the second player leads) updates player 2 first.
     */
    if (rd32(g, 0x7BDD8) == 1)
    {
      car_update(g, car_at(g, rd32(g, R_P2)), 0, 2);
      car_update(g, car_at(g, rd32(g, R_P1)), 0, 1);
    }
    else
    {
      car_update(g, car_at(g, rd32(g, R_P1)), 0, 1);
      car_update(g, car_at(g, rd32(g, R_P2)), 0, 2);
    }
    car_collide(g);
    /* &6FA74: the top half for player 1 and the bottom for player 2,
     * with the small dashboard. The flip waits are the platform's.
     */
    view_draw(g, car_at(g, rd32(g, R_P1)), 1, (uint32_t)rd32(g, 0x6FC48), rd32(g, R_RADAR), rd32(g, R_R4), rd32(g, R_R5));
    model_sort_reset(g);
    view_draw(g, car_at(g, rd32(g, R_P2)), 2, (uint32_t)rd32(g, 0x6FC48), rd32(g, R_RADAR + 4), rd32(g, R_R4), rd32(g, R_R5));
    return;
  }
  if (rd32(g, 0x7BDD8) == 1)   /* &6F964 */
  {
    human(g, rd32(g, R_P2), view);
    human(g, rd32(g, R_P1), view);
  }
  else
  {
    human(g, rd32(g, R_P1), view);
    human(g, rd32(g, R_P2), view);
  }
  car_collide(g);
  /* The 10 Hz limiter and the wait for the flip (&6F870-&6F8A8) are the
   * platform's job.
   */
  view_draw(g, car_at(g, view), 0, (uint32_t)rd32(g, R_DASH), rd32(g, R_RADAR), rd32(g, R_R4), rd32(g, R_R5));
}


#define R_PLAYERS 0x701A4u  /* 1 or 2 human players */
#define R_FRAMES 0x75058u /* frames since the start */
#define R_BITS 0x75074u   /* control bits for each car this frame */
#define R_LIVE 0x75040u   /* 0 while a replay plays */
#define R_STATE 0x6FC8Cu
#define R_LAPS 0x6FC30u   /* laps done, per player */
#define R_LAP_TIME 0x70418u /* frames in the current lap, per player */
#define R_BEST 0x71094u   /* best lap in frames, per player */
#define R_GATES 0x71084u  /* 8 bytes per player: &FF for each checkpoint passed */

/* RISC OS INKEY with a negative number: is internal key `key` down? */
static int inkey(struct sr *g, int key)
{
  return g->key_state[key] != 0;
}

/* Edge-triggered toggle of the pause flag [&75054] on `key`, with the key's
 * last state in [&751F0]. Returns the flag.
 */
static int32_t toggle(struct sr *g, int key)
{
  int32_t old;
  int32_t paused;

  paused = rd32(g, R_FROZEN);
  if (!inkey(g, key))
  {
    wr32(g, 0x751F0, 0);
    return paused;
  }
  old = rd32(g, 0x751F0);
  wr32(g, 0x751F0, 0xFF);
  if (old == 0)
  {
    paused = 1 - paused;
    wr32(g, R_FROZEN, paused);
  }
  return paused;
}

/* &75200: the keys read once a frame. Escape on its own asks to quit
 * ([&7504C] = &FE). In a race P pauses; in a replay the keys pick a camera
 * into [&75050] and the pause has its own controls.
 */
static void race_keys(struct sr *g)
{
  static const struct
  {
    uint8_t key;
    uint8_t cam;
  } cams[] = { { 0x30, 0 }, { 0x31, 1 }, { 0x11, 2 }, { 0x12, 3 }, { 0x13, 4 }, { 0x34, 5 }, { 0x24, 6 } };
  int     k;
  size_t  i;
  int32_t shift;

  wr32(g, 0x75050, 0xFF);
  if (inkey(g, 0x70))
  {
    for (k = 1; k < 0x7F; k++)
      if (k != 0x70 && inkey(g, k))
        break;
    if (k == 0x7F)
      wr32(g, 0x7504C, 0xFE);
  }
  if (rd32(g, R_LIVE) != 0)
  {
    toggle(g, 0x37);
    return;
  }
  for (i = 0; i < sizeof cams / sizeof cams[0]; i++)
    if (inkey(g, cams[i].key))
      wr32(g, 0x75050, cams[i].cam);
  if (toggle(g, 0x62) != 1)
    return;
  shift = inkey(g, 0) ? 2 : 0;
  if (inkey(g, 5))
    wr32(g, 0x75050, 0xB + shift);
  if (inkey(g, 8))
    wr32(g, 0x75050, 0xC + shift);
}

/* &75674: start a new (bits, frames) step in a recording: the last step's
 * frames are d, the new one waits on &FF &FF. A full buffer (&FFC bytes a
 * slot from [&75090]) notes its slot in [&7505C] and keeps the last step.
 */
static void record_step(struct sr *g,
                        uint32_t   slot,
                        uint32_t  *p,
                        int32_t    d,
                        int32_t    bits,
                        int32_t    now)
{
  if (*p - ((uint32_t)rd32(g, 0x75090) + (slot << 12)) >= 0xFFC)
  {
    wr32(g, 0x7505C, (int32_t)slot);
    return;
  }
  wr8(g, *p + 1, (uint8_t)d);
  *p += 2;
  wr8(g, *p, (uint8_t)bits);
  wr8(g, *p + 1, 0xFF);
  wr8(g, *p + 2, 0xFF);
  wr32(g, 0x750C0 + slot * 4, (int32_t)*p);
  wr32(g, 0x750A8 + slot * 4, now);
}

/* &7557C: the input driver's common tail for player p (0 or 1) in `slot`:
 * bit &40 once the player's laps are done, then the bits go on the
 * player's recording for the instant replay. The serial link's stream
 * ([&75070] = slot) is not ported.
 */
static int32_t device(struct sr *g, int p, uint32_t slot)
{
  int32_t  bits;
  uint32_t at;
  int32_t  d;
  int32_t  now;

  bits = g->race_input[p];
  if (rd32(g, R_LAPS + (uint32_t)p * 4) >= rd32(g, 0x70260))
    bits |= 0x40;
  if (rd32(g, R_LIVE) == 1 || rd32(g, 0x753EC) != 1)
    return bits;
  now = rd32(g, R_FRAMES);
  at = (uint32_t)rd32(g, 0x750C0 + slot * 4);
  d = now - rd32(g, 0x750A8 + slot * 4);
  if (rd8(g, at) != bits)
    record_step(g, slot, &at, d, bits, now);
  if (d >= 0xFF)
    record_step(g, slot, &at, d, bits, now);
  wr8(g, at + 1, (uint8_t)(d + 1));
  return bits;
}

/* &753F0: this frame's control bits for every car into &75074. The computer
 * cars play back streams of (bits, frames) byte pairs from [&750C0 + slot*4];
 * [&750A8 + slot*4] is the frame of the last step. The players' bits come
 * from the input driver (&7555C); here the platform supplies them in
 * race_input.
 */
static void race_inputs(struct sr *g, int32_t play)
{
  int32_t  now;
  int32_t  ip;
  uint32_t p;
  int32_t  bits;
  int32_t  wait;

  wr32(g, 0x753EC, play);
  now = rd32(g, R_FRAMES);
  /* the input driver's devices (&7555C: key tables, joystick, mouse) are
   * the platform's, which supplies race_input; its tail is device()
   */
  if (rd32(g, R_LIVE) != 0)
  {
    if (rd32(g, 0x7BDD8) == 0 && rd32(g, 0x7503C) != 1)
      wr32(g, 0x753E8, device(g, 1, (uint32_t)rd32(g, 0x7506C)));
    wr32(g, 0x753E4, device(g, 0, (uint32_t)rd32(g, R_P1_STREAM)));
    if (rd32(g, 0x7BDD8) != 0)
      wr32(g, 0x753E8, device(g, 1, (uint32_t)rd32(g, 0x7506C)));
  }
  if (rd32(g, 0x753EC) == 1)
  {
    for (ip = 5; ip >= 0; ip--)
    {
      p = (uint32_t)rd32(g, 0x750C0u + (uint32_t)ip * 4);
      if (rd32(g, R_ACTIVE + (uint32_t)ip * 4) != 1)
        continue;
      bits = rd8(g, p);
      wait = rd8(g, p + 1);
      if (bits != 0xFF && (wait == 0 || rd32(g, 0x750A8u + (uint32_t)ip * 4) + wait <= now))
      {
        wr32(g, 0x750A8u + (uint32_t)ip * 4, now);
        p += 2;
        wr32(g, 0x750C0u + (uint32_t)ip * 4, (int32_t)p);
        bits = rd8(g, p);
      }
      wr32(g, R_BITS + (uint32_t)ip * 4, bits == 0xFF ? 0 : bits);
    }
  }
  if (rd32(g, R_LIVE) != 0 && rd32(g, 0x7503C) != 0)
  {
    wr32(g, R_BITS + (uint32_t)rd32(g, 0x75068) * 4, rd32(g, 0x753E4));
    if (rd32(g, 0x7503C) != 1)
      wr32(g, R_BITS + (uint32_t)rd32(g, 0x7506C) * 4, rd32(g, 0x753E8));
  }
}

/* &6F618: add a tenth of a second to the lap time digits at `t`
 * (bytes m m : s s : t, as digit values).
 */
static void time_tick(struct sr *g, uint32_t t)
{
  static const struct
  {
    uint8_t at;
    uint8_t base;
  } d[] = { { 6, 10 }, { 4, 10 }, { 3, 6 }, { 1, 10 }, { 0, 6 } };
  size_t i;
  int    v;

  for (i = 0; i < sizeof d / sizeof d[0]; i++)
  {
    v = rd8(g, t + d[i].at) + 1;
    if (v < d[i].base)
    {
      wr8(g, t + d[i].at, (uint8_t)v);
      return;
    }
    wr8(g, t + d[i].at, 0);
  }
}

/* &6EFC4: zero the lap time digits of player `which` (1 or 2, 0 for both). */
static void time_clear(struct sr *g, int32_t which)
{
  static const uint8_t at[] = { 0, 1, 3, 4, 6 };
  size_t               i;

  for (i = 0; i < sizeof at; i++)
  {
    if (which == 1 || which == 0)
      wr8(g, 0x6F00Cu + at[i], 0);
    if (which == 2 || which == 0)
      wr8(g, 0x6F014u + at[i], 0);
  }
}

/* &70FA4: race position of player p, once each time the car reaches a
 * checkpoint or the line. Progress is 6 per lap plus one per checkpoint.
 */
static void position(struct sr *g, int32_t p)
{
  int32_t  slot;
  uint32_t car;
  int32_t  prog;
  int      i;
  int32_t  rank;

  if (rd32(g, 0x70BE8) == 0)
    return;
  slot = rd32(g, R_P1 + (uint32_t)p * 4);
  car = car_at(g, slot);
  if (rd32(g, car + 0x11C) == 1)
    return;
  wr32(g, car + 0x11C, 1);
  prog = rd32(g, R_LAPS + (uint32_t)p * 4) * 6;
  for (i = 0; i < 5; i++)
    prog += rd8(g, R_GATES + (uint32_t)p * 8 + (uint32_t)i) >> 7;
  prog += 1;
  wr32(g, car + 0x120, prog);
  rank = 1;
  for (i = 5; i >= 0; i--)
    if (i != slot && rd32(g, car_at(g, i) + 0x120) >= prog)
      rank++;
  wr32(g, car + 0x118, rank);
}

/* &70F0C: the lap is done. Keep the best lap and its time digits, then start
 * the next lap.
 */
static void lap_done(struct sr *g, int32_t p, int32_t more)
{
  int32_t  t;
  int32_t  best;
  uint32_t src;
  uint32_t dst;
  int      i;

  t = rd32(g, R_LAP_TIME + (uint32_t)p * 4);
  best = rd32(g, R_BEST + (uint32_t)p * 4);
  if (t <= best || best == 0)
  {
    wr32(g, R_BEST + (uint32_t)p * 4, t);
    src = (uint32_t)rd32(g, 0x6FC20u + (uint32_t)p * 4);
    dst = (uint32_t)rd32(g, 0x6FC18u + (uint32_t)p * 4) + 1;
    for (i = 7; i >= 0; i--)
      wr8(g, dst + (uint32_t)i, rd8(g, src + (uint32_t)i));
  }
  wr32(g, R_LAP_TIME + (uint32_t)p * 4, 0);
  wr8(g, 0x70B48u + (uint32_t)p * 4 + 1, 0);
  time_clear(g, p + 1);
  wr32(g, 0x703F4u + (uint32_t)p * 4, 0x96);
  if (more)
    position(g, p);
}

/* &70D5C: player p's car is on the line. A lap counts once all five
 * checkpoints are passed.
 */
static void line(struct sr *g, int32_t p)
{
  uint32_t gate;
  int      i;
  int32_t  laps;
  int32_t  total;
  uint32_t car;
  int32_t  r4;

  wr32(g, 0x70F6C, 0);
  gate = R_GATES + (uint32_t)p * 8;
  for (i = 4; i >= 0; i--)
    if (rd8(g, gate + (uint32_t)i) != 0xFF)
    {
      position(g, p);
      return;
    }
  wr32(g, gate, 0);
  wr32(g, gate + 4, 0);
  snd_attach(g, rd32(g, 0x70D8C) + 4, "Lap"); /* &70B50 */
  snd_control(g, rd32(g, 0x70D8C) + 4, -15, rd32(g, 0x70B3Cu + (uint32_t)p * 4), -1);
  laps = rd32(g, R_LAPS + (uint32_t)p * 4) + 1;
  wr32(g, R_LAPS + (uint32_t)p * 4, laps);
  total = rd32(g, 0x70260);
  if (laps < total)
  {
    wr32(g, 0x70F6C, 1);
    wr8(g, 0x70B68u + (uint32_t)p * 4 + 1, (uint8_t)(total - laps));
    wr32(g, 0x70404u + (uint32_t)p * 4, 0x28);
    lap_done(g, p, rd32(g, 0x70F6C) == 1);
    return;
  }
  if (laps == total)
  {
    car = car_at(g, rd32(g, R_P1 + (uint32_t)p * 4));
    wr32(g, car + 0x18, 2);
    r4 = rd32(g, R_PLAYERS);
    if (r4 == 2)
    {
      /* &70E1C: the register keeps whatever was loaded last */
      r4 = rd32(g, car_at(g, rd32(g, R_P1 + (uint32_t)(1 - p) * 4)) + 0xFC);
      if (r4 != 0)
      {
        r4 = 0x701AC;
        wr32(g, 0x701AC, 0x2D);
      }
    }
    if (rd32(g, R_R4 + (uint32_t)p * 4) == 0)
    {
      wr32(g, R_R4 + (uint32_t)p * 4, r4);
      snd_attach(g, rd32(g, 0x70D8C) + 4, "Finished");  /* &70B5C */
      snd_attach(g, rd32(g, 0x70D8C) + 2, "Finished");
      snd_control(g, rd32(g, 0x70D8C) + 4, -15, rd32(g, 0x70B44), -1);
      snd_control(g, rd32(g, 0x70D8C) + 2, -15, rd32(g, 0x70B44), -1);
      wr32(g, 0x6FC38u + (uint32_t)p * 4, rd32(g, R_FRAMES));
      wr32(g, 0x703E8, rd32(g, 0x703E8) + 1);
      if (rd32(g, 0x703E8) >= rd32(g, R_PLAYERS))
        wr32(g, 0x701AC, 0x41);
    }
  }
  wr8(g, 0x70B68u + (uint32_t)p * 4, 0x11);
  wr8(g, 0x70B68u + (uint32_t)p * 4 + 1, 0x11);
  wr32(g, 0x70404u + (uint32_t)p * 4, 0x32);
  lap_done(g, p, rd32(g, 0x70F6C) == 1);
}

/* &70C60: player p's car (at x, y) is on a line or checkpoint tile (type -3
 * or -4). The five checkpoints are fine grid cells listed at &5A88C; the car
 * passes one when it is in that cell or one of the eight around it.
 */
static void gates(struct sr *g,
                  int32_t    p,
                  int32_t    type,
                  int32_t    x,
                  int32_t    y)
{
  uint32_t hdr;
  uint32_t u;
  uint32_t v;
  int32_t  w;
  int32_t  c;
  int32_t  cell;
  int      i;
  int      dx;
  int      dy;
  uint32_t gate;
  uint32_t b;

  if (type == -3)
  {
    line(g, p);
    return;
  }
  hdr = (uint32_t)rd32(g, 0x70C54);
  u = (uint32_t)(asr(x, 10) - rd32(g, hdr - 0xC)) >> 13;
  v = (uint32_t)(asr(y, 10) - rd32(g, hdr - 8)) >> 13;
  w = rd32(g, hdr - 0x14);
  c = (int32_t)((uint32_t)w * v + u);
  for (i = 4; i >= 0; i--)
  {
    cell = rd32(g, 0x5A88Cu + (uint32_t)i * 4);
    for (dy = -1; dy <= 1; dy++)
      for (dx = -1; dx <= 1; dx++)
        if (cell == c + dy * w + dx)
          goto hit;
  }
  return;
hit:
  gate = R_GATES + (uint32_t)p * 8;
  if (rd8(g, gate + (uint32_t)i) == 0xFF)
    return;
  wr8(g, gate + (uint32_t)i, 0xFF);
  b = 0x70B48u + (uint32_t)p * 4;
  wr8(g, b, 0x14);
  wr8(g, b + 1, (uint8_t)(rd8(g, b + 1) + 1));
  wr32(g, 0x70420u + (uint32_t)p * 4, rd8(g, b + 1));
  wr32(g, 0x703FCu + (uint32_t)p * 4, 0x1E);
  position(g, p);
}

/* &6F350: a car on a reset tile (types -&12 to -&1C) goes back to the start
 * point for that tile from the table at [&6FC6C].
 */
static void reset_tile(struct sr *g, int32_t p)
{
  uint32_t car;
  int32_t  n;
  uint32_t src;

  car = car_at(g, rd32(g, R_P1 + (uint32_t)p * 4));
  n = -rd32(g, car + 0xA0) - 0x12;
  if (n < 0 || n > 10)
    return;
  wr32(g, 0x708E0u + (uint32_t)p * 4, n);
  src = (uint32_t)rd32(g, 0x6FC6C) + (uint32_t)n * 12;
  wr32(g, car + 0x64, rd32(g, src));
  wr32(g, car + 0xC4, rd32(g, src));
  wr32(g, car + 0x68, rd32(g, src + 4));
  wr32(g, car + 0xC8, rd32(g, src + 4));
  wr32(g, car + 0x6C, rd32(g, src + 8));
  wr32(g, car + 0xCC, rd32(g, src + 8));
  wr32(g, 0x6F04C, rd32(g, 0x6F04C) + 4);
  if (rd32(g, 0x6F188) != 0)
  {
    snd_attach(g, rd32(g, 0x70D8C) + 4, "Transport"); /* &6F18C */
    snd_control(g, rd32(g, 0x70D8C) + 4, -15, rd32(g, 0x6F198), -1);
  }
}

/* &6F4B8: checkpoints and the line for player p. */
static void lap_check(struct sr *g, int32_t p)
{
  uint32_t car;
  int32_t  t;

  car = car_at(g, rd32(g, R_P1 + (uint32_t)p * 4));
  t = rd32(g, car + 0xA0);
  if (t == -3 || t == -4)
    gates(g, p, t, rd32(g, car + 0x64), rd32(g, car + 0x68));
  else
    wr32(g, car + 0x11C, 0);
}

/* &6F758: one frame of play with the camera mode r0. */
static void race_step(struct sr *g, int32_t r0, int32_t r1)
{
  wr32(g, 0x6F730, r1);
  if (rd32(g, 0x6F73C) != 2)
    wr32(g, 0x5AD78, rd32(g, 0x6F73C));
  wr32(g, 0x5ACA8, r0);
  wr32(g, 0x6F72C, r0);
  race_frame(g);
  /* &6F8D0: wait for the flip by the vsync event (the platform's job) */
  if (rd32(g, 0x6F730) != 0 && rd32(g, 0x6F73C) == 2)
    wr32(g, 0x6ED10, 0xFF);
}

/* A player's car is out (&6F1E0): it loses a life ([&701B0 + 4p], kept
 * at 0) and, with lives left, goes back on the grid. Returns the lives that
 * decide whether the game goes on: the count after the store.
 */
static int32_t out(struct sr *g, int32_t p, int clear)
{
  uint32_t lives;
  int32_t  slot;
  int32_t  n;

  lives = 0x701B0u + (uint32_t)p * 4;
  slot = rd32(g, p == 0 ? R_P1 : R_P2);
  if (clear)
    wr32(g, car_at(g, slot) + 0xFC, 0);
  n = rd32(g, lives) - 1;
  if (n >= 0)
    wr32(g, lives, n);
  if (n > 0 || rd32(g, 0x6FB18) > 0)
    car_reset(g, 1, slot);
  return rd32(g, lives);
}

/* &6F1B8: Killer, the timed mode. When a crashed car's countdown
 * ([&701B8 + 4p], started at &6F5A8) runs out it is out; a player with no
 * lives left ends the game, and a player out at the same moment loses a
 * life too.
 */
static void killer(struct sr *g)
{
  int32_t  t;
  int      p;
  uint32_t timer;

  for (p = 0; p < 2; p++)
  {
    timer = 0x701B8u + (uint32_t)p * 4;
    t = rd32(g, timer);
    if (t == 0xFF)
      continue;
    t--;
    wr32(g, timer, t < 0 ? 0xFF : t);
    if (t >= 0)
      continue;
    if (out(g, p, 1) > 0 || rd32(g, 0x6FB18) > 0)
    {
      if (p == 0)
        continue;
      return;
    }
    if (rd32(g, 0x701B8u + (uint32_t)(1 - p) * 4) != 0xFF)
      out(g, 1 - p, 0);
    wr32(g, 0x7504C, 0);
    return;
  }
}

void race_run(struct sr *g, int32_t frames, int32_t r1, int32_t play)
{
  int32_t a;
  int32_t b;
  int32_t s;

  /* &6F0A0: a replay stops, paused, at the frame the race ended on;
   * the end of a session ([&6FC8C] = 10) leaves
   */
  if (rd32(g, 0x6FB18) == 1 && rd32(g, R_FRAMES) >= rd32(g, 0x7BDF0))
  {
    wr32(g, R_FROZEN, 1);
    if (rd32(g, R_STATE) == 10)
      wr32(g, 0x7504C, 10);
    play = 0;
  }
  while (--frames >= 0)
  {
    wr32(g, 0x6F050, frames + 1);
    wr32(g, 0x6F054, r1);
    wr32(g, 0x6F058, play);
    wr32(g, 0x6F040, frames);
    race_keys(g);
    race_inputs(g, rd32(g, 0x6F058));
    if (rd32(g, 0x6F058) == 1)
    {
      world_animate(g);
      for (s = 5; s >= 0; s--)
        wr32(g, car_at(g, s) + 0x54, rd32(g, R_BITS + (uint32_t)s * 4));
      wr32(g, R_FRAMES, rd32(g, R_FRAMES) + 1);
      if (rd32(g, R_STATE) < 6)    /* &6F5D8 */
      {
        wr32(g, 0x70418, rd32(g, 0x70418) + 1);
        wr32(g, 0x7041C, rd32(g, 0x7041C) + 1);
        time_tick(g, (uint32_t)rd32(g, 0x6FC20));
        if (rd32(g, R_PLAYERS) == 2 && rd32(g, 0x7046C) == 0)
          time_tick(g, (uint32_t)rd32(g, 0x6FC24));
      }
      if (rd32(g, 0x6FCA4) != 0)
        killer(g);
      a = rd32(g, car_at(g, rd32(g, R_P1)) + 0xFC);
      b = rd32(g, R_PLAYERS) == 1 ? 0xFF : rd32(g, car_at(g, rd32(g, R_P2)) + 0xFC);
      if (a != 0 && b != 0 && rd32(g, 0x6FCA4) != 1 && rd32(g, 0x6FB18) != 1 &&
          rd32(g, 0x701AC) == 0xFF)  /* &6F57C */
        wr32(g, 0x701AC, 0x3C);
      if (rd32(g, 0x6FCA4) == 1)   /* &6F5A8 */
      {
        if (a != 0 && rd32(g, 0x701B8) == 0xFF)
          wr32(g, 0x701B8, 0x32);
        if (b != 0 && rd32(g, 0x701BC) == 0xFF)
          wr32(g, 0x701BC, 0x32);
      }
      if (rd8(g, 0x5A851) == 1)
      {
        reset_tile(g, 0);
        if (rd32(g, R_PLAYERS) == 2)
          reset_tile(g, 1);
      }
      if (rd32(g, R_STATE) < 3)
      {
        lap_check(g, 0);
        if (rd32(g, R_PLAYERS) == 2)
          lap_check(g, 1);
      }
    }
    wr32(g, 0x5ACA4, 1 - rd32(g, 0x6F058));
    race_step(g, rd32(g, 0x6F054), 1);
  }
}

/* &6FFE4: the computer cars on a checkpoint or the line move one step on in
 * the race order (+&120), once per visit (+&11C).
 */
static void ai_progress(struct sr *g)
{
  int32_t  s;
  uint32_t car;
  int32_t  t;

  for (s = 5; s >= 0; s--)
  {
    if (s == rd32(g, R_P1) || s == rd32(g, R_P2))
      continue;
    car = car_at(g, s);
    t = rd32(g, car + 0xA0);
    if (t != -3 && t != -4)
    {
      wr32(g, car + 0x11C, 0);
    }
    else if (rd32(g, car + 0x11C) != 1)
    {
      wr32(g, car + 0x11C, 1);
      wr32(g, car + 0x120, rd32(g, car + 0x120) + 1);
    }
  }
}

/* &6FF14-&6FFB0: before a qualify, a race or Killer ([&6FCC8]) the grid
 * stands under the start sign, [&70410] = 3, 2, 1 then 0 (GO), 11 frames
 * ([&70414] = 10 down) each with the Start voice at the first. Then the cars
 * go back to their places.
 */
static void countdown(struct sr *g)
{
  int32_t ch;

  if (rd32(g, 0x70414) < 0)
  {
    wr32(g, 0x70414, 10);
    ch = rd32(g, 0x70D8C) + 4;
    snd_attach(g, ch, "Start");
    snd_control(g, ch, -15, rd32(g, 0x6FCC4), -1);
  }
  wr32(g, 0x5AD78, 0);
  car_reset(g, 0, 0xFF);
  race_step(g, 0, 0);
  wr32(g, 0x5AD78, 0);
  hud_start(g, rd32(g, 0x70410));
  /* h% A%=3 B%=1: shown by a copy onto the bank at &1FEC000 */
  memcpy(screen_at(g, ARC_SCREEN), screen_at(g, ARC_SCREEN + 0xA000), 0xA000);
  wr32(g, 0x70414, rd32(g, 0x70414) - 1);
  if (rd32(g, 0x70414) >= 0)
    return;
  wr32(g, 0x70410, rd32(g, 0x70410) - 1);
  if (rd32(g, 0x70410) < 0)
    car_reset(g, 0, 0xFF);
}

int race_loop(struct sr *g)
{
  int     s;
  int32_t c;
  int32_t t;

  /* &70174, in states 10 and 11 or with !Kk% ([&6FB4C]) = 1 (PROCmb's
   * attract mode): OS_Byte 121, and a key sets [&6FC80] = &FF and leaves
   * for BASIC, as does every frame with !Kk% = 1 so that PROCmb can move
   * the camera. The port returns each frame anyway: runimage's
   * attract_step moves the camera and a key ends the attract mode.
   */
  if (rd32(g, 0x6FCC8) != 0 && rd32(g, 0x70410) >= 0)
  {
    countdown(g);
    return 1;
  }
  if (rd32(g, 0x70BE8) != 0)
    ai_progress(g);
  race_run(g, 1, 0, 1 - rd32(g, R_FROZEN));
  /* The action replay ([&6FC78] = 1 and Tab or a finished player,
   * &70070-&70200: rerun the race from the start to 75 frames before now,
   * then pause in replay mode) is not ported: BASIC always sets !tk% = 0.
   */
  hud_draw(g);
  /* &70850: the original holds the frame while left Ctrl is down (a debug
   * freeze); not kept. &70868: a checkpoint passed this frame sounds.
   */
  for (s = 1; s >= 0; s--)
    if (rd32(g, 0x70420u + (uint32_t)s * 4) != 0)
    {
      snd_attach(g, rd32(g, 0x70D8C) + 4, "CheckPt"); /* &70B54 */
      snd_control(g, rd32(g, 0x70D8C) + 4, -15, rd32(g, 0x70B34u + (uint32_t)s * 4), -1);
      wr32(g, 0x70420u + (uint32_t)s * 4, 0);
    }
  c = rd32(g, 0x701AC);
  if (c == 0)
  {
    /* &70ADC: the race ends, unless a car is still within its first
     * &1E frames of +&FC; then wait another &3C.
     */
    for (s = 5; s >= 0; s--)
    {
      t = rd32(g, car_at(g, s) + 0xFC);
      if (t != 0 && t < 0x1E)
        c = 0x3C;
    }
    wr32(g, 0x701AC, c);
    if (c == 0)
      wr32(g, 0x7504C, 0);
  }
  else if (c != 0xFF)
  {
    wr32(g, 0x701AC, c - 1);
  }
  /* &709C4: leaving the race. The cars' settings go with the recording
   * (&7BD14-&7BDD0, for a saved video); a race, not a replay, notes its
   * length for the replay (&70AC4).
   */
  if (rd32(g, 0x7504C) == 0xFF)
    return 1;
  for (s = 5; s >= 0; s--)
  {
    wr32(g, 0x7BD14 + (uint32_t)s * 4, rd32(g, 0x6FB54 + (uint32_t)s * 4));
    wr32(g, 0x7BD2C + (uint32_t)s * 4, rd32(g, 0x6FB6C + (uint32_t)s * 4));
    wr32(g, 0x7BD5C + (uint32_t)s * 4, rd32(g, 0x6FB84 + (uint32_t)s * 4));
    wr32(g, 0x7BD44 + (uint32_t)s * 4, rd32(g, 0x6FB9C + (uint32_t)s * 4));
    wr32(g, 0x7BD74 + (uint32_t)s * 4, rd32(g, 0x6FBB4 + (uint32_t)s * 4));
    wr32(g, 0x7BD8C + (uint32_t)s * 4, rd32(g, 0x6FBCC + (uint32_t)s * 4));
    wr32(g, 0x7BDA4 + (uint32_t)s * 4, rd32(g, 0x6FBE4 + (uint32_t)s * 4));
    wr32(g, 0x7BDBC + (uint32_t)s * 4, rd32(g, 0x6FBFC + (uint32_t)s * 4));
  }
  if (rd32(g, 0x6FB18) != 1)
    wr32(g, 0x7BDF0, rd32(g, R_FRAMES));
  return 0;
}

/* &5ACD4: zero the car code's work area at &60098 (&AF blocks of 5 words). */
static void car_wipe(struct sr *g)
{
  uint32_t a;

  for (a = 0x60098; a < 0x60098 + 0xAF * 20; a += 4)
    wr32(g, a, 0);
}

/* &6EA40: put car `which` (&FF for all, 6 down to 0) on its grid place.
 * `full` clears the whole block; otherwise the first &54 bytes are kept.
 * The grid comes from tables indexed by the track's grid type (byte
 * [&5A85B]); tracks with byte [&5A860] = 1 may park computer cars at the
 * spare places listed from [&5A5B8] instead.
 */
static void car_reset(struct sr *g, int32_t full, int32_t which)
{
  uint32_t start;
  int32_t  s;
  int32_t  last;
  uint32_t car;
  uint32_t off;
  int32_t  v;
  uint32_t grid;
  uint32_t spare;
  int32_t  x;
  int32_t  z;
  int32_t  place;
  int32_t  human;
  uint32_t i;

  wr32(g, 0x6E9B0, full);
  wr32(g, 0x6E9B4, which);
  start = full == 0 ? 0x54 : 0;
  wr32(g, 0x6E9E8, rd32(g, 0x6E9F0));
  s = which == 0xFF ? 6 : which;
  last = which == 0xFF ? 0 : which;
  for (; s >= last; s--)
  {
    if (s == rd32(g, R_P1))
      wr32(g, 0x708E0, 0);
    if (s == rd32(g, R_P2))
      wr32(g, 0x708E4, 0);
    car = car_at(g, s);
    for (off = start; off < 0x124; off += 4)
    {
      if (off == 0x18)
        v = rd32(g, 0x6FCA4) != 0 ? 2 : 0;
      else if (off == 0x3C)
        v = rd32(g, 0x6FB50) == 0 ? 0x154 : 0x108;
      else if (off == 0xF0 && start == 0)
        v = 0xB;
      else if (off == 0xF0)
        continue;
      else
        v = 0;
      wr32(g, car + off, v);
    }
    grid = rd8(g, 0x5A85B);
    wr32(g, car + 0x58, rd32(g, 0x6ECE0 + grid * 4));
    wr32(g, car + 0xD8, rd32(g, 0x6ECE0 + grid * 4));
    if (rd8(g, 0x5A860) == 1 && s != rd32(g, R_P1) && s != rd32(g, R_P2) && s != 6)
    {
      spare = (uint32_t)rd32(g, 0x6E9E8);  /* &6EC64 */
      x = (int32_t)((uint32_t)rd32(g, spare) << 10);
      z = (int32_t)((uint32_t)rd32(g, spare + 4) << 10);
      if (x != 0 || z != 0)
      {
        wr32(g, 0x6E9E8, (int32_t)(spare + 8));
        wr8(g, R_ACTIVE + (uint32_t)s * 4, 2);
        wr8(g, 0x7BCCCu + (uint32_t)s, 2);
        wr32(g, car + 0xC0, 1);
        wr32(g, car + 0x34, 9);
        wr32(g, car + 0x64, x);
        wr32(g, car + 0x68, z);
        wr32(g, car + 0xF8, s);
        wr32(g, car + 0x118, s);
        continue;
      }
    }
    x = rd32(g, (uint32_t)rd32(g, 0x6ED24 + grid * 4) + (uint32_t)s * 4);
    z = rd32(g, (uint32_t)rd32(g, 0x6ED14 + grid * 4) + (uint32_t)s * 4);
    place = rd32(g, 0x6EE14 + (uint32_t)s * 4);
    human = 0;
    if (s == rd32(g, R_P1))
    {
      place = rd32(g, 0x7BDEC) == 1 ? 0 : 2;
      human = 1;
    }
    if (s == rd32(g, R_P2))
    {
      place = 2;
      human = 1;
    }
    if (human && rd32(g, 0x7BDD8) == 1)
      place = 2 - place;
    wr32(g, car + 0x34, place + rd32(g, 0x6E9F4));
    wr32(g, car + 0x64, x);
    wr32(g, car + 0x68, z);
    wr32(g, car + 0xF8, s);
    wr32(g, car + 0x118, s + 1);
    wr32(g, car + 0x11C, 0);
    wr32(g, car + 0x120, 0);
    wr32(g, car + 0xC0, rd32(g, 0x6ED0C) == 1 ? 0 : human);
    i = (uint32_t)s * 4;  /* the best and target times from the Rec file */
    wr32(g, car + 0xA4, rd32(g, 0x6FB54 + i));
    wr32(g, car + 0xA8, rd32(g, 0x6FB6C + i));
    wr32(g, car + 0xAC, rd32(g, 0x6FB84 + i));
    wr32(g, car + 0x8C, rd32(g, 0x6FB9C + i));
    wr32(g, car + 0x100, rd32(g, 0x6FBB4 + i));
    wr32(g, car + 0x104, rd32(g, 0x6FBCC + i));
    wr32(g, car + 0x108, rd32(g, 0x6FBE4 + i));
    wr32(g, car + 0x10C, rd32(g, 0x6FBFC + i));
  }
}

/* &750DC: rewind the control streams and the race flags. */
static void stream_reset(struct sr *g)
{
  int32_t  sl;
  uint32_t p;
  uint32_t i;
  int32_t  v;

  sl = rd32(g, 0x7503C);
  if (rd32(g, 0x75060) == 0 && rd32(g, 0x75064) == 0 && sl == 2)
  {
    wr32(g, 0x75060, 1);
    wr32(g, 0x75064, 1);
  }
  if (rd32(g, R_LIVE) == 2)
  {
    /* a live race: each human's recording starts empty */
    p = (uint32_t)rd32(g, 0x75090 + (uint32_t)rd32(g, 0x75068) * 4);
    wr8(g, p, 0);
    wr8(g, p + 1, 0xFF);
    wr8(g, p + 2, 0xFF);
    if (sl == 2)
    {
      p = (uint32_t)rd32(g, 0x75090 + (uint32_t)rd32(g, 0x7506C) * 4);
      wr8(g, p, 0);
      wr8(g, p + 1, 0xFF);
      wr8(g, p + 2, 0xFF);
    }
  }
  for (i = 0; i < 6; i++)
  {
    wr32(g, 0x750C0 + i * 4, rd32(g, 0x75090 + i * 4));
    wr32(g, 0x750A8 + i * 4, 0);
  }
  wr32(g, 0x75044, 0xFF);
  wr32(g, 0x75048, 0xFF);
  wr32(g, 0x7505C, 0xFF);
  wr32(g, 0x7504C, 0xFF);
  wr32(g, 0x75050, 0xFF);
  wr32(g, R_FROZEN, 0);
  wr32(g, 0x750D8, 0);
  wr32(g, R_FRAMES, 0);
  wr32(g, 0x751F0, 0);
  v = 0xFF;
  if (rd32(g, 0x75060) == 4)
    v = rd32(g, R_P2_STREAM);
  if (rd32(g, 0x75064) == 4)
    v = rd32(g, R_P1_STREAM);
  wr32(g, 0x75070, v);
}

/* &710F8: set up a race: cars on the grid, streams, track animations,
 * timers, laps and the overlay state. Sounds (&71138-&71178) are M4.
 */
static void race_setup(struct sr *g, int32_t full)
{
  static const uint32_t zero[] =
  {
    0x708E0, 0x708E4, R_R4, R_R5, 0x70B74, 0x70B7C, 0x70B78, 0x70B80,
    0x70B70, R_DIST1, R_DIST2, 0x703E8, 0x71084, 0x71088, 0x7108C,
    0x71090, R_LAPS, R_LAPS + 4, 0x703F4, 0x703F8, R_BEST, R_BEST + 4,
    0x6F04C, 0x6FC58, 0x6FC38, 0x6FC3C, 0x703FC, 0x70400, 0x70404,
    0x70408, 0x70420, 0x70424, R_LAP_TIME, R_LAP_TIME + 4
  };
  size_t i;

  car_reset(g, full, 0xFF);
  wr32(g, R_P1_STREAM, rd32(g, R_P1));
  wr32(g, R_P2_STREAM, rd32(g, R_P2));
  wr32(g, 0x75B0C, 0);
  car_wipe(g);
  stream_reset(g);
  if (rd32(g, 0x710E4) == 1)
  {
    snd_attach(g, rd32(g, 0x70D8C) + 1, "Engine");  /* &710DC */
    snd_attach(g, rd32(g, 0x70D8C) + 3, "Engine");
  }
  snd_stereo(g, rd32(g, 0x70D8C) + 1, -0x5A);
  snd_stereo(g, rd32(g, 0x70D8C) + 3, 0x5A);
  wr32(g, 0x2B4A4, rd32(g, 0x710EC)); /* the track's animation speed */
  wr32(g, 0x2B4A0, 0);   /* &712FC: animation phases */
  wr32(g, 0x2B634, 0);
  wr32(g, 0x2B574, 0);
  wr32(g, 0x2B578, -0x80);
  time_clear(g, 0);
  wr32(g, 0x6ED10, 0);
  wr32(g, 0x5ACBC, rd32(g, (uint32_t)rd32(g, 0x703EC)));
  wr32(g, 0x70410, 3);
  wr32(g, 0x6FC54, rd32(g, 0x7BDD4));
  wr32(g, 0x5ACD0, rd32(g, 0x7BE14));
  wr32(g, 0x5ACD8, rd32(g, 0x7BE18));
  for (i = 0; i < sizeof zero / sizeof zero[0]; i++)
    wr32(g, zero[i], 0);
  wr8(g, 0x70B49, 0);
  wr8(g, 0x70B4D, 0);
  wr8(g, 0x70B48, 0x14);
  wr8(g, 0x70B4C, 0x14);
  wr32(g, 0x701AC, 0xFF);
  wr32(g, 0x701BC, 0xFF);
  wr32(g, 0x701B8, 0xFF);
}

void race_rewind(struct sr *g)
{
  race_setup(g, 0);      /* &71340 */
  wr32(g, R_FROZEN, 1);
  race_run(g, 1, 1, 1);
}

int race_start(struct sr *g)
{
  int32_t m;


  car_wipe(g);
  car_reset(g, 1, 0xFF);
  wr32(g, 0x6FC80, 0);
  m = rd32(g, R_STATE);
  wr32(g, 0x6FB18, m == 3 || m == 4 || m == 5 || m == 10 || m == 11);
  wr32(g, 0x6FCA4, m == 7 || (rd32(g, 0x6FB18) == 1 && rd32(g, 0x7BCD4) == 7));
  wr32(g, 0x5ACE0, rd32(g, 0x6FCA4) == 1);
  wr32(g, 0x6FCC8, m == 1 || m == 2 || m == 6 || m == 7 || m == 8 || m == 9);
  wr32(g, 0x708DC, m == 0 || m == 2);
  wr32(g, 0x5ACA4, 1);
  if (rd32(g, 0x6FC5C) != 0)
    return 0;
  race_setup(g, 1);
  /* &6FDB0-&6FDF8: display bank, palette and buffer flushes (platform) */
  wr32(g, 0x5AD78, 0);
  race_step(g, 0, 0);
  /* &6FE14: the "get ready" text by VDU (&71388) is the platform's */
  if (m == 4)
    return 0;
  return race_resume(g);
}

int race_resume(struct sr *g)
{
  /* &6FE30-&6FEE4: the engine sounds (M4) and the 1.5 s pause on the grid */
  wr32(g, 0x5AD78, 0);
  stream_reset(g);
  /* The start sign's countdown ([&6FCC8], &6FF14-&6FFB0) runs in race_loop,
   * a frame a call.
   */
  if (rd32(g, 0x6FCC8) != 0)
    wr32(g, 0x70414, -1);
  car_reset(g, 0, 0xFF);
  return 1;
}
