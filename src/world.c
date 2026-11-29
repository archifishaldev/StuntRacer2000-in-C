/* world.c -- track world: collision probe and display-list insert */

/* Track world routines from Code: collision probe (&23CB4) and display-list
 * insert (&244E4). Translated from the 1998 build; ARM addresses in comments.
 */
#include <stdio.h>
#include <stdlib.h>

#include "fixmath.h"
#include "mem.h"
#include "model.h"
#include "poly.h"
#include "world.h"

/* Result of one collision handler: type 1 means no hit. */
struct hit
{
  int32_t type;
  int32_t h;
};

/* &28460 family: square of half side a centred on the origin. */
static struct hit h_square(int32_t x, int32_t y, int32_t a, int32_t type)
{
  struct hit r = { 1, 0 };

  x = (int32_t)((uint32_t)x + (uint32_t)a);
  y = (int32_t)((uint32_t)y + (uint32_t)a);
  if (x < 0 || y < 0 || x > 2 * a || y > 2 * a)
    return r;
  r.type = type;
  return r;
}

/* &28938 family: quarter ring. The box limits are tested first, then the
 * centre moves to (cx, cy) and the squared radius must lie in [lo, hi]. A hit
 * needs the probe height in [zlo, zhi] and is ground of height h.
 */
static struct hit h_ring(struct sr *g,
                         int32_t    x,
                         int32_t    y,
                         int32_t    x0,
                         int32_t    x1,
                         int32_t    y0,
                         int32_t    y1,
                         int32_t    cx,
                         int32_t    cy,
                         int32_t    lo,
                         int32_t    hi,
                         int32_t    zlo,
                         int32_t    zhi,
                         int32_t    h)
{
  struct hit r = { 1, 0 };
  int32_t d;
  int32_t z;

  if (x < x0 || x > x1 || y < y0 || y > y1)
    return r;
  x -= cx;
  y -= cy;
  d = (int32_t)((uint32_t)x * (uint32_t)x + (uint32_t)y * (uint32_t)y);
  if (d < lo || d > hi)
    return r;
  z = rd32(g, PROBE_Z);
  if (z < zlo || z > zhi)
    return r;
  r.type = 0;
  r.h = h;
  return r;
}

/* &28DF0 family: flat bar |x| <= ax, |y| <= ay, ground of height h for a
 * probe height in [zlo, zhi].
 */
static struct hit h_bar(struct sr *g,
                        int32_t    x,
                        int32_t    y,
                        int32_t    ax,
                        int32_t    ay,
                        int32_t    zlo,
                        int32_t    zhi,
                        int32_t    h)
{
  struct hit r = { 1, 0 };
  int32_t z;

  if (x < 0)
    x = -x;
  if (y < 0)
    y = -y;
  if (x > ax || y > ay)
    return r;
  z = rd32(g, PROBE_Z);
  if (z < zlo || z > zhi)
    return r;
  r.type = 0;
  r.h = h;
  return r;
}

/* &29450 family: banked ring. Heights come from the table at &26C5C. */
static struct hit h_bank(struct sr *g,
                         int32_t    x,
                         int32_t    y,
                         int32_t    sx,
                         int32_t    sy)
{
  struct hit r = { 1, 0 };
  int32_t d;

  x -= sx * 0x1000;
  y += sy * 0x1000;
  if (sx > 0 ? (x > 0x300 || x < -0x2000) : (x < -0x300 || x > 0x2000))
    return r;
  if (sy > 0 ? (y < -0x300 || y > 0x2000) : (y > 0x300 || y < -0x2000))
    return r;
  x = asr(x + sx * 0x2000, 1);
  y = asr(y - sy * 0x2000, 1);
  d = (int32_t)((uint32_t)x * (uint32_t)x + (uint32_t)y * (uint32_t)y);
  if (d < 0xD24000 || d > 0x1324000)
    return r;
  r.type = -1;
  r.h = rd32(g, 0x26C5Cu + (uint32_t)asr(d - 0xD24000, 12) * 4);
  return r;
}

/* &29B10 family: box with limits (hx, hy, hlim, ptr) stored before the code.
 * The object is solid while [ptr] (the probe height) is at most hlim.
 */
static struct hit h_box(struct sr *g,
                        int32_t    x,
                        int32_t    y,
                        uint32_t   lit,
                        int32_t    type)
{
  struct hit r = { 1, 0 };
  int32_t hx = rd32(g, lit);
  int32_t hy = rd32(g, lit + 4);
  int32_t hlim = rd32(g, lit + 8);
  uint32_t ptr = (uint32_t)rd32(g, lit + 12);

  if (x > hx || x < -hx || y > hy || y < -hy)
    return r;
  if (rd32(g, ptr) > hlim)
    return r;
  r.type = type;
  r.h = hlim;
  return r;
}

/* &296D8 family: kerb or jump of type -30; the height is computed by the caller. */
static int h_jump_in(struct sr *g,
                     int32_t    x,
                     int32_t    y,
                     int32_t    ax,
                     int32_t    ay)
{
  return iabs(x) <= ax && iabs(y) <= ay && rd32(g, PROBE_Z) <= 0x800;
}

/* &28F5C family: half ramp along u (the axis the ramp climbs), sign s the side
 * it lies on, |v| <= a across it and |u| <= b along it.
 */
static struct hit h_ramp(int32_t u,
                         int32_t v,
                         int32_t s,
                         int32_t a,
                         int32_t b,
                         int32_t type,
                         int32_t base)
{
  struct hit r = { 1, 0 };

  if (s > 0 ? u < 0 : u > 0)
    return r;
  if (iabs(v) > a)
    return r;
  if (s > 0 ? u > b : u < -b)
    return r;
  r.type = type;
  r.h = s > 0 ? base - asr(u, 1) : asr(u, 1) + base;
  return r;
}

/* &28550 family: slope |x| <= &300, y in [-b, b], its height interpolated
 * between two vertex heights of the model.
 */
