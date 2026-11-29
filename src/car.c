/* car.c -- car physics (Car_code &5BA5C) and the routines it calls */

/* Car_code: car physics (&5BA5C) and the routines it calls. Translated from
 * the 1998 build. Locals are named after the ARM registers they replace and
 * labels after ARM addresses. Globals of the original live in its literal
 * pools and are kept there (see mem.h).
 */
#include "car.h"
#include "fixmath.h"
#include "mem.h"
#include "sound.h"
#include "world.h"


#define F(o) rd32(g, car + (o))
#define S(o, v) wr32(g, car + (o), (v))

#define G_CAR 0x5BF58u    /* car being updated */
#define G_AI 0x5BF68u   /* r1 of the call: 1 for computer cars */
#define G_MODE 0x5C9D0u   /* copy of [&5ACC4]: 0..3, game mode */
#define G_LOOP 0x5C500u   /* extra substeps left, -1 when none */
#define G_RETRY 0x5C4FCu  /* set (to a PC value) after a probe retry */
#define G_PROBE 0x5ACE8u  /* probe point and wheel offsets */
#define P_LEFT 0x5C638u   /* (type, height) under each probe point */
#define P_RIGHT 0x5C640u
#define P_CENTRE 0x5C648u

static int32_t shl(int32_t v, int n)
{
  return (int32_t)((uint32_t)v << n);
}

/* Table offset (byte index) of an angle in &5A0000 units. */
static uint32_t idx(int32_t a)
{
  return (uint32_t)shl(asr(a, 12), 2);
}

static int32_t sin_at(struct sr *g, uint32_t off)
{
  return rd32(g, SIN + off);
}

static int32_t cos_at(struct sr *g, uint32_t off)
{
  return rd32(g, COS + off);
}

/* ADDS, ADDMI #&5A0000, CMP, SUBGT #&5A0000. */
static int32_t wrap(int32_t a)
{
  if (a < 0)
    a += 0x5A0000;
  if (a > 0x5A0000)
    a -= 0x5A0000;
  return a;
}

static uint32_t ror(uint32_t v, uint32_t n)
{
  n &= 31;
  return n ? v >> n | v << (32 - n) : v;
}

/* Damage: the wreck counter becomes 1, or 2 if already past 1. */
static void bump(struct sr *g, uint32_t car)
{
  S(0xFC, F(0xFC) <= 1 ? 1 : 2);
}

/* &5D068: angle of the vector (ip, fp) as a table offset, &1680 a turn.
 * ret is the caller's return address, which the original keeps at &5D15C.
 */
int32_t car_angle(struct sr *g, int32_t fp, int32_t ip, uint32_t ret)
{
  int32_t sb;
  int32_t sl;
  int32_t r1;
  int32_t r6;

  wr32(g, 0x5D15C, (int32_t)ret);
  sb = iabs(fp);
  sl = iabs(ip);
  if (sb <= sl)
  {
    r6 = rd32(g, 0x5E34Cu + (uint32_t)arc_div(shl(sb, 10), sl) * 4);
    if (ip <= 0)
    {
      r1 = 0xB40;
      if (fp < 0)
        r1 += r6;
      else if (fp > 0)
        r1 -= r6;
    }
    else
    {
      r1 = 0;
      if (fp > 0)
        r1 += r6;
      else if (fp < 0)
        r1 -= r6;
      if (r1 < 0)
        r1 += 0x1680;
    }
  }
  else
  {
    r6 = rd32(g, 0x5E34Cu + (uint32_t)arc_div(shl(sl, 10), sb) * 4);
    if (fp <= 0)
    {
      r1 = 0x10E0;
      if (ip > 0)
        r1 += r6;
      else if (ip < 0)
        r1 -= r6;
    }
    else
    {
      r1 = 0x5A0;
      if (ip < 0)
        r1 += r6;
      else if (ip > 0)
        r1 -= r6;
    }
  }
  return r1;
}

/* &5D2C8: matrix rows at &5D32C for the angles at &5D2B4..&5D2BC. */
static void matrix(struct sr *g)
{
  uint32_t out;
  uint32_t a;
  int      i;

  out = 0x5D32C;
  for (i = 0; i < 3; i++)
  {
    a = (uint32_t)rd32(g, 0x5D2B4u + (uint32_t)i * 4);
    wr32(g, out, cos_at(g, a));
    wr32(g, out + 4, cos_at(g, a + 0x5A0));
    wr32(g, out + 8, sin_at(g, a));
    wr32(g, out + 12, sin_at(g, a + 0x5A0));
    out += 16;
  }
}

static int32_t m12(int32_t a, int32_t b)
{
  return asr(a * b, 12);
}

/* &5D184: rotate (x, y, z) at &5D178 by the matrix into &5D16C..&5D174. */
static void rotate(struct sr *g, int32_t x, int32_t y, int32_t z)
{
  const uint32_t m = 0x5D32C;
  int32_t        out0;
  int32_t        y1;
  int32_t        z1;

  wr32(g, 0x5D178, x);
  wr32(g, 0x5D17C, y);
  wr32(g, 0x5D180, z);
  out0 = m12(x, rd32(g, m + 12)) + m12(y, rd32(g, m + 8));
  y1 = m12(y, rd32(g, m)) + m12(x, rd32(g, m + 4));
  wr32(g, 0x5D170, m12(y1, rd32(g, m + 28)) + m12(z, rd32(g, m + 24)));
  z1 = m12(z, rd32(g, m + 16)) + m12(y1, rd32(g, m + 20));
  wr32(g, 0x5D174, m12(z1, rd32(g, m + 32)) + m12(out0, rd32(g, m + 36)));
  wr32(g, 0x5D16C, m12(out0, rd32(g, m + 44)) + m12(z1, rd32(g, m + 40)));
}

/* &5AE2C: throw up to four sparks from the car into the particle slots at
 * &60098. kind 1 is a crash, with the explosion on two channels.
 */