static struct hit h_slope(struct sr *g,
                          int32_t    x,
                          int32_t    y,
                          int32_t    b,
                          int32_t    type,
                          uint32_t   v0,
                          uint32_t   v1,
                          int        shift)
{
  struct hit r = { 1, 0 };
  int32_t lo;

  if (x > 0x300 || x < -0x300)
    return r;
  y = (int32_t)((uint32_t)y + (uint32_t)b);
  if (y < 0 || y > 2 * b)
    return r;
  lo = rd32(g, v1);
  r.type = type;
  r.h = -(lo + asr((int32_t)((uint32_t)(rd32(g, v0) - lo) * (uint32_t)y), shift));
  return r;
}

/* &285D8 family: as h_slope over |y| <= &2000, measured down from v0. */
static struct hit h_slope_down(struct sr *g,
                               int32_t    x,
                               int32_t    y,
                               uint32_t   v0,
                               uint32_t   v1)
{
  struct hit r = { 1, 0 };
  int32_t hi;

  if (x > 0x300 || x < -0x300)
    return r;
  y = (int32_t)((uint32_t)y + 0x2000);
  if (y < 0 || y > 0x4000)
    return r;
  hi = rd32(g, v0);
  r.type = 0;
  r.h = -(hi - asr((int32_t)((uint32_t)(hi - rd32(g, v1)) * (uint32_t)y), 14));
  return r;
}

/* &29234 family: ramp on the y <= 0 side with a steeper top part; t is the
 * threshold (-&800 or -&400).
 */
static struct hit h_ramp2_neg(int32_t x, int32_t y, int32_t t, int32_t type)
{
  struct hit r = { 1, 0 };

  if (y > 0 || iabs(x) > 0x300 || y < 2 * t)
    return r;
  r.type = type;
  r.h = y <= t ? asr(y, 1) - t : (int32_t)((uint32_t)(y - t) << 1) - t / 2;
  return r;
}

/* &292E4 family: the y >= 0 mirror of h_ramp2_neg, t = &800 or &400. */
static struct hit h_ramp2_pos(int32_t x, int32_t y, int32_t t, int32_t type)
{
  struct hit r = { 1, 0 };

  if (y < 0 || iabs(x) > 0x300 || y > 2 * t)
    return r;
  r.type = type;
  r.h = y >= t ? t - asr(y, 1) : t / 2 - (int32_t)((uint32_t)(y - t) << 1);
  return r;
}

/* &2B0E0 and &2B12C: a mound, |x| <= &400, |y| <= &300; u and v are measured
 * from the low corner.
 */
static struct hit h_mound(int32_t u, int32_t v)
{
  struct hit r = { 1, 0 };
  int32_t h;

  r.type = -15;
  h = asr(u, 1);
  r.h = h + arc_div((int32_t)((uint32_t)v * (uint32_t)h), 0x300);
  return r;
}

/* &2A538 and &2B264: a surface given as n + 1 rows of 6 words, step bytes
 * apart: x, y, -height. The row holds when y lies between its y and the next
 * row's (next bytes away) and x in [x + xlo, x + xhi]. The first row skips the
 * lower y test if open_first, the last skips the upper one if open_last. The
 * height runs linearly to the next row's, and a hit needs the probe height
 * within dz of it.
 */
static struct hit h_rows(struct sr *g,
                         int32_t    x,
                         int32_t    y,
                         uint32_t   row,
                         int32_t    step,
                         int32_t    n,
                         int32_t    next,
                         int32_t    xlo,
                         int32_t    xhi,
                         int        open_first,
                         int        open_last,
                         int32_t    type,
                         int32_t    dz)
{
  struct hit r = { 1, 0 };
  int32_t  i;
  uint32_t nr;
  int32_t  q;

  for (i = n; i >= 0; i--, row += (uint32_t)step)
  {
    nr = row + (uint32_t)next;
    if (!(open_last && i == 0) && y > rd32(g, nr + 4))
      continue;
    if (!(open_first && i == n) && y < rd32(g, row + 4))
      continue;
    if (x < rd32(g, row) + xlo || x > rd32(g, row) + xhi)
      continue;
    q = arc_div((int32_t)((uint32_t)(rd32(g, nr + 8) - rd32(g, row + 8)) << 10), rd32(g, row + 4) - rd32(g, nr + 4));
    r.h = -rd32(g, row + 8) + asr((int32_t)((uint32_t)(y - rd32(g, row + 4)) * (uint32_t)q), 10);
    r.type = iabs(rd32(g, PROBE_Z) - r.h) > dz ? 1 : type;
    return r;
  }
  return r;
}

static struct hit handler(struct sr *g,
                          uint32_t   addr,
                          int32_t    x,
                          int32_t    y,
                          uint32_t   model)
{
  struct hit r = { 1, 0 };

  switch (addr)
  {
  case 0x23C94:
    return r;
  case 0x26A24:
    return h_square(x, y, 0x300, -18);
  case 0x26A54:   /* &26A54-&26BD4: nine squares of types -19 to -27 */
  case 0x26A84:
  case 0x26AB4:
  case 0x26AE4:
  case 0x26B14:
  case 0x26B44:
  case 0x26B74:
  case 0x26BA4:
  case 0x26BD4:
    return h_square(x, y, 0x300, -19 - (int32_t)((addr - 0x26A54) / 0x30));
  case 0x26C04:
    return h_square(x, y, 0x300, -28);
  case 0x284F0:
    return h_square(x, y, 0x400, -6);
  case 0x28520:
    return h_square(x, y, 0x200, -2);
  case 0x29FFC:   /* only while [&3CA60] >= -&80 */
    if (rd32(g, 0x3CA60) < -0x80)
      return r;
    return h_square(x, y, 0x400, -7);
  case 0x28550:
    return h_slope(g, x, y, 0x200, 0, model + 0x80, model + 0x68, 10);
  case 0x28594:
    return h_slope(g, x, y, 0x800, 0, model + 0x80, model + 0x68, 12);
  case 0x28660:
    return h_slope(g, x, y, 0x1000, 0, model + 0x80, model + 0x68, 13);
  case 0x286A4:
    return h_slope(g, x, y, 0x1000, -50, model + 0x80, model + 0x68, 13);
  case 0x285D8:
    return h_slope_down(g, x, y, model + 0x38, model + 0x5C);
  case 0x2861C:
    return h_slope_down(g, x, y, model + 0x5C, model + 0x38);
  case 0x286EC:   /* the underside, hit from below */
    if (rd32(g, PROBE_Z) > -0x400 || x > 0x300 || x < -0x300)
      return r;
    y = (int32_t)((uint32_t)y + 0x2000);
    if (y < 0 || y > 0x4000)
      return r;
    r.type = 0;
    r.h = -0x801;
    return r;
  case 0x28460:
    return h_square(x, y, 0x400, -3);
  case 0x28490:
    return h_square(x, y, 0x400, -4);
  case 0x284C0:
    return h_square(x, y, 0x400, -5);
  case 0x28938:
    return h_ring(g, x, y, -0x2000, 0x300, -0x300, 0x2000, -0x2000, 0x2000, 0x3490000, 0x4C90000, -0x400, 0x400, 0);
  case 0x289B8:
    return h_ring(g, x, y, -0x300, 0x2000, -0x300, 0x2000, 0x2000, 0x2000, 0x3490000, 0x4C90000, -0x400, 0x400, 0);
  case 0x28A38:
    return h_ring(g, x, y, -0x300, 0x2000, -0x2000, 0x300, 0x2000, -0x2000, 0x3490000, 0x4C90000, -0x400, 0x400, 0);
  case 0x28BB8:
    return h_ring(g, x, y, -0x300, 0x4000, -0x300, 0x4000, 0x4000, 0x4000, 0xE890000, 0x11890000, -0x400, 0x400, 0);
  case 0x28C38:
    return h_ring(g, x, y, -0x300, 0x4000, -0x4000, 0x300, 0x4000, -0x4000, 0xE890000, 0x11890000, -0x400, 0x400, 0);
  case 0x28DF0:
    return h_bar(g, x, y, 0x1000, 0x300, -0x400, 0x400, 0);
  case 0x28EA8:
    return h_bar(g, x, y, 0x300, 0x800, -0x400, 0x400, 0);
  case 0x2A048:
    return h_bar(g, x, y, 0x2000, 0x300, -0x400, 0x400, 0);
  case 0x2A0A4:
    return h_bar(g, x, y, 0x300, 0x2000, -0x400, 0x400, 0);
  case 0x2906C:   /* ramp half, y >= 0 */
    if (y < 0 || iabs(x) > 0x300 || y > 0x800)
      return r;
    r.type = -15;
    r.h = 0x400 - asr(y, 1);
    return r;
  case 0x290F4:   /* ramp half, y <= 0 */
    if (y > 0 || iabs(x) > 0x300 || y < -0x800)
      return r;
    r.type = -15;
    r.h = asr(y, 1) + 0x400;
    return r;
  case 0x29450:
    return h_bank(g, x, y, 1, 1);
  case 0x294D4:
    return h_bank(g, x, y, -1, 1);
  case 0x29558:
    return h_bank(g, x, y, -1, -1);
  case 0x295DC:
    return h_bank(g, x, y, 1, -1);
  case 0x296D8:
    if (!h_jump_in(g, x, y, 0x1000, 0x300))
      return r;
    r.type = -30;
    r.h = asr((int32_t)((uint32_t)(x + 0x1000) * (uint32_t)(0x300 - y)), 13);
    return r;
  case 0x2993C:
    if (!h_jump_in(g, x, y, 0x1000, 0x300))
      return r;
    r.type = -30;
    r.h = asr((int32_t)((uint32_t)(x + 0x1000) * (uint32_t)(y + 0x300)), 13);
    return r;
  case 0x299BC:
    if (!h_jump_in(g, x, y, 0x300, 0x1000))
      return r;
    r.type = -30;
    r.h = asr((int32_t)((uint32_t)(y + 0x1000) * (uint32_t)(x + 0x300)), 13);
    return r;
  case 0x2A320:
    if (!h_jump_in(g, x, y, 0x300, 0x800))
      return r;
    r.type = -30;
    r.h = x + 0x300;
    return r;
  case 0x2A470:
    if (!h_jump_in(g, x, y, 0x800, 0x300))
      return r;
    r.type = -30;
    r.h = y + 0x300;
    return r;
  case 0x29A70:
    if (iabs(x) > 0x400 || iabs(y) > 0x300)
      return r;
    r.type = -29;
    r.h = asr(0x400 - iabs(x), 2);
    return r;
  case 0x28738:
    return h_ring(g, x, y, -0x1000, 0x300, -0x300, 0x1000, -0x1000, 0x1000, 0xA90000, 0x1690000, -0x400, 0x400, 0);
  case 0x287B8:
    return h_ring(g, x, y, -0x300, 0x1000, -0x300, 0x1000, 0x1000, 0x1000, 0xA90000, 0x1690000, -0x400, 0x400, 0);
  case 0x28838:
    return h_ring(g, x, y, -0x300, 0x1000, -0x1000, 0x300, 0x1000, -0x1000, 0xA90000, 0x1690000, -0x400, 0x400, 0);
  case 0x288B8:
    return h_ring(g, x, y, -0x1000, 0x300, -0x1000, 0x300, -0x1000, -0x1000, 0xA90000, 0x1690000, -0x400, 0x400, 0);
  case 0x28AB8:
    return h_ring(g, x, y, -0x2000, 0x300, -0x2000, 0x300, -0x2000, -0x2000, 0x3490000, 0x4C90000, -0x400, 0x400, 0);
  case 0x28B38:
    return h_ring(g, x, y, -0x4000, 0x300, -0x300, 0x4000, -0x4000, 0x4000, 0xE890000, 0x11890000, -0x400, 0x400, 0);
  case 0x28CB8:
    return h_ring(g, x, y, -0x4000, 0x300, -0x4000, 0x300, -0x4000, -0x4000, 0xE890000, 0x11890000, -0x400, 0x400, 0);
  case 0x29D4C:
    return h_ring(g, x, y, -0x4000, 0x300, -0x300, 0x4000, -0x4000, 0x4000, 0xE890000, 0x11890000, 0x1C00, 0x2400, 0x2000);
  case 0x29DCC:
    return h_ring(g, x, y, -0x300, 0x4000, -0x300, 0x4000, 0x4000, 0x4000, 0xE890000, 0x11890000, 0x1C00, 0x2400, 0x2000);
  case 0x29E4C:
    return h_ring(g, x, y, -0x300, 0x4000, -0x4000, 0x300, 0x4000, -0x4000, 0xE890000, 0x11890000, 0x1C00, 0x2400, 0x2000);
  case 0x29ECC:
    return h_ring(g, x, y, -0x4000, 0x300, -0x4000, 0x300, -0x4000, -0x4000, 0xE890000, 0x11890000, 0x1C00, 0x2400, 0x2000);
  case 0x2ADE0:
    return h_ring(g, x, y, -0x4000, 0x300, -0x300, 0x4000, -0x4000, 0x4000, 0xE890000, 0x11890000, 0x7C00, 0x8400, 0x8000);
  case 0x2AE60:
    return h_ring(g, x, y, -0x300, 0x4000, -0x300, 0x4000, 0x4000, 0x4000, 0xE890000, 0x11890000, 0x7C00, 0x8400, 0x8000);
  case 0x2AF60:
    return h_ring(g, x, y, -0x4000, 0x300, -0x4000, 0x300, -0x4000, -0x4000, 0xE890000, 0x11890000, 0x7C00, 0x8400, 0x8000);
  case 0x28D38:
    return h_bar(g, x, y, 0x400, 0x300, -0x400, 0x400, 0);
  case 0x28D94:
    return h_bar(g, x, y, 0x800, 0x300, -0x400, 0x400, 0);
  case 0x28E4C:
    return h_bar(g, x, y, 0x300, 0x400, -0x400, 0x400, 0);
  case 0x28F04:
    return h_bar(g, x, y, 0x300, 0x1000, -0x400, 0x400, 0);
  case 0x2A15C:
    return h_bar(g, x, y, 0x300, 0x2000, -0x400, 0x400, 0);
  case 0x2A100:
    return h_bar(g, x, y, 0x2000, 0x300, -0x400, 0x400, 0);
  case 0x2AFE0:
    return h_bar(g, x, y, 0x300, 0x2000, 0x7C00, 0x8400, 0x8000);
  case 0x2AEE0:
    return h_ring(g, x, y, -0x300, 0x4000, -0x4000, 0x300, 0x4000, -0x4000, 0xE890000, 0x11890000, 0x7C00, 0x8400, 0x8000);
  case 0x2A2C4:
    return h_bar(g, x, y, 0x2000, 0x2000, -0x400, 0x400, 0);
  case 0x29F4C:
    return h_bar(g, x, y, 0x300, 0x2000, 0x1C00, 0x2400, 0x2000);
  case 0x29FA8:
    return h_bar(g, x, y, 0x2000, 0x300, 0x1C00, 0x2400, 0x2000);
  case 0x2A20C:
    return h_bar(g, x, y, 0x2000, 0x300, 0x400, 0xC00, 0x800);
  case 0x2A268:
    return h_bar(g, x, y, 0x300, 0x2000, 0x400, 0xC00, 0x800);
  case 0x2B03C:
    return h_bar(g, x, y, 0x2000, 0x300, 0x7C00, 0x8400, 0x8000);
  case 0x28F5C:
    return h_ramp(y, x, 1, 0x300, 0x1000, -14, 0x800);
  case 0x28FA0:
    return h_ramp(x, y, 1, 0x300, 0x1000, -14, 0x800);
  case 0x28FE4:
    return h_ramp(y, x, -1, 0x300, 0x1000, -14, 0x800);
  case 0x29028:
    return h_ramp(x, y, -1, 0x300, 0x1000, -14, 0x800);
  case 0x290B0:
    return h_ramp(x, y, 1, 0x300, 0x800, -15, 0x400);
  case 0x29138:
    return h_ramp(x, y, -1, 0x300, 0x800, -15, 0x400);
  case 0x29234:
    return h_ramp2_neg(x, y, -0x800, -16);
  case 0x2939C:
    return h_ramp2_neg(x, y, -0x400, -17);
  case 0x292E4:   /* the y >= 0 side of &2939C */
    return h_ramp2_pos(x, y, 0x400, -17);
  case 0x2917C:
    return h_ramp2_pos(x, y, 0x800, -16);
  case 0x291D8:   /* along x */
    return h_ramp2_pos(y, x, 0x800, -16);
  case 0x2928C:
    return h_ramp2_neg(y, x, -0x800, -16);
  case 0x29340:
    return h_ramp2_pos(y, x, 0x400, -17);
  case 0x293F4:
    return h_ramp2_neg(y, x, -0x400, -17);
  case 0x29660:
    if (!h_jump_in(g, x, y, 0x300, 0x1000))
      return r;
    r.type = -30;
    r.h = asr((int32_t)((uint32_t)(0x1000 - y) * (uint32_t)(x + 0x300)), 13);
    return r;
  case 0x29754:
    if (!h_jump_in(g, x, y, 0x1000, 0x300))
      return r;
    r.type = -30;
    r.h = asr((int32_t)((uint32_t)(0x1000 - x) * (uint32_t)(0x300 - y)), 13);
    return r;
  case 0x297D4:
    if (!h_jump_in(g, x, y, 0x300, 0x1000))
      return r;
    r.type = -30;
    r.h = asr((int32_t)((uint32_t)(0x1000 - y) * (uint32_t)(0x300 - x)), 13);
    return r;
  case 0x29848:
    if (!h_jump_in(g, x, y, 0x300, 0x1000))
      return r;
    r.type = -30;
    r.h = asr((int32_t)((uint32_t)(y + 0x1000) * (uint32_t)(0x300 - x)), 13);
    return r;
  case 0x298B8:
    if (!h_jump_in(g, x, y, 0x1000, 0x300))
      return r;
    r.type = -30;
    r.h = asr((int32_t)((uint32_t)(0x1000 - x) * (uint32_t)(y + 0x300)), 13);
    return r;
  case 0x2A390:
    if (!h_jump_in(g, x, y, 0x800, 0x300))
      return r;
    r.type = -30;
    r.h = 0x300 - y;
    return r;
  case 0x2A408:
    if (!h_jump_in(g, x, y, 0x300, 0x800))
      return r;
    r.type = -30;
    r.h = 0x300 - x;
    return r;
  case 0x29A2C:
    if (iabs(x) > 0x300 || iabs(y) > 0x400)
      return r;
    r.type = -29;
    r.h = asr(0x400 - iabs(y), 2);
    return r;
  case 0x2B0E0:
    if (x > 0x400 || x < -0x400 || y > 0x300 || y < -0x300)
      return r;
    return h_mound(x + 0x400, y + 0x300);
  case 0x2B12C:
    if (x > 0x400 || x < -0x400 || y > 0x300 || y < -0x300)
      return r;
    return h_mound(iabs(x - 0x400), iabs(y - 0x300));
  case 0x2B308:   /* a platform at &2000 with chamfered ends */
    if (x > 0x1000 || x < -0x1000 || y > 0x1000 || y < -0x1000 || rd32(g, PROBE_Z) < 0x1C00)
      return r;
    y = iabs(y) - 0x800;
    if (y < 0)
      y = 0;
    if (iabs(x) + y > 0x1000)
      return r;
    r.type = 0;
    r.h = 0x2000;
    return r;
  case 0x2A4EC:   /* a banked curve, rows at &3EB14 */
    if (x > 0x1400 || x < -0x1400 || y > 0x2800 || y < -0x2800)
      return r;
    if (rd32(g, PROBE_Z) <= 0x2000)
      return y >= 0 ? h_rows(g, x, y, 0x3EB14, 0x18, 4, 0x18, -0x200, 0x800, 0, 1, -10, 0xC00)
             : h_rows(g, x, y, 0x3EC7C, 0x18, 4, 0x18, -0x200, 0x800, 1, 0, -10, 0xC00);
    return y <= 0 ? h_rows(g, x, y, 0x3EC7C, -0x18, 4, -0x18, 0, 0x800, 1, 0, -8, 0xC00)
           : h_rows(g, x, y, 0x3EC04, -0x18, 4, -0x18, -0x200, 0x800, 0, 1, -8, 0xC00);
  case 0x2B230:   /* rows at &42860 */
    if (x > 0x300 || x < -0x300 || y > 0x2800 || y < -0x2800)
      return r;
    return h_rows(g, x, y, 0x42860, 0x18, 0x13, 0x18, 0, 0x600, 0, 0, 0, 0x800);
  case 0x29B10:
  case 0x29B64:
  case 0x29C0C:
  case 0x29C60:
  case 0x2A1BC:
  case 0x2AC94:
  case 0x2ACE8:
  case 0x2AD90:
  case 0x29BB8:
  case 0x29CB4:
  case 0x2AB30:
  case 0x2AD3C:
  case 0x2B190:
  case 0x2A83C:   /* &2A83C-&2AADC: nine boxes &54 apart */
  case 0x2A890:
  case 0x2A8E4:
  case 0x2A938:
  case 0x2A98C:
  case 0x2A9E0:
  case 0x2AA34:
  case 0x2AA88:
  case 0x2AADC:
  case 0x2B1E4:
    return h_box(g, x, y, addr - 0x10, -13);
  case 0x2B09C:
    return h_box(g, x, y, addr - 0x10, -51);
  case 0x2B404:   /* Killer's boxes */
    return h_box(g, x, y, addr - 0x10, -11);
  case 0x2B458:
    return h_box(g, x, y, addr - 0x10, -12);
  case 0x29AB8:   /* entry is the literal &23CA0 (a harmless ANDEQ) */
  case 0x2A1B8:
    return h_box(g, x, y, addr - 0xC, -13);
  case 0x2AB8C:   /* box with a hole (ix, iy) at addr - 8 */
  case 0x2AC14:
  case 0x2B384:
    if (x > rd32(g, addr - 0x18) || x < -rd32(g, addr - 0x18) ||
        y > rd32(g, addr - 0x14) || y < -rd32(g, addr - 0x14))
      return r;
    if (x <= rd32(g, addr - 8) && x >= -rd32(g, addr - 8) &&
        y <= rd32(g, addr - 4) && y >= -rd32(g, addr - 4))
      return r;
    if (rd32(g, (uint32_t)rd32(g, addr - 0xC)) > rd32(g, addr - 0x10))
      return r;
    r.type = -13;
    r.h = rd32(g, addr - 0x10);
    return r;
  default:
    fprintf(stderr, "world_probe: no translation for handler &%X\n", (unsigned)addr);
    abort();
  }
}