static void sparks(struct sr *g, uint32_t car, int32_t kind)
{
  int32_t  r0;
  int32_t  r1;
  int32_t  r2;
  uint32_t r3;
  int32_t  r4;
  int32_t  r5;
  uint32_t r6;
  uint32_t r7;
  uint32_t r8;
  int32_t  ip;
  int32_t  lr;
  int32_t  sb;
  int32_t  sl;
  int32_t  fp;
  int      k;

  wr32(g, 0x5AF04, (int32_t)car);
  wr32(g, 0x5AFF8, kind);
  if (kind == 1)
  {
    lr = rd32(g, 0x5ACDC);
    snd_attach(g, lr + 4, "EXPLODEMD2");
    snd_attach(g, lr + 2, "EXPLODEMD2");
    snd_control(g, lr + 4, -15, 0x800, 0);
    snd_control(g, lr + 2, -15, 0x600, 0);
    wr32(g, 0x5AE20, 0x1E);
  }
  if (rd32(g, 0x5AE20) == 0 && F(0x34) != 6)
    S(0x54, F(0x54) | 2);
  r0 = F(0x28);
  r1 = F(0x2C);
  r2 = F(0x30);
  r3 = 0x60098;
  r4 = 0x7C;
  r5 = 3;
  for (;;)
  {
    if (rd32(g, r3 + 0x18) != 0)
    {
      r3 += 0x70;
    }
    else      /* &5AF08 */
    {
      wr32(g, r3, r0);
      wr32(g, r3 + 4, r1);
      wr32(g, r3 + 8, r2);
      r3 += 12;
      r6 = (uint32_t)rd32(g, 0x5AE24);
      r7 = (uint32_t)rd32(g, 0x5AE28);
      r8 = r6 + ror(r7, r6);
      r6 = r7 ^ ror(r8, r6);
      r7 = r8 ^ ror(r6, r8);
      wr32(g, 0x5AE24, (int32_t)r6);
      wr32(g, 0x5AE28, (int32_t)r7);
      ip = asr((int32_t)r6, 11) & 0xFFF;
      lr = asr((int32_t)r7, 11) & 0xFFF;
      ip = (ip + asr(ip, 2) + asr(ip, 3)) & ~3;
      lr = (lr + asr(lr, 2) + asr(lr, 3)) & ~3;
      sb = m12(cos_at(g, (uint32_t)lr), cos_at(g, (uint32_t)ip));
      sl = m12(cos_at(g, (uint32_t)lr), sin_at(g, (uint32_t)ip));
      fp = sin_at(g, (uint32_t)lr);
      k = (r4 & 1) ? 7 : 6;
      if ((r4 & 3) == 0)
        k = 8;
      sb = asr(sb ^ lr, k);
      sl = asr(sl ^ lr, k);
      fp = asr(fp ^ ip, k);
      ip = 0xA;
      if (rd32(g, 0x5AFF8) == 1)
      {
        ip = r5 >= 2 ? 0x13C : 0x200;
        if (r5 == 2)
        {
          sb = asr(sb, 2);
          sl = asr(sl, 2);
        }
      }
      sb -= asr(F(0x80), 11);
      sl += asr(F(0x7C), 11);
      fp += asr(F(0x84), 11);
      wr32(g, r3, sb);
      wr32(g, r3 + 4, sl);
      wr32(g, r3 + 8, fp);
      wr32(g, r3 + 12, ip);
      r3 += 16;
      if (--r5 < 0)
        return;
    }
    r4 -= 4;
    if (r4 < 0)
      return;
  }
}

/* &5DA10 (track-side part): aim the camera from the nearest track camera. */
static void trackside_camera(struct sr *g, uint32_t car)
{
  int32_t  r0;
  int32_t  r1;
  int32_t  r2;
  int32_t  r3;
  int32_t  r6;
  uint32_t r7;
  int32_t  r8;
  uint32_t sb;

  r0 = asr(F(0x64), 10);
  r1 = asr(F(0x68), 10);
  r2 = asr(F(0x6C), 10);
  r6 = rd32(g, 0x5A5D8);
  r7 = 0x5A5DC;
  r8 = 0x100000;
  sb = r7;
  do
  {
    r3 = iabs(rd32(g, r7) - r0);
    if (r3 < iabs(rd32(g, r7 + 4) - r1))
      r3 = iabs(rd32(g, r7 + 4) - r1);
    if (r3 < iabs(rd32(g, r7 + 8) - r2))
      r3 = iabs(rd32(g, r7 + 8) - r2);
    if (r3 < r8)
    {
      r8 = r3;
      sb = r7;
    }
    r7 += 12;
  }
  while (--r6 >= 0);
  if (F(0xFC) != 0)
    sb = car + 0x100;
  r0 = shl(-(r0 - rd32(g, sb)), 2);
  r1 = shl(r1 - rd32(g, sb + 4), 2);
  r2 = shl(r2 - rd32(g, sb + 8), 2);
  /* STM to car+&46: ARM2 ignores the low address bits, so it lands at +&44. */
  S(0x44, r0);
  S(0x48, r1);
  S(0x4C, r2);
  S(0x00, car_angle(g, r0, r1, 0x5DD4C) & ~3);
  S(0x04, car_angle(g, r2, iabs(r0) + iabs(r1), 0x5DD7C) & ~3);
}

/* &5DA10: player keys for the camera, then the camera vector. */
static void player_input(struct sr *g, uint32_t car, int32_t lr)
{
  int32_t r3;
  int32_t r4;
  int32_t r5;
  int32_t r6;
  int32_t r7;
  int32_t r8;
  int32_t sb;
  int32_t sl;
  int32_t fp;

  r3 = F(0x38);
  r4 = F(0x3C);
  r5 = F(0x40);
  if (F(0xFC) == 0)
  {
    if (g->key_state[lr != 2 ? 0x71 : 0x77])
      S(0x18, 0);
    if (g->key_state[lr != 2 ? 0x73 : 0x1C])
      S(0x18, 2);
    if (g->key_state[lr != 2 ? 0x72 : 0x1E])
      S(0x18, 3);
    sb = F(0x18);
    if (sb == 0)
      return;
    if (sb != 3)
    {
      if (g->key_state[lr != 2 ? 0x14 : 0x1D])
      {
        sb = F(0xF0) - 2;
        if (sb <= 0)
          sb = 0x21;
        S(0xF0, sb);
      }
      if (g->key_state[lr != 1 ? 0x79 : 0x56] && !g->key_state[0x6A])
      {
        r3 += 0x50;
        if (r3 > 0x1680)
          r3 -= 0x1680;
      }
      if (g->key_state[lr != 1 ? 0x19 : 0x45])
      {
        r3 -= 0x50;
        if (r3 < 0)
          r3 += 0x1680;
      }
      if (g->key_state[lr != 1 ? 0x29 : 0x46] && !g->key_state[0x6A])
      {
        r4 -= 0x50;
        if (r4 < 0)
          r4 = 0;
      }
      if (g->key_state[lr != 1 ? 0x39 : 0x25])
      {
        r4 += 0x50;
        if (r4 > 0x520)
          r4 = 0x520;
      }
    }
  }
  S(0x38, r3);    /* &5DBC4 */
  S(0x3C, r4);
  S(0x40, r5);
  if (F(0x18) == 3)
  {
    trackside_camera(g, car);
    return;
  }
  r3 += asr(F(0x58), 10);
  if (r3 > 0x1680)
    r3 -= 0x1680;
  r3 &= ~3;
  sb = F(0x5C);
  if (sb > 0x2D0000)
    sb -= 0x5A0000;
  sb = asr(sb, 10) & ~3;
  sl = F(0x9C);
  if (sb > sl + 0x80)
    sb = sl + 0x80;
  if (sb < sl - 0x80)
    sb = sl - 0x80;
  S(0x9C, sb);
  r4 += sb;
  if (r4 < 0)
    r4 = 0;
  if (r4 > 0x520)
    r4 = 0x520;
  r8 = sin_at(g, (uint32_t)r4);
  fp = cos_at(g, (uint32_t)r4);
  r6 = m12(fp, sin_at(g, (uint32_t)r3));
  r7 = m12(fp, cos_at(g, (uint32_t)r3));
  sb = F(0xF0);
  S(0x44, asr(sb * r6, 2));
  S(0x48, asr(sb * r7, 2));
  S(0x4C, asr(sb * r8, 2));
}

/* Revs curve shared by throttle and brake: peaks at &8000 revs. */
static int32_t rev_power(int32_t lr)
{
  if (lr > 0x8000)
    lr = 0x8000 - (lr - 0x8000);
  lr += 0x2000;
  return lr < 0 ? 0 : lr;
}