/* Search one grid level for the cell under (x, y). Returns the first record
 * address (0 if none) and sets *count to the record count minus one.
 */
static uint32_t grid_cell(struct sr *g,
                          uint32_t   hdr,
                          int32_t    x,
                          int32_t    y,
                          int        add,
                          int        shift,
                          int32_t   *count)
{
  uint32_t u;
  uint32_t v;
  int32_t  w;
  int32_t  cell;

  u = (uint32_t)x + (uint32_t)(add ? rd32(g, hdr - 0xC) : -rd32(g, hdr - 0xC));
  v = (uint32_t)y + (uint32_t)(add ? rd32(g, hdr - 8) : -rd32(g, hdr - 8));
  if ((int32_t)u < 0 || (int32_t)v < 0)
    return 0;
  w = rd32(g, hdr - 0x14);
  u >>= shift;
  if ((int32_t)u >= w)
    return 0;
  v >>= shift;
  if ((int32_t)v >= rd32(g, hdr - 0x10))
    return 0;
  cell = rd32(g, hdr + ((uint32_t)w * v + u) * 4);
  *count = cell & 0xFF;
  return TRACK + (uint32_t)asr(cell, 8);
}

/* Run the handlers of every record in a cell. Returns 1 on a hit. */
static int probe_cell(struct sr *g,
                      uint32_t   rec,
                      int32_t    count,
                      int32_t    x,
                      int32_t    y)
{
  uint32_t model;
  struct hit r;

  for (; count >= 0; count--, rec += 20)
  {
    model = (uint32_t)rd32(g, MODELS + (uint32_t)rd32(g, rec + 12) * 4);
    r = handler(g, (uint32_t)rd32(g, model + 0x14), x - rd32(g, rec), y - rd32(g, rec + 4), model);
    wr32(g, PROBE_N, rd32(g, PROBE_N) + 1);
    if (r.type != 1)
    {
      wr32(g, PROBE_TYPE, r.type);
      wr32(g, PROBE_H, r.h);
      return 1;
    }
  }
  return 0;
}

/* &23CB4: find what lies under (x, y) at height z. Searches the 3x3 cells of
 * the fine grid (&2000 units) and the coarse grid (&4000 units) around the
 * point, stopping at the first object whose handler reports a hit.
 */
void world_probe(struct sr *g, int32_t x, int32_t y, int32_t z)
{
  int32_t  fp;
  int32_t  ip;
  int32_t  count;
  uint32_t rec;

  wr32(g, PROBE_Z, -z);
  wr32(g, PROBE_TYPE, 1);
  wr32(g, PROBE_H, (asr(x, 8) ^ asr(y, 8)) & 31);
  wr32(g, PROBE_N, 1);
  fp = 0;
  ip = 0;
  do
  {
    count = 0;
    rec = grid_cell(g, TRACK + 0x2800, x + fp, y + ip, 0, 13, &count);
    if (rec != 0 && probe_cell(g, rec, count, x, y))
      return;
    rec = grid_cell(g, TRACK + 0x5000, x + 2 * fp, y + 2 * ip, 1, 14, &count);
    if (rec != 0 && probe_cell(g, rec, count, x, y))
      return;
    fp -= 0x2000; /* &23E7C: next of the 9 offsets */
    if (fp < -0x2000)
    {
      ip -= 0x2000;
      fp = 0x2000;
    }
    if (ip < -0x2000)
      ip = 0x2000;
  }
  while (fp != 0 || ip != 0);
}