/* Snap the heading to a multiple of 90 degrees when within &6000. */
static int32_t snap(int32_t r2)
{
  static const int32_t t[3] = { 0x168000, 0x2D0000, 0x438000 };
  int32_t              fp;
  int                  i;

  if (r2 < 0x6000 || r2 > 0x59A000)
    return 0;
  for (i = 0; i < 3; i++)
  {
    fp = r2 - t[i];
    if (fp <= 0x6000 && fp > -0x6000)
      return t[i];
  }
  /* ponytail: when r2 - &438000 == -&6000 exactly, the original falls into
   * the literal pool at &5BF58 and its LDRDEQ clobbers x; not reproduced. */
  return r2;
}

/* &5BB20..&5BFDC: revs, steering, throttle and brake, heading. */
static void controls(struct sr *g, uint32_t car)
{
  int32_t  r1;
  int32_t  r2;
  int32_t  r3;
  int32_t  r4;
  int32_t  r8;
  int32_t  sb;
  int32_t  sl;
  int32_t  ip;
  int32_t  fp;
  int32_t  lr;
  uint32_t o;

  r3 = rd32(g, 0x5ACD0);
  if (r3 != 0 && asr(F(0xEC), 6) + rd32(g, 0x5ACD8) == 0x384)
  {
    wr32(g, 0x5ACD0, r3 - 1);
    bump(g, car);
  }
  r1 = F(0x54);
  r2 = F(0x58);
  r3 = F(0x5C);
  r4 = F(0x60);
  r8 = F(0x70);
  sb = F(0x74);
  sl = F(0x78);

  /* Gear band: fp is the band's low speed, lr its top. */
  ip = sb;
  fp = F(0x10C);
  lr = fp + 0x6000;
  for (o = 0x108; ip <= fp; o -= 4)
  {
    lr = fp;
    if (o < 0x100)
    {
      fp = 0;
      ip = iabs(ip);
      break;
    }
    fp = F(o);
  }
  lr = asr(fp + lr, 1) - fp;
  ip -= fp;
  lr = arc_div(0xC00000, lr);
  S(0x110, lr);
  S(0xEC, asr(lr * ip, 9) + 0x2800);

  if (F(0x88) != 1)
  {
    fp = r4 - F(0xD0);
    if (fp > 0x2D0000)
      fp = 0x5A0000 - fp;
    if (fp < -0x2D0000)
      fp += 0x5A0000;
    S(0xD4, fp);
    fp = r2 - F(0xD8);
    if (fp > 0x2D0000)
      fp = 0x5A0000 - fp;
    if (fp < -0x2D0000)
      fp += 0x5A0000;
    S(0xDC, fp);
  }
  S(0xD0, r4);
  S(0xD8, r2);
  if (r1 & 0x40)
    S(0x10C, 0x2000000);

  if (F(0x88) == 1 || F(0xFC) != 0)
    goto L5BE18;
  lr = 0x5000 - sb;
  if (lr < 0)
    lr = 0;
  fp = 0x41000 - sb;
  if (fp < 0)
    fp = 0;
  if (F(0xA0) != -8 && (r1 & 2))
  {
    r8 = r8 - asr(lr, 4) - 0x100 - asr(fp, 7);
    if (r8 >= 0)
      r8 = 0;
    S(0xA4, F(0xA4) - 3);
  }
  ip = F(0xA0) != -8 ? 1 : 2;
  if (r1 & ip)
  {
    r8 = r8 + asr(lr, 4) + 0x100 + asr(fp, 7);
    if (r8 < 0)
      r8 = 0;
    S(0xA4, F(0xA4) - 3);
  }
  if (F(0x10C) == 0x2000000)
  {
    sb -= asr(sb, 2);
    goto L5BE18;
  }
  if (r1 & 4)     /* accelerate */
  {
    sb += 0x1800;
    if (sb >= 0)
    {
      lr = F(0xA8) - 2;
      S(0xA8, lr);
      fp = asr(lr * 0x600, 15);
      lr = rev_power(F(0xEC));
      if (r1 & 0x10)
      {
        ip = F(0x8C) + (F(0xC0) == 0 ? 4 : 3);
        S(0x8C, ip > 0x1400 ? 0x1400 : ip);
        if (ip <= 0x1400)
        {
          S(0xA8, F(0xA8) - 3);
          lr += 0x1000;
          lr += asr(lr, 2);
          sb += 0x200;
        }
      }
      lr = asr(fp * lr, 10);
      lr = F(0x110) * lr;
      sb += asr(lr, 15);
      sb -= 0x1800;
    }
  }
  if (r1 & 8)     /* &5BD48: brake */
  {
    sb -= 0x1800;
    if (sb < 0)
    {
      lr = F(0xA8) - 2;
      S(0xA8, lr);
      fp = asr(lr * 0x600, 15);
      lr = rev_power(F(0xEC));
      if (r1 & 0x10)
      {
        ip = F(0x8C) + 4;
        if (ip <= 0x1400)
        {
          S(0x8C, ip);
          S(0xA8, F(0xA8) - 2);
          lr += 0x2000;
          lr += asr(lr, 1);
        }
      }
      lr = fp * lr;
      fp += asr(lr, 13);
      sb -= asr(fp, 3);
      sb += 0x1800;
    }
  }
  if ((r1 & 0x20) && F(0xAC) == 0x40)
    S(0xAC, 0x3F);
  ip = F(0xAC);
  if (ip != 0 && ip <= 0x3F)
  {
    S(0xAC, ip - 1);
    S(0xA8, F(0xA8) - 0x1E);
    sb += sb >= 0 ? 0x1800 : -0x1400;
  }

L5BE18:
  S(0x54, 0);
  fp = shl(sb - sl, 3);
  if (fp > 0x20000)
    fp = 0x20000;
  if (fp < -0x20000)
    fp = -0x20001;
  S(0x98, fp);
  if (F(0x88) != 1)
  {
    sb = asr(sb + sl, 1);
    sb -= asr(sb, 6);
    sl = sb;
  }
  sb -= asr(sb, 7);
  if (F(0xA0) == -5)
    sb += sb >= 0 ? 0x2800 : -0x2800;
  if (sb >= 0xA000 && F(0xA0) == -6)
    sb -= 0x2800;
  S(0x94, asr(r8, 2) * asr(sb, 2));
  if (r8 > 0)
    r8 -= 0xF6;
  else if (r8 < 0)
    r8 += 0xF6;
  if (iabs(r8) < 0x200)
    r8 = 0;
  r8 -= asr(r8, 4);
  lr = r8 * asr(sb, 8);
  r2 += asr(lr, 5);
  r2 += asr(lr, 6);
  r2 = wrap(r2 + asr(F(0xE8), 4));
  if (r8 <= 0x1000 && r8 >= -0x1000)
    r2 = snap(r2);
  S(0x58, r2);    /* &5BF70 */
  S(0x5C, r3);
  S(0x60, r4);
  S(0x70, r8);
  S(0x74, sb);
  S(0x78, sl);
  fp = F(0xB0) - 1;
  if (fp >= 0)
    S(0xB0, fp);
  wr32(g, G_LOOP, -1);
  fp = F(0xA0);
  if ((fp == -10 || fp == -8) && F(0x88) != 1)
  {
    sb = shl(iabs(sb), 2);
    if (iabs(r3 - 0x168000) < sb || iabs(r3 - 0x438000) <= sb)
      wr32(g, G_LOOP, 7);
  }
}