/* &25530: rotation matrix for angles [&255C4], [&255C8], [&255CC] into &25594. */
static void insert_matrix(struct sr *g)
{
  uint32_t out;
  uint32_t a;
  int      i;

  out = 0x25594;
  for (i = 0; i < 3; i++)
  {
    a = (uint32_t)rd32(g, 0x255C4u + (uint32_t)i * 4);
    wr32(g, out, rd32(g, COS + a));
    wr32(g, out + 4, rd32(g, COS + a + 0x5A0));
    wr32(g, out + 8, rd32(g, SIN + a));
    wr32(g, out + 12, rd32(g, SIN + a + 0x5A0));
    out += 16;
  }
}

static int32_t m12(int32_t a, int32_t b)
{
  return asr((int32_t)((uint32_t)a * (uint32_t)b), 12);
}

/* Copy model src to dst, rotating its vertices by the matrix at &25594.
 * Returns the end of the copy. flat zeroes the height (shadows).
 */
static uint32_t copy_model(struct sr *g,
                           uint32_t   src,
                           uint32_t   dst,
                           int        flat)
{
  int32_t  n;
  int32_t  v0;
  int32_t  v1;
  int32_t  v2;
  int32_t  a;
  int32_t  b;
  int32_t  c;
  int32_t  z;
  uint32_t m;
  int      i;

  n = rd32(g, src + 8);
  for (i = 0; i < 12; i++)
    wr32(g, dst + (uint32_t)i * 4, rd32(g, src + (uint32_t)i * 4));
  src += 48;
  dst += 48;
  m = 0x25594;
  for (; n >= 0; n--, src += 12, dst += 12)
  {
    v0 = rd32(g, src);
    v1 = rd32(g, src + 4);
    v2 = rd32(g, src + 8);
    a = m12(v0, rd32(g, m + 12)) + m12(v2, rd32(g, m + 8));
    b = m12(v2, rd32(g, m)) + m12(v0, rd32(g, m + 4));
    c = m12(v1, rd32(g, m + 28)) + m12(b, rd32(g, m + 24));
    z = m12(b, rd32(g, m + 16)) + m12(v1, rd32(g, m + 20));
    wr32(g, dst + 4, m12(c, rd32(g, m + 32)) + m12(a, rd32(g, m + 36)));
    wr32(g, dst, m12(a, rd32(g, m + 44)) + m12(c, rd32(g, m + 40)));
    wr32(g, dst + 8, flat ? 0 : z);
  }
  return dst;
}

/* Point the next model slot at dst. */
static void model_slot(struct sr *g, uint32_t dst)
{
  int32_t k;

  k = rd32(g, 0x2439C);
  wr32(g, MODELS + (uint32_t)k * 4, (int32_t)dst);
  wr32(g, 0x2439C, k + 1);
}

static void add_record(struct sr *g, int32_t x, int32_t y, int32_t z)
{
  int32_t  n;
  uint32_t r;

  n = rd32(g, 0x249AC) + 1;
  wr32(g, 0x249AC, n);
  r = TRACK + (uint32_t)n * 20;
  wr32(g, r, x);
  wr32(g, r + 4, y);
  wr32(g, r + 8, z);
  wr32(g, r + 12, rd32(g, 0x2439C) - 1);
}

/* &244E4: add a rotated copy of model `type` at (x, y, z) to the frame's
 * object list, plus a shadow for types 0-2 above the ground. a0..a2 are angles
 * as table offsets; d1..d3 distances choosing the far model. ret is the
 * caller's return address, which the original keeps in &243A8.
 */
void world_insert(struct sr *g,
                  int32_t    a0,
                  int32_t    a1,
                  int32_t    a2,
                  int32_t    x,
                  int32_t    y,
                  int32_t    z,
                  int32_t    d1,
                  int32_t    d2,
                  int32_t    d3,
                  int32_t    type,
                  uint32_t   ret)
{
  int32_t  lim;
  int32_t  far;
  uint32_t src;
  uint32_t dst;

  if (rd32(g, 0x249AC) >= 0x1F4)
    return;
  wr32(g, 0x2437C, z);
  wr32(g, 0x243A8, (int32_t)ret);
  lim = (type == 4 || type == 5) ? 0x800000 : 0x400000;
  far = d1;
  if (far < d2)
    far = d2;
  if (far < d3)
    far = d3;
  wr32(g, 0x2438C, type);
  wr32(g, 0x24390, far <= lim ? type : far);
  wr32(g, 0x243AC, far <= lim ? 1 : 2);
  wr32(g, 0x255C4, a2);
  wr32(g, 0x255C8, a1);
  wr32(g, 0x255CC, a0);
  insert_matrix(g);

  src = (uint32_t)rd32(g, 0x243B4u + (uint32_t)rd32(g, 0x24390) * 4);
  model_slot(g, (uint32_t)rd32(g, 0x24394));
  dst = copy_model(g, src, (uint32_t)rd32(g, 0x24394), 0);
  if (dst >= 0x4A74C)   /* &24360: display list full */
  {
    wr32(g, 0x2439C, rd32(g, 0x2439C) - 1);
    return;
  }
  wr32(g, 0x24394, (int32_t)dst);
  add_record(g, x, y, z);
  if (type >= 3 || rd32(g, 0x2437C) > 0)
    return;

  src = (uint32_t)rd32(g, 0x24480u + (uint32_t)type * 4);
  model_slot(g, (uint32_t)rd32(g, 0x24394));
  dst = copy_model(g, src, (uint32_t)rd32(g, 0x24394), 1);
  wr32(g, 0x24394, (int32_t)dst);
  add_record(g, x, y, 0);
}

/* &29D2C: show frame `frame` (0-10) of animated object `slot`: copy its model
 * pointer from the table at &29CF8 into the model table at [&29D28].
 */
static void anim_frame(struct sr *g, int32_t frame, int32_t slot)
{
  wr32(g, (uint32_t)rd32(g, 0x29D28) + (uint32_t)slot * 4, rd32(g, 0x29CF8u + (uint32_t)frame * 4));
}

/* The wave height used by &2B4B0: positive halves, negative grow by half. */
static int32_t wave(int32_t v)
{
  return (v > 0 ? asr(v, 1) : v + asr(v, 1)) - 0x800;
}

/* &2B4B0: animated object 3. Twenty-one segments of the model data at
 * [&2B4A8] take their heights from the cosine table, from the phase [&2B4A0],
 * which moves by [&2B4A4] a frame.
 */
static void anim_wave(struct sr *g)
{
  int32_t  a;
  uint32_t sl;
  uint32_t fp;
  int32_t  sb;
  int32_t  ip;
  int32_t  h;

  a = rd32(g, 0x2B4A0) + rd32(g, 0x2B4A4);
  if (a < 0)
    a += 0x1680;
  if (a > 0x1680)
    a -= 0x1680;
  wr32(g, 0x2B4A0, a);
  sl = (uint32_t)rd32(g, 0x2B4A8);
  fp = (uint32_t)rd32(g, 0x2B4AC);
  sb = rd32(g, 0x2B49C);
  for (ip = 0x13; ip >= 0; ip--)
  {
    h = wave(rd32(g, fp + (uint32_t)a));
    wr32(g, sl + 0x80, h);
    wr32(g, sl + 0x8C, h);
    a -= sb;
    if (a < 0)
      a += 0x1680;
    h = wave(rd32(g, fp + (uint32_t)a));
    wr32(g, sl + 0x68, h);
    wr32(g, sl + 0x74, h);
    sl += 0xC0;
  }
  h = wave(rd32(g, fp + (uint32_t)rd32(g, 0x2B4A0)));
  wr32(g, sl + 0x68, h);
  wr32(g, sl + 0x74, h);
  sl += 0xC0;
  wr32(g, sl + 0x80, h);
  wr32(g, sl + 0x8C, h);
  a = asr(rd32(g, 0x2B4A0), 9);
  anim_frame(g, a > 10 ? 10 : a, 3);
}

/* &2B594: animated object 2. The height [&2B574] of the model data at
 * [&2B57C] moves by [&2B578] a frame, which turns at 0 and -&1400.
 */
static void anim_ramp(struct sr *g)
{
  int32_t  a;
  int32_t  v;
  uint32_t m;

  a = rd32(g, 0x2B574) + rd32(g, 0x2B578);
  v = rd32(g, 0x2B578);
  if (a >= 0)
    v = -0x100;
  if (a <= -0x1400)
    v = 0x400;
  wr32(g, 0x2B574, a);
  wr32(g, 0x2B578, v);
  m = (uint32_t)rd32(g, 0x2B57C);
  wr32(g, m + 0x28, a);
  wr32(g, m + 0x34, a);
  wr32(g, m + 0x40, a);
  wr32(g, m + 0x4C, a);
  a -= 0x800;
  wr32(g, m + 0x58, a);
  wr32(g, m + 0x64, a);
  wr32(g, m + 0x70, a);
  wr32(g, m + 0x7C, a);
  a += 0x500;
  wr32(g, m + 0x88, a);
  wr32(g, m + 0x94, a);
  a -= 0x200;
  wr32(g, m + 0xA0, a);
  wr32(g, m + 0xAC, a);
  if (rd32(g, 0x2B578) > 0)
  {
    a = 0;
  }
  else
  {
    a = asr(rd32(g, 0x2B574) + 0x1400, 9) + 1;
    if (a > 10)
      a = 10;
  }
  anim_frame(g, a, 2);
}