/* &5CE80: pitch and roll from the heights under the three probe points. */
static void surface_angles(struct sr *g, uint32_t car)
{
  int32_t r1;

  r1 = car_angle(g, asr(rd32(g, P_LEFT + 4) + rd32(g, P_RIGHT + 4), 1) - rd32(g, P_CENTRE + 4), 0x64, 0x5CECC);
  if (rd32(g, P_CENTRE) == -8)
  {
    if (r1 > 0x10E0)
      r1 = r1 - 0x10E0 + 0x5A0;
    if (r1 < 0x5A0)
      r1 = 0x10E0 - (0x5A0 - r1);
  }
  S(0x5C, shl(r1, 10));
  r1 = car_angle(g, rd32(g, P_LEFT + 4) - rd32(g, P_RIGHT + 4), 0x78, 0x5CF2C);
  S(0x60, shl(r1, 10));
}

static int in_water(int32_t t)
{
  return t > -18 && t < -13;
}

/* &5C3E4..&5C64C: probe the ground under the car centre and two wheels. */
static void probe_ground(struct sr *g, uint32_t car)
{
  int32_t r0;
  int32_t r1;
  int32_t r2;
  int32_t r6;
  int32_t r7;
  int32_t sb;
  int32_t sl;
  int32_t t;
  int     k;
  int     i;

  wr32(g, G_RETRY, 0);
L5C3EC:
  wr32(g, 0x5D2B4, 0x1680 - (int32_t)idx(F(0x58)));
  wr32(g, 0x5D2B8, 0);
  wr32(g, 0x5D2BC, 0);
  matrix(g);
  rotate(g, 0, 0x64, 0);
  r6 = rd32(g, 0x5D16C);
  r7 = rd32(g, 0x5D170);
  rotate(g, 0x3C, 0, 0);
  sb = rd32(g, 0x5D16C);
  sl = rd32(g, 0x5D170);
  r0 = asr(F(0x64), 10);
  r1 = asr(F(0x68), 10);
  r2 = asr(F(0x6C), 10) + asr(F(0x84), 12);
  wr32(g, G_PROBE, r0);
  wr32(g, G_PROBE + 4, r1);
  wr32(g, G_PROBE + 8, r2);
  wr32(g, G_PROBE + 12, r6);
  wr32(g, G_PROBE + 16, r7);
  wr32(g, G_PROBE + 20, r2);
  wr32(g, G_PROBE + 24, sb);
  wr32(g, G_PROBE + 28, sl);
  wr32(g, G_PROBE + 32, r2);
  world_probe(g, r0, r1, r2);
  t = rd32(g, PROBE_TYPE);
  if (t == -8 && rd32(g, G_RETRY) == 0 && F(0xA0) == -10 && F(0x84) <= 0)
  {
    S(0x68, F(0xC8));
    wr32(g, G_RETRY, 0x5C4FC); /* STR PC */
    goto L5C3EC;
  }
  if (t == -10 && rd32(g, G_RETRY) == 0 && F(0xA0) == -8 && F(0x84) >= 0)
  {
    S(0x68, F(0xC8));
    wr32(g, G_RETRY, 0x5C544);
    goto L5C3EC;
  }
  wr32(g, P_CENTRE, t);
  wr32(g, P_CENTRE + 4, rd32(g, PROBE_H));
  world_probe(g, r0 + sb - r6, r1 + sl - r7, r2);
  wr32(g, P_RIGHT, rd32(g, PROBE_TYPE));
  wr32(g, P_RIGHT + 4, rd32(g, PROBE_H));
  world_probe(g, r0 - sb - r6, r1 - sl - r7, r2);
  wr32(g, P_LEFT, rd32(g, PROBE_TYPE));
  wr32(g, P_LEFT + 4, rd32(g, PROBE_H));
  if (F(0xC0) == 0)
  {
    for (i = 0; i < 3; i++)
      if (rd32(g, P_LEFT + (uint32_t)i * 8) <= -50)
        wr32(g, P_LEFT + (uint32_t)i * 8, 0);
  }
  switch (rd32(g, G_MODE))
  {
  case 0:
    k = 1;
    break;
  case 2:
    k = 0;
    break;
  default:
    k = 2;
    break;
  }
  for (i = 0; i < 3; i++)
    if (rd32(g, P_LEFT + (uint32_t)i * 8) == 1)
      wr32(g, P_LEFT + (uint32_t)i * 8 + 4, asr(rd32(g, P_LEFT + (uint32_t)i * 8 + 4), k));
}