/* &2B64C: animated object 1. The model data at [&2B63C] follows the sine
 * table from the phase [&2B634], which falls by &28 a frame.
 */
static void anim_bridge(struct sr *g)
{
  int32_t  a;
  int32_t  h;
  uint32_t m;

  a = rd32(g, 0x2B634) - 0x28;
  if (a < 0)
    a += 0x1680;
  wr32(g, 0x2B634, a);
  h = (int32_t)((uint32_t)rd32(g, (uint32_t)rd32(g, 0x2B638) + ((uint32_t)a & ~3u)) << 3) - 0x4000;
  if (h > 0)
    h = 0;
  m = (uint32_t)rd32(g, 0x2B63C);
  wr32(g, m + 0x70, h);
  wr32(g, m + 0x7C, h);
  if (h < -0x8000)
    h = -0x8001;
  wr32(g, m + 0x58, h);
  wr32(g, m + 0x64, h);
  a = rd32(g, 0x2B634) - 0x1E0;
  if (a < 0 || a > 0x780)
  {
    a = 0;
  }
  else
  {
    a = asr(a, 7) - asr(a, 9);
    if (a > 10)
      a = 10;
  }
  anim_frame(g, a, 1);
}

void world_animate(struct sr *g)
{
  anim_wave(g);
  anim_bridge(g);
  anim_ramp(g);
}

/* &25B74: the plan; points go to &4AFF8 (index 1 on, 8 bytes each from
 * &4AFF0) and each face's polygon is built at &4A764.
 */
void world_map(struct sr *g,
               int32_t    r0,
               int32_t    zoom,
               int32_t    x0,
               int32_t    y0,
               int32_t    marker,
               int32_t    small)
{
  int32_t  n;
  uint32_t obj;
  uint32_t m;
  int32_t  faces;
  int32_t  verts;
  int32_t  ox;
  int32_t  oy;
  uint32_t v;
  uint32_t out;
  int32_t  h;
  uint32_t a;
  uint32_t b;
  int32_t  colour;
  uint32_t pts;
  int32_t  k;
  int32_t  px;
  int32_t  py;
  int      i;
  uint32_t idx;

  wr32(g, 0x25B58, zoom);
  wr32(g, 0x25B5C, x0);
  wr32(g, 0x25B60, y0);
  wr32(g, 0x25B64, marker);
  wr32(g, 0x25B70, small);
  wr32(g, 0x25E20, r0);
  n = rd32(g, 0x249B0);
  obj = TRACK;
  do
  {
    m = (uint32_t)rd32(g, MODELS + (uint32_t)rd32(g, obj + 12) * 4);
    faces = rd32(g, m + 4);
    verts = rd32(g, m + 8);
    if (rd32(g, m) > 0x1000)
    {
      ox = rd32(g, obj) + rd32(g, m + 0x28) - x0;
      oy = rd32(g, obj + 4) + rd32(g, m + 0x2C) - y0;
      v = m + 0x30;
      if (marker != 0)
      {
        wr32(g, 0x25B68, ~(ox >> zoom));
        wr32(g, 0x25B6C, oy >> zoom);
      }
      out = 0x4AFF8;
      do    /* &25C10 */
      {
        h = rd32(g, v + 8) >> zoom;
        wr32(g, out, ~((rd32(g, v) + ox) >> zoom) + (h >> 3));
        wr32(g, out + 4, ((rd32(g, v + 4) + oy) >> zoom) + (h >> 3));
        out += 8;
        v += 12;
      }
      while (--verts >= 0);
      do    /* &25C44: up to 8 point indices in two words, 0 or above &E6 ending them */
      {
        a = (uint32_t)rd32(g, v);
        b = (uint32_t)rd32(g, v + 4);
        colour = rd32(g, v + 8) & 0xFF;
        k = rd32(g, v + 12);
        v += 16;
        if (k <= 0x1000)
          continue;
        pts = 0x4A764;
        px = rd32(g, 0x4AFF0 + (a & 0xFF) * 8);
        py = rd32(g, 0x4AFF0 + (a & 0xFF) * 8 + 4);
        wr32(g, pts, px);
        wr32(g, pts + 4, py);
        pts += 8;
        idx = a >> 8 & 0xFF;
        if (idx == 0xFF)    /* a point: a small triangle, or nothing */
        {
          wr32(g, pts, px + 5);
          wr32(g, pts + 4, py + 5);
          wr32(g, pts + 8, px + 5);
          wr32(g, pts + 12, py + 5 - 10);
          k = small == 1 ? 3 : 2;
        }
        else
        {
          wr32(g, pts, rd32(g, 0x4AFF0 + idx * 8));
          wr32(g, pts + 4, rd32(g, 0x4AFF0 + idx * 8 + 4));
          pts += 8;
          k = 2;
          for (i = 2; i < 8; i++)
          {
            idx = (i < 4 ? a >> (8 * i) : b >> (8 * (i - 4))) & 0xFF;
            if (idx == 0 || idx > 0xE6)
              break;
            wr32(g, pts, rd32(g, 0x4AFF0 + idx * 8));
            wr32(g, pts + 4, rd32(g, 0x4AFF0 + idx * 8 + 4));
            pts += 8;
            k++;
          }
        }
        if (k != 2)
          model_poly(g, 0x4A764, colour, k);
      }
      while (--faces >= 0);
    }
    if (marker != 0)  /* &25DD4: the last origin set, even for a model skipped */
      poly_plot(g, rd32(g, 0x25B68), rd32(g, 0x25B6C), 0xFF);
    obj += 0x14;
  }
  while (--n >= 0);
}