/* &5BFE0..&5C818: move the car, in 1 or 8 substeps. */
static void move(struct sr *g, uint32_t car)
{
  int32_t r1;
  int32_t r2;
  int32_t r3;
  int32_t r4;
  int32_t r5;
  int32_t r6;
  int32_t r7;
  int32_t r8;
  int32_t sb;
  int32_t sl;
  int32_t fp;
  int32_t ip;
  int32_t lr;
  int32_t t;

  for (;;)
  {
    if (F(0x88) < 1 && F(0x34) != 9)
    {
      if (F(0xC0) != 0 && F(0xB0) != 0)
        goto L5C140;
      sb = asr(F(0x74), 9); /* velocity from heading and speed */
      r2 = (int32_t)idx(F(0x58));
      r3 = (int32_t)idx(F(0x5C));
      r4 = m12(sb, cos_at(g, (uint32_t)r2));
      r5 = m12(sb, sin_at(g, (uint32_t)r2));
      r6 = sb * sin_at(g, (uint32_t)r3);
      r7 = cos_at(g, (uint32_t)r3);
      S(0x7C, r7 * r4);
      S(0x80, r7 * r5);
      S(0x84, r6);
      goto L5C140;
    }
    if (rd32(g, G_LOOP) < 0)   /* &5C0AC: airborne tumble */
    {
      r2 = rd32(g, G_MODE) == 3 ? 0x2800 : 0xA000;
      r1 = F(0x5C);
      if (r1 > 0x168000)
        r2 = -r2;
      if (r1 > 0x438000)
        r2 = -r2;
      S(0x5C, wrap(r1 + r2));
      r2 = F(0xA0);
      if (r2 == -1)
      {
        r2 = 0;
        S(0xD4, 0);
      }
      S(0xDC, r2);
      S(0x60, wrap(F(0x60) + F(0xD4)));
      S(0x58, wrap(F(0x58) + F(0xDC)));
    }
L5C140:
    if (F(0x34) == 9 || rd32(g, G_LOOP) >= 0)
      goto L5C36C;
    S(0x90, 0);
    lr = F(0x114);
    lr -= asr(lr, 2);
    S(0x114, lr);
    r7 = F(0xE8);
    S(0xE8, r7 - asr(r7, 2));
    if (F(0x88) > 0)
      goto L5C36C;
    /* Grip: blend the velocity towards the last frame's when sliding. */
    r2 = F(0x7C);
    r3 = F(0x80);
    r4 = F(0xE0);
    r5 = F(0xE4);
    r6 = iabs(r2 - r4);
    r7 = iabs(r3 - r5);
    if (r7 > r6)
      r6 = r7;
    r8 = asr(0x20000 - iabs(F(0x98)), 8);
    sl = F(0xA4);
    r7 = asr(r8 * sl, 9) + shl(sl, 2);
    r7 += asr(r7 * lr, 9);
    sl = F(0xA0);
    if (sl == 1)
      r7 = asr(r7, 2);
    if (sl == -1)
      r7 = shl(r7, 3);
    if (sl == -2)
      r7 = asr(r7, 6);
    if (sl == -5 || sl == -6)
      r7 = shl(r7, 2);
    r8 = rd32(g, G_MODE);
    if (r8 == 3)
      r7 -= asr(r7, 2);
    if (r8 == 1)
      r7 -= asr(r7, 3);
    r6 = r7 - shl(r6, 2);
    if (r6 >= 0)
      goto L5C36C;
    r6 = asr(-r6, 5);
    r8 = r6 + 0x14000;
    if (r8 > 0x1E000)
      r8 = 0x1E000;
    r6 = r8 + asr(r6, 5);
    if (r6 > 0x20000)
      r6 = 0x20000;
    r8 = 0x20000 - r6;
    wr32(g, 0x5CF48, r6);
    sl = r6 - 0x15400;
    if (sl < 0)
      sl = 0;
    r6 = asr(r6, 9);
    r8 = asr(r8, 9);
    r4 = asr(r8 * r2 + r6 * r4, 8);
    r5 = asr(r8 * r3 + r6 * r5, 8);
    S(0x7C, r4);
    S(0x80, r5);
    r7 = shl(r6, 4) - 0xA00;
    S(0x90, r7 < 0 ? 0 : r7);
    sl = asr(sl, 10);
    fp = sl * F(0x70);
    ip = sl * F(0xDC);
    fp += asr(ip, 5);
    if (F(0xA0) == -2)
    {
      fp += ip > 0 ? 0x50000 : -0x50000;
      fp += asr(ip, 3);
    }
    if (fp > 0x200000)
      fp = 0x200000;
    if (fp < -0x200000)
      fp = -0x200001;
    wr32(g, 0x5CF4C, fp);
    S(0xE8, F(0xE8) + fp);
    if (F(0x5C) == 0)
    {
      r1 = car_angle(g, asr(r5, 4), asr(r4, 4), 0x5C2F4);
      r3 = r1 - asr(F(0x58), 10);
      if (r3 < 0)
        r3 += 0x1680;
      r3 = cos_at(g, (uint32_t)(r3 & ~3));
      r1 &= ~3;
      r2 = asr(asr(F(0x7C), 4) * cos_at(g, (uint32_t)r1) + asr(F(0x80), 4) * sin_at(g, (uint32_t)r1), 11);
      if (r3 < 0)
      {
        r3 = -r3;
        r2 = -r2;
      }
      r4 = F(0x74);
      r4 -= asr(r3 * asr(r4 - r2, 4), 10);
      r4 -= asr(r4, 6);
      S(0x74, r4);
    }
L5C36C:
    r1 = F(0x64);
    r2 = F(0x68);
    r4 = F(0x7C);
    r5 = F(0x80);
    r6 = r4 - asr(r4, 2);
    r7 = r5 - asr(r5, 2);
    if (rd32(g, G_LOOP) < 0)
    {
      r1 -= r7;
      r2 += r6;
      r4 -= asr(r4, 8);
      r5 -= asr(r5, 8);
    }
    else
    {
      r1 -= asr(r7, 3);
      r2 += asr(r6, 3);
      r4 -= asr(r4, 11);
      r5 -= asr(r5, 11);
    }
    if (F(0x88) >= 1 && in_water(F(0xA0)))
    {
      r4 -= asr(r4, 7);
      r5 -= asr(r5, 7);
    }
    S(0x7C, r4);
    S(0x80, r5);
    S(0x64, r1);
    S(0x68, r2);

    probe_ground(g, car);

    /* &5C650: height against the ground. */
    S(0xF4, 0);
    t = rd32(g, P_CENTRE);
    S(0xA0, t);
    r6 = F(0x84);
    r3 = F(0x6C) + (r6 - asr(r6, 2));
    r7 = shl(-rd32(g, P_CENTRE + 4), 10);
    if (t != -8)
    {
      r8 = rd32(g, G_LOOP) < 0 ? 0xB000 : 0x160000;
      if (t == -29)
        r8 = 0x1000;
      r8 = t == -1 ? r7 - 0x14000 : r7 - r8;
      lr = rd32(g, G_MODE) == 3 ? 0x4000 : 0x10000;
      if (F(0x88) >= 1 && in_water(F(0xA0)))
        lr += asr(lr, 1);
      if (r3 >= r8)
      {
        S(0xF4, r7 - r3);
        r3 = r7;
        S(0x88, F(0x88) - 1);
        S(0x6C, r3);
        S(0x84, r6);
        surface_angles(g, car);
        goto L5C7B0;
      }
      else
      {
        S(0x88, 1);
        r6 += lr;
      }
      S(0x6C, r3);
      S(0x84, r6);
    }
    else      /* &5C718: on a loop or ramp (-8) */
    {
      if (rd32(g, G_LOOP) >= 0 && F(0x88) != 1)
        r8 = r7 + 0x160000;
      else
        r8 = r7 + 0xB000;
      if (r3 <= r8)
        r3 = r7;
      else
        r6 += 0x10000;
      S(0x6C, r3);
      S(0x84, r6);
      if (r3 == r7)
        surface_angles(g, car);
      r2 = F(0x74);
      if (r2 <= 0x10000 && r2 >= -0x10000 && F(0x88) != 1)
      {
        S(0x88, 1);
        S(0x6C, F(0x6C) + 0x20000);
        S(0x84, F(0x84) + 0x10000);
      }
    }

L5C7B0:
    t = rd32(g, P_CENTRE);
    if (t == -8 || t == -10)
    {
      r1 = shl(F(0x74), 3);
      r1 -= asr(r1, 2);
      r3 = asr(r1 * 0x51, 10);
      r3 = cos_at(g, idx(F(0x58))) * r3;
      S(0x64, F(0x64) + asr(r3, rd32(g, G_LOOP) < 0 ? 12 : 15));
    }
    r2 = rd32(g, G_LOOP) - 1;  /* &5C80C */
    if (r2 < 0)
      break;
    wr32(g, G_LOOP, r2);
  }
}

/* &5CF84: crash sequence step; sb is the wreck counter. */
static void crash(struct sr *g, uint32_t car, int32_t sb)
{
  int32_t r1;

  if (F(0x34) == 9)
    return;
  S(0x18, 3);
  if (sb == 1)
  {
    S(0x34, 6);
    S(0x88, 1);
    S(0x84, -0x40001);
    S(0xC0, 1);
    S(0x100, asr(F(0x64) - shl(F(0x80), 3), 10));
    S(0x104, asr(F(0x68) + shl(F(0x7C), 3), 10));
    S(0x108, asr(F(0x6C) - 0x100000, 10));
  }
  S(0xFC, sb + 1);
  r1 = F(0x74);
  r1 -= asr(r1, 6);
  if (iabs(r1) < 0x3C00)
    r1 = 0;
  S(0x74, r1);
  S(0x78, r1);
  S(0x70, 0x20000);
  if (sb + 1 <= 0x14)
    sparks(g, car, sb);
}

static int is_wall(int32_t r4)
{
  return r4 == -7 || (r4 <= -11 && r4 >= -13);
}

/* &5C81C..&5CCE0: walls, crashes, gravity on slopes and landing. */
static void collide(struct sr *g, uint32_t car)
{
  int32_t r1;
  int32_t r2;
  int32_t r3;
  int32_t r4;
  int32_t r5;
  int32_t r7;
  int32_t r8;
  int32_t sb;
  int32_t lr;
  int32_t d;
  int     i;

  if (F(0x10C) == 0x2000000)
    S(0xFC, 0);
  sb = F(0xFC);
  if (sb != 0)
    crash(g, car, sb);
  r4 = F(0xA0);   /* &5C868 */
  lr = (r4 == -30 || r4 == -1 || r4 == -15) ? 0x40000 : 0x100000;
  lr += shl(iabs(F(0x74)), 3);
  if (F(0xC0) == 0 || F(0xA0) == -50)
    lr = 0x200000;
  if (lr > 0x200000)
    lr = 0x200000;
  if ((int64_t)F(0xF4) + lr < 0 || is_wall(r4))
    goto L5CA1C;
  r4 = rd32(g, P_LEFT);
  if (is_wall(r4))
    goto L5CA1C;
  r4 = rd32(g, P_RIGHT);
  if (is_wall(r4))
    goto L5CA1C;
  if (F(0x88) == 1) /* &5C974: steps up or down at the wheels */
    goto L5CB34;
  r4 = 0;
  for (i = 0; i < 2; i++)
  {
    d = rd32(g, i == 0 ? P_RIGHT + 4 : P_LEFT + 4) - rd32(g, P_CENTRE + 4);
    if (d > 0x800)
      goto L5CA1C;
    if (d < -0x780)
    {
      S(0x64, F(0x64) - F(0x80));
      S(0x68, F(0x68) + F(0x80));
      goto L5CB34;
    }
  }
  goto L5CB34;

L5CA1C:       /* hit a wall: bounce back to last frame's position */
  if (F(0x88) == 1 && (int64_t)rd32(g, P_CENTRE + 4) + asr(F(0x6C), 10) < 0)
    goto L5CB34;
  if (r4 == -7)
    bump(g, car);
  r2 = F(0x7C);
  r3 = F(0x80);
  r7 = F(0x64);
  r8 = F(0x68);
  if (r4 != -12)
  {
    r8 = F(0xC8);
    r2 = -r2;
  }
  if (r4 != -11)
  {
    r7 = F(0xC4);
    r3 = -r3;
  }
  S(0x7C, r2);
  S(0x80, r3);
  S(0x64, r7);
  S(0x68, r8);
  S(0x6C, F(0xCC));
  r2 = iabs(r2);
  if (r2 < iabs(r3))
    r2 = iabs(r3);
  if (r4 == -12 || r4 == -11)
  {
    r2 = asr(r2, 1);
    r2 -= asr(r2, 2);
  }
  if (r2 >= 0x64000)
    bump(g, car);
  if (r4 == -51 && F(0x6C) <= -0x200000 && F(0x6C) >= -0x1F00000)
    bump(g, car);
  S(0x5C, 0);
  S(0x60, 0);
  sb = F(0x74);
  S(0x74, 0);
  S(0x78, 0);
  S(0x58, F(0xD8));
  if (iabs(sb) > 0x3C00)
    sparks(g, car, F(0xD8));

L5CB34:
  if (F(0x88) == 1)
    return;
  r5 = F(0x74);
  r1 = rd32(g, G_MODE) == 0 ? 6 : 5;
  for (i = 0; i < 3; i++)
    if (rd32(g, P_LEFT + (uint32_t)i * 8) == 1)
      r5 -= asr(r5, r1);
  r2 = sin_at(g, idx(F(0x5C)));
  r5 += rd32(g, G_MODE) == 3 ? asr(r2, 2) : r2;
  S(0x74, r5);
  if (rd32(g, P_CENTRE) == -1)
  {
    r2 = asr(sin_at(g, idx(F(0x60))) * F(0x74), 12);
    S(0x58, F(0x58) - asr(0x2AF * r2, 10));
  }
  if (F(0x88) != 0) /* &5CBFC: take-off from a ramp */
    return;
  r1 = F(0x84);
  if (r1 >= 0x10000)
    S(0x114, 0x400);
  if (r1 >= 0x50000)
  {
    r2 = F(0x5C);
    if (r2 > 0x2D0000)
      r2 = 0x5A0000 - r2;
    if (r2 <= 0x20000)
    {
      r2 = ~(asr(r1, 1) - asr(r1, 3));
      S(0x84, r2);
      r3 = F(0xA0) == 1 ? 0x4B000 : 0x80000;
      if (iabs(r2) >= r3)
        bump(g, car);
      S(0x5C, 0x520000);
      S(0x88, 1);
      S(0xD4, asr(F(0xD4), 1));
      S(0xDC, asr(F(0xDC), 1));
      if (F(0xC0) != 0)
        S(0x54, 1);
    }
  }
  r2 = F(0xD0);   /* &5CCB8: upside down */
  if (r2 >= 0x168000 && r2 <= 0x438000)
    bump(g, car);
}

/* &5CCE4..&5CE70: view angles, camera and the car's display-list entry. */
static void draw(struct sr *g, uint32_t car)
{
  int32_t r1;
  int32_t r2;
  int32_t r3;
  int32_t r4;
  int32_t r5;
  int32_t r6;
  int32_t r7;
  int32_t r8;
  int32_t sb;
  int32_t sl;
  int32_t fp;
  int32_t ip;
  int32_t lr;

  r1 = (int32_t)idx(F(0x58));
  r2 = (int32_t)idx(wrap(F(0x5C) - F(0x98)));
  r3 = (int32_t)idx(wrap(F(0x60) + asr(F(0x94), 10)));
  r4 = asr(F(0x64), 10);
  r5 = asr(F(0x68), 10);
  r6 = asr(F(0x6C), 10);
  ip = (F(0x34) == 9 ? 0x300 : 0x80) - asr(F(0x114), 4);
  r6 -= asr(cos_at(g, (uint32_t)r2) * ip, 12);
  sb = sin_at(g, (uint32_t)r2);
  r5 += asr(ip * (sb * cos_at(g, (uint32_t)r1)), 24);
  r4 -= asr(ip * (sb * sin_at(g, (uint32_t)r1)), 24);
  lr = F(0x18);
  if (lr == 0)
  {
    S(0x00, r1);
    S(0x04, r2);
    S(0x08, r3);
    S(0x0C, r4);
    S(0x10, r5);
    S(0x14, r6);
  }
  r7 = 0x1680 - r1 - 0x5A0;
  if (r7 < 0)
    r7 += 0x1680;
  S(0x1C, r7);
  S(0x20, r3);
  S(0x24, 0x1680 - r2);
  S(0x28, r4);
  S(0x2C, r5);
  S(0x30, r6);
  if (lr != 0)
  {
    r7 = lr != 2 ? F(0x00) : F(0x38);
    r8 = lr != 2 ? F(0x04) : F(0x3C);
    sb = F(0x40);
    sl = r4 + asr(F(0x44), 2);
    fp = r5 - asr(F(0x48), 2);
    ip = r6 - asr(F(0x4C), 2);
    if (lr == 2)
    {
      r7 += shl(asr(F(0xD8), 12), 2);
      if (r7 > 0x1680)
        r7 -= 0x1680;
      r8 += F(0x9C);
      if (r8 < 0)
        r8 = 0;
      if (r8 > 0x520)
        r8 = 0x520;
    }
    if (ip <= 0x400 && ip > -100)
      ip = -101;
    wr32(g, 0x5CE7C, ip);
    S(0x00, r7);
    S(0x04, r8);
    S(0x08, sb);
    S(0x0C, sl);
    S(0x10, fp);
    S(0x14, ip);
  }
  if (rd32(g, 0x5ACA8) != 1) /* &5CE24 */
    world_insert(g, F(0x1C), F(0x20), F(0x24), F(0x28), F(0x2C), asr(F(0x6C), 10),
                 0, 0, rd32(g, 0x5ACA8), F(0x34), 0x5CE70);
}

void car_update(struct sr *g, uint32_t car, int32_t ai, int32_t player)
{
  uint32_t p;

  wr32(g, G_MODE, rd32(g, 0x5ACC4));
  if (rd32(g, 0x5ACAC) == 0)
  {
    wr32(g, 0x5ACAC, 0x5BA7C); /* STR PC */
    wr32(g, 0x5C9CC, -1);
    wr32(g, 0x5C9C4, rd32(g, 0x5C9C8));
  }
  p = (uint32_t)rd32(g, 0x5C9C4);
  wr32(g, p, (int32_t)(car + 0x64));
  wr32(g, 0x5C9C4, (int32_t)(p + 4));
  wr32(g, 0x5C9CC, rd32(g, 0x5C9CC) + 1);
  wr32(g, G_CAR, (int32_t)car);
  wr32(g, G_AI, ai);
  if (ai != 1)
    player_input(g, car, player);

  S(0xC4, F(0x64)); /* &5BAB4: keep last frame's position */
  S(0xC8, F(0x68));
  S(0xCC, F(0x6C));
  S(0xE0, F(0x7C));
  S(0xE4, F(0x80));
  if (rd32(g, 0x5ACA4) != 1)
  {
    controls(g, car);
    move(g, car);
    collide(g, car);
  }
  draw(g, car);
}

/* &5AFFC: move the sparks and add each live one to the display list. */
static void particles(struct sr *g)
{
  uint32_t ip;
  int32_t  fp;
  int32_t  r2;
  int32_t  r3;
  int32_t  r4;
  int32_t  r5;
  int32_t  r6;
  int32_t  r7;
  int32_t  r8;
  int32_t  sb;
  uint32_t u6;
  uint32_t u7;
  uint32_t u8;
  int32_t  a0;
  int32_t  a1;
  int32_t  a2;

  r2 = rd32(g, 0x5AE20) - 1;
  if (r2 >= 0)
    wr32(g, 0x5AE20, r2);
  ip = 0x60098;
  for (fp = 0x7C; fp >= 0; fp--, ip += 0x1C)
  {
    sb = rd32(g, ip + 0x18);
    if (sb <= 0)
      continue;
    r3 = rd32(g, ip);
    r4 = rd32(g, ip + 4);
    r5 = rd32(g, ip + 8);
    r6 = rd32(g, ip + 12);
    r7 = rd32(g, ip + 16);
    r8 = rd32(g, ip + 20);
    r2 = (fp & 1) ? 4 : 3;  /* model: spark sizes, 7 and 8 for crash debris */
    if ((fp & 3) == 0)
      r2 = 5;
    if (sb > 0xB)
      r2 = 7;
    else if (sb == 0xB)
      sb = 1;
    if (sb > 0x140)
      r2 = 8;
    else if (sb == 0x140)
      sb = 1;
    r3 += r6;
    r4 += r7;
    r5 += r8;
    r8 += 0xA;  /* gravity, bounce off the ground */
    if (r5 > 0)
      r8 = -r8;
    if (sb < 4)
      r2 = 5;
    sb -= 1;
    wr32(g, ip, r3);
    wr32(g, ip + 4, r4);
    wr32(g, ip + 8, r5);
    wr32(g, ip + 20, r8);
    wr32(g, ip + 24, sb);
    u6 = (uint32_t)rd32(g, 0x5AE24);
    u7 = (uint32_t)rd32(g, 0x5AE28);
    u8 = u6 + ror(u7, u6);
    u6 = u7 ^ ror(u8, u6);
    u7 = u8 ^ ror(u6, u8);
    wr32(g, 0x5AE24, (int32_t)u6);
    wr32(g, 0x5AE28, (int32_t)u7);
    a0 = (int32_t)(u6 & 0xFFF);
    a1 = (int32_t)(u7 & 0xFFF);
    a0 = a0 + asr(a0, 2) + asr(a0, 3);
    a1 = a1 + asr(a1, 2) + asr(a1, 3);
    a2 = a0 - a1;
    if (a2 < 0)
      a2 += 0x1680;
    world_insert(g, a0 & ~3, a1 & ~3, a2 & ~3, r3, r4, r5, 0, 0, sb, r2, 0x5B114);
  }
  r2 = 1 - rd32(g, 0x5BA4C); /* flash colour for the next frame */
  wr32(g, 0x5BA4C, r2);
  wr32(g, 0x5BA48, r2 == 0 ? 0x99 : 0xFF);
}

/* New velocity for car a after hitting car b (&5D5B0, &5D6B0); p is a car's +&64. */
static int32_t clamp_v(int32_t v)
{
  if (v > 0x100000)
    v = 0x100000;
  if (v < -0x100000)
    v = -0x100001;
  return v;
}

/* &5D3C0: push two touching cars apart and swap their velocities. a and b
 * point at the cars' +&64 (x), as in the car list at &5D808. (ax, ay, az) is
 * where a was before this frame's earlier pairs moved it: the ARM keeps it in
 * registers across the inner loop.
 */
static void bump_pair(struct sr *g,
                      uint32_t   a,
                      uint32_t   b,
                      int32_t    ax,
                      int32_t    ay,
                      int32_t    az)
{
  int32_t  lr;
  int32_t  ip;
  int32_t  r3;
  int32_t  r4;
  int32_t  r5;
  int32_t  r6;
  int32_t  r7;
  int32_t  r8;
  int32_t  sb;
  int32_t  d;
  uint32_t s;
  uint32_t o;
  int      pass;
  int      far;

  lr = (rd32(g, a - 0x30) == 9 || rd32(g, b - 0x30) == 9) ? 0x600000 : 0x200000;
  r4 = shl(ax, 3);
  r5 = shl(ay, 3);
  r6 = shl(az, 3);
  r7 = shl(rd32(g, b), 3);
  r8 = shl(rd32(g, b + 4), 3);
  sb = shl(rd32(g, b + 8), 3);
  /* Step both back along their velocities until they overlap (&5D400). */
  for (ip = 8;;)
  {
    if (iabs(r7 - r4) <= lr && iabs(r8 - r5) <= lr && iabs(sb - r6) <= lr)
      break;
    r4 -= rd32(g, a + 0x1C);
    r5 += rd32(g, a + 0x18);
    r6 += rd32(g, a + 0x20);
    r7 -= rd32(g, b + 0x1C);
    r8 += rd32(g, b + 0x18);
    sb += rd32(g, b + 0x20);
    if (--ip < 0)
      return;
  }
  /* Then move the faster (or the computer) car until they separate. */
  if (rd32(g, a + 0x5C) == 0)
    far = rd32(g, b + 0x10) > rd32(g, a + 0x10);
  else if (rd32(g, b + 0x5C) == 0)
    far = rd32(g, a + 0x10) > rd32(g, b + 0x10);
  else
    far = 1;
  for (ip = 0x20;;)
  {
    d = far ? 1 : -1;
    r4 += d * asr(rd32(g, a + 0x1C), 2);
    r5 -= d * asr(rd32(g, a + 0x18), 2);
    r6 -= d * asr(rd32(g, a + 0x20), 2);
    r7 += d * asr(rd32(g, b + 0x1C), 2);
    r8 -= d * asr(rd32(g, b + 0x18), 2);
    sb -= d * asr(rd32(g, b + 0x20), 2);
    d = far ? shl(lr, 1) : lr;
    if (iabs(r7 - r4) > d || iabs(r8 - r5) > d || iabs(sb - r6) > d)
      break;
    if (--ip < 0)
      break;
  }
  wr32(g, a + 0x50, asr(r4, 3));
  wr32(g, a + 0x54, asr(r5, 3));
  wr32(g, a + 0x58, asr(r6, 3));
  wr32(g, b + 0x50, asr(r7, 3));
  wr32(g, b + 0x54, asr(r8, 3));
  wr32(g, b + 0x58, asr(sb, 3));
  wr32(g, 0x5D7AC, 0);
L5D564:
  for (pass = 0; pass < 2; pass++)
  {
    s = pass ? b : a; /* the car that moves */
    o = pass ? a : b; /* the other car */
    if (rd32(g, s + 0x5C) == 0)
      continue;
    if (rd32(g, s + 0x4C) != 0 && iabs(rd32(g, s + 0x10)) > iabs(rd32(g, o + 0x10)))
      continue;
    r3 = rd32(g, s + 0x50);
    r4 = rd32(g, s + 0x54);
    r5 = rd32(g, s + 0x58);
    wr32(g, s, r3);
    wr32(g, s + 4, r4);
    wr32(g, s + 8, r5);
    wr32(g, s + 0x60, r3);
    wr32(g, s + 0x64, r4);
    wr32(g, s + 0x68, r5);
    r3 = rd32(g, o + 0x7C);  /* the other car's velocity last frame */
    r4 = rd32(g, o + 0x80);
    r5 = iabs(rd32(g, s + 0x18) - r3);
    r6 = iabs(rd32(g, s + 0x1C) - r4);
    ip = r5 < r6 ? r6 : r5;
    if (ip < 0xC800)
    {
      r3 += asr(r3, 2);
      r4 += asr(r4, 2);
    }
    if (ip >= 0x96000 && rd32(g, 0x5ACE0) != 1)
    {
      wr32(g, a + 0x5C, 1);
      wr32(g, b + 0x5C, 1);
      if (pass)
      {
        r6 = rd32(g, 0x5D7AC);
        wr32(g, 0x5D7AC, 1);
        if (r6 == 0)
          goto L5D564;
        wr32(g, b + 0x98, rd32(g, b + 0x98) <= 1 ? 1 : 2);
        wr32(g, a + 0x98, rd32(g, a + 0x98) <= 1 ? 1 : 2);
      }
    }
    if (rd32(g, 0x5ACE0) == 1)
    {
      r3 = shl(r3, 1);
      r4 = shl(r4, 1);
    }
    wr32(g, s + 0x18, clamp_v(r3));
    wr32(g, s + 0x1C, clamp_v(r4));
    if (ip >= 0x19000)
      sparks(g, s - 0x64, 0);
  }
  wr32(g, a + 0x4C, 2);
  wr32(g, b + 0x4C, 2);
}

void car_collide(struct sr *g)
{
  uint32_t list;
  int32_t  n;
  int32_t  i;
  int32_t  j;
  uint32_t a;
  uint32_t b;
  int32_t  r4;
  int32_t  r5;
  int32_t  r6;

  list = (uint32_t)rd32(g, 0x5C9C8);
  n = rd32(g, 0x5C9CC);
  for (i = 0; i <= n; i++)
  {
    a = (uint32_t)rd32(g, list + (uint32_t)i * 4);
    r4 = rd32(g, a);
    r5 = rd32(g, a + 4);
    r6 = rd32(g, a + 8);
    for (j = 0; j <= n; j++)
    {
      b = (uint32_t)rd32(g, list + (uint32_t)j * 4);
      if (a == b || rd32(g, b + 0x4C) == 2)
        continue;
      if (iabs(rd32(g, b) - r4) > 0x100000 || iabs(rd32(g, b + 4) - r5) > 0x100000 ||
          iabs(rd32(g, b + 8) - r6) > 0x100000)
        continue;
      bump_pair(g, a, b, r4, r5, r6);
    }
  }
  particles(g);
}

/* Sideways offset of `other` (a car list entry, at +&64) as seen from the
 * position (x, y), with the matrix of &5D2C8 already built.
 */
static int32_t side(struct sr *g, uint32_t other, int32_t x, int32_t y)
{
  rotate(g, asr(rd32(g, other) - x, 10), asr(rd32(g, other + 4) - y, 10), 0);
  return rd32(g, 0x5D170);
}

/* &5D830: the nearest two other cars, by the larger of |dx| and |dy|, sorted
 * into the one on the left (*l) and the one on the right (*r) of `car`, for
 * the radar arrows. A slot is 0 when no car is on that side.
 */
void car_nearest(struct sr *g, uint32_t car, uint32_t *l, uint32_t *r)
{
  uint32_t me;
  int32_t  x;
  int32_t  y;
  int32_t  best;
  int32_t  next;
  uint32_t a;
  uint32_t b;
  int      i;
  uint32_t e;
  int32_t  d;
  int32_t  sa;
  int32_t  sb;

  me = car + 0x64;
  x = rd32(g, me);
  y = rd32(g, me + 4);
  best = 0x800000;
  next = best;
  a = 0;
  b = 0;
  for (i = 0; i < 6; i++)
  {
    e = (uint32_t)rd32(g, 0x5D808u + (uint32_t)i * 4);
    if (e == me)
      continue;
    d = iabs(rd32(g, e) - x);
    if (d < iabs(rd32(g, e + 4) - y))
      d = iabs(rd32(g, e + 4) - y);
    if (d <= best)
    {
      best = d;
      a = e;
    }
  }
  for (i = 0; i < 6; i++)
  {
    e = (uint32_t)rd32(g, 0x5D808u + (uint32_t)i * 4);
    if (e == me || e == a)
      continue;
    d = iabs(rd32(g, e) - x);
    if (d < iabs(rd32(g, e + 4) - y))
      d = iabs(rd32(g, e + 4) - y);
    if (d <= next)
    {
      next = d;
      b = e;
    }
  }
  *l = 0;
  *r = 0;
  if (a == 0)
    return;
  wr32(g, 0x5D2B4, asr(rd32(g, car + 0x58), 12) * 4);
  wr32(g, 0x5D2B8, 0);
  wr32(g, 0x5D2BC, 0);
  matrix(g);
  sa = side(g, a, x, y);
  a -= 0x64;
  if (b == 0)
  {
    if (sa > 0)
      *l = a;
    else
      *r = a;
    return;
  }
  sb = side(g, b, x, y);
  b -= 0x64;
  if (sa > 0 && sb > 0)
  {
    *l = sa < sb ? a : b;
  }
  else if (sa <= 0 && sb <= 0)
  {
    *r = sa > sb ? a : b;
  }
  else if (sa > 0)
  {
    *l = a;
    *r = b;
  }
  else
  {
    *l = b;
    *r = a;
  }
}
