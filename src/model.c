/* model.c -- 3D model renderer (Code &24FD0-&2634C) */

/* 3D model renderer (Code, &24FD0-&2634C).
 *
 * A model header (pointer table at &2B8CC, indexed by type) holds:
 *   +&04 face count - 1, +&08 vertex count - 1, +&0C cull mode (0 or 3 draw
 *   both sides), +&10 far threshold (negative), +&18 near plane, +&20 faces,
 *   +&28 x and y offset, +&30 vertices (x, y, z words).
 * Vertices are rotated into &4AFF8 (16 bytes each, (x, depth, y)). A face is
 * four words: vertex numbers (bytes, from 1; 0 ends the list), more vertex
 * numbers, colour and a distance threshold. A second vertex of &FF makes the
 * face a dot or ball and a fourth vertex of &F6 an ellipse.
 *
 * State lives in the literal pools, as in the ARM code.
 */
#include "model.h"
#include "fixmath.h"
#include "mem.h"
#include "poly.h"

#define M_TYPE 0x24FB4u
#define M_CAM_NEG 0x24FB8u
#define M_COUNTER 0x24FC8u
#define M_VIEW 0x24DDCu
#define M_NEAR 0x25454u
#define M_CULL 0x25458u
#define M_NVERT 0x25468u
#define M_FAR 0x2546Cu
#define M_MATRIX 0x25594u
#define M_ANGLES 0x255C4u
#define M_FACES 0x255D0u
#define M_COLOUR 0x255ECu
#define M_CAM 0x255F8u
#define M_DIST 0x25604u
#define M_ELL_X 0x25F60u
#define M_ELL_Y 0x25F64u
#define M_BALL 0x25EA4u
#define M_SCALE 0x26270u
#define M_SHIFT 0x26274u
#define MODELS 0x2B8CCu
#define SIN 0x524E4u
#define COS 0x51F44u
#define VERTS 0x4AFF8u
#define VERT1 0x4AFE8u
#define FACEV 0x4A764u
#define PROJ 0x4B888u
#define PTAB 0x4BB5Cu

static int32_t mul12(int32_t a, int32_t b)
{
  return asr((int32_t)((uint32_t)a * (uint32_t)b), 12);
}

static int32_t mulsh(int32_t a, int32_t b, int n)
{
  return asr((int32_t)((uint32_t)a * (uint32_t)b), n);
}

static void copy_words(uint32_t to, uint32_t from, int n)
{
  int i;

  for (i = 0; i < n; i++)
    wr32(to + (uint32_t)i * 4, rd32(from + (uint32_t)i * 4));
}

/* &25530 (and &5D2C8 for the radar): sines and cosines of three angles. */
void model_matrix_from(uint32_t angles, uint32_t m)
{
  int     i;
  int32_t o;

  for (i = 0; i < 3; i++)
  {
    o = rd32(angles + (uint32_t)i * 4);
    wr32(m, rd32(SIN + (uint32_t)o));
    wr32(m + 4, rd32(SIN + (uint32_t)o + 0x5A0));
    wr32(m + 8, rd32(COS + (uint32_t)o));
    wr32(m + 12, rd32(COS + (uint32_t)o + 0x5A0));
    m += 16;
  }
}

void model_matrix(void)
{
  model_matrix_from(M_ANGLES, M_MATRIX);
}

/* &262F0 / &26288: perspective from the table at &4BB5C. */
static void project(int32_t  x,
                    int32_t  d,
                    int32_t  y,
                    int32_t *px,
                    int32_t *py)
{
  int32_t q;
  int     sh;

  if (d < 0x2800)
  {
    d &= ~1;
    q = rd32(PTAB + (uint32_t)d * 2);
    sh = d < 0xC8 ? 6 : 8;
    if (d >= 0x400)
      sh = 11;
  }
  else
  {
    q = rd32(PTAB + (uint32_t)((asr(d - 0x2800, 5) & ~3) + 0x5000));
    sh = 14;
  }
  *px = mulsh(x, q, sh);
  *py = mulsh(y, q, sh);
}

/* &26204: perspective by division; keeps the scale for ball sizes. */
static void project_div(int32_t  x,
                        int32_t  d,
                        int32_t  y,
                        int32_t *px,
                        int32_t *py)
{
  int32_t k;
  int32_t q;
  int     sh;

  if (d < 0x1E)
    d = 0x1E;
  k = d < 0xC8 ? 0x2BF2 : 0xAFC8;
  sh = d < 0xC8 ? 6 : 8;
  if (d >= 0x400)
  {
    k = 0x57E40;
    sh = 11;
  }
  if (d >= 0x2800)
  {
    k = 0x2BF200;
    sh = 14;
  }
  q = arc_div(k, d);
  wr32(M_SCALE, q);
  wr32(M_SHIFT, sh);
  *px = mulsh(x, q, sh);
  *py = mulsh(y, q, sh);
}

/* Project the 12-byte vertex at v into 8 bytes at p. */
static void project_at(uint32_t p, uint32_t v)
{
  int32_t x;
  int32_t y;

  project(rd32(v), rd32(v + 4), rd32(v + 8), &x, &y);
  wr32(p, x);
  wr32(p + 4, y);
}

/* &25FDC */
void model_poly(uint32_t pts, int32_t colour, int32_t n)
{
  wr32(pts + 0x40, colour);
  wr32(pts + 0x44, n);
  poly_draw(pts, colour, n);
}

void model_horizon(void)
{
  int32_t  a;
  int32_t  x;
  int32_t  d;
  int32_t  y;
  int32_t  t;
  uint32_t o;
  uint32_t m;
  int      i;
  uint32_t v;
  uint32_t p;
  int32_t  up;
  int32_t  dx;
  int32_t  dy;

  a = rd32(M_ANGLES + 4) - 0x5A0;
  if (a < 0)
    a = -a;
  if (a < 0xC8)
    return;
  o = VERTS;
  m = M_MATRIX + 0x10;
  x = ~0x32000;
  for (i = 3; i >= 0; i--)
  {
    if (i == 1)
      x = ~0x32000;
    wr32(o, x);
    x += 0x64000;
    y = 0;
    d = i >= 2 ? 0x19000 : ~0x19000;
    wr32(o + 4, mul12(d, rd32(m + 12)) + mul12(y, rd32(m + 8)));
    y = mul12(y, rd32(m)) + mul12(d, rd32(m + 4));
    t = rd32(o);
    wr32(o + 8, mul12(y, rd32(m + 16)) + mul12(t, rd32(m + 20)));
    wr32(o, mul12(t, rd32(m + 28)) + mul12(y, rd32(m + 24)));
    o += 12;
  }
  v = VERTS;
  p = VERTS;
  if (rd32(v + 4) < 0)
  {
    v += 24;
    up = 0x800;
  }
  else
  {
    up = ~0x800;
  }
  project_at(p, v);
  project_at(p + 8, v + 12);
  p += 16;
  m = M_MATRIX + 0x20;
  dx = ~mul12(up, rd32(m + 4));
  dy = mul12(up, rd32(m + 12));
  wr32(p, rd32(p - 8) + dx);
  wr32(p + 4, rd32(p - 4) + dy);
  wr32(p + 8, rd32(p - 16) + dx);
  wr32(p + 12, rd32(p - 12) + dy);
  model_poly(VERTS, 0xDD, 4);
}

/* &258AC: models with &46 or &1A faces get 79 extra vertices from &4AFF8 +
 * &270, spread along the line from vertex 1 to vertex 2.
 */
static void extra_verts(void)
{
  int32_t          dx;
  int32_t          dy;
  int32_t          dz;
  uint32_t         s;
  uint32_t         o;
  int32_t          x;
  int32_t          y;
  int32_t          z;
  int32_t          w;
  int              i;
  int              k;
  static const int n[3] = { 21, 9, 7 };

  dx = rd32(VERTS + 16) - rd32(VERTS);
  dy = rd32(VERTS + 20) - rd32(VERTS + 4);
  dz = rd32(VERTS + 24) - rd32(VERTS + 8);
  s = VERTS + 0x20;
  o = VERTS + 0x270;
  for (k = 0; k < 3; k++)
  {
    for (i = 0; i < n[k]; i++)
    {
      x = rd32(s);
      y = rd32(s + 4);
      z = rd32(s + 8);
      w = rd32(s + 12);
      s += 16;
      if (k == 0)
      {
        x += asr(dx, 2), y += asr(dy, 2), z += asr(dz, 2);
        wr32(o, x), wr32(o + 4, y), wr32(o + 8, z), wr32(o + 12, w);
        o += 16;
        x += asr(dx, 1), y += asr(dy, 1), z += asr(dz, 1);
        wr32(o, x), wr32(o + 4, y), wr32(o + 8, z), wr32(o + 12, w);
        o += 16;
        x += asr(dx, 2), y += asr(dy, 2), z += asr(dz, 2);
      }
      else if (k == 1)
      {
        x += dx, y += dy, z += dz;
      }
      else
      {
        x += asr(dx, 1), y += asr(dy, 1), z += asr(dz, 1);
      }
      wr32(o, x), wr32(o + 4, y), wr32(o + 8, z), wr32(o + 12, w);
      o += 16;
    }
  }
  wr32(M_NVERT, 0x75);
}

/* &25A98: a (behind) moves to the near plane towards b. */
static void clip_a(int32_t v[6], int32_t near)
{
  int32_t t;

  t = arc_div((int32_t)((uint32_t)(v[4] - near) << 12), v[4] - v[1]);
  v[0] = v[3] + mul12(v[0] - v[3], t);
  v[2] = v[5] + mul12(v[2] - v[5], t);
  v[1] = near;
}

/* &25AE8: b (behind) moves to the near plane towards a. */
static void clip_b(int32_t v[6], int32_t near)
{
  int32_t t;

  t = arc_div((int32_t)((uint32_t)(v[1] - near) << 12), v[1] - v[4]);
  v[3] = v[0] + mul12(v[3] - v[0], t);
  v[5] = v[2] + mul12(v[5] - v[2], t);
  v[4] = near;
}

static void load6(int32_t v[6], uint32_t a)
{
  int i;

  for (i = 0; i < 6; i++)
    v[i] = rd32(a + (uint32_t)i * 4);
}

static void store(uint32_t a, const int32_t *v, int n)
{
  int i;

  for (i = 0; i < n; i++)
    wr32(a + (uint32_t)i * 4, v[i]);
}

/* &25968: clip the face at &4A764 to the near plane. The clipped ring is built
 * at &4B888 (with up to six vertices copied on blindly), then the vertices in
 * front are copied back. Returns the new count, or -1 when all are behind.
 */
static int clip_face(int n, int behind)
{
  int32_t  near;
  int32_t  v[6];
  uint32_t s;
  uint32_t o;
  int      cnt;
  int      kept;
  int      i;

  if (behind >= n)
    return -1;
  near = rd32(M_NEAR);
  s = FACEV;
  copy_words(FACEV + (uint32_t)n * 12, FACEV, 3);
  cnt = n - (behind - 1);
  o = PROJ;
  if (rd32(s + 4) >= near)
  {
    while (rd32(s + 16) >= near)
    {
      copy_words(o, s, 3);
      o += 12;
      s += 12;
    }
    load6(v, s);
    clip_b(v, near);
    store(o, v, 6);
    o += 24;
    do
      s += 12;
    while (rd32(s + 16) < near);
    load6(v, s);
    clip_a(v, near);
    store(o, v, 6);
    o += 24;
  }
  else
  {
    while (rd32(s + 16) < near)
      s += 12;
    load6(v, s);
    clip_a(v, near);
    store(o, v, 6);
    o += 24;
    for (;;)
    {
      s += 12;
      load6(v, s);
      if (v[4] < near)
        break;
      store(o, v + 3, 3);
      o += 12;
    }
    clip_b(v, near);
    store(o, v + 3, 3);
    o += 12;
  }
  copy_words(o, s + 24, 18);

  o = FACEV;
  kept = 0;
  for (i = 0; i <= cnt; i++)
  {
    s = PROJ + (uint32_t)i * 12;
    if (rd32(s + 4) >= near)
    {
      copy_words(o, s, 3);
      o += 12;
      kept++;
    }
  }
  return kept;
}

/* Cross product of the first three points at p (8 bytes each); < 0 is a back face. */
static int back_face(uint32_t p)
{
  int32_t ax;
  int32_t ay;
  int32_t bx;
  int32_t by;

  ax = rd32(p + 8) - rd32(p);
  ay = rd32(p + 12) - rd32(p + 4);
  bx = rd32(p + 16) - rd32(p + 8);
  by = rd32(p + 20) - rd32(p + 12);
  return (int32_t)((uint32_t)ax * (uint32_t)by - (uint32_t)bx * (uint32_t)ay) < 0;
}

static int culls(void)
{
  int32_t c;

  c = rd32(M_CULL);
  return c != 0 && c != 3;
}

/* &25EAC: a dot (size 0-2) or a ball of the given size at vertex 0. */
static void ball(int32_t size)
{
  int32_t x;
  int32_t y;
  int32_t r;
  int32_t rx;
  int32_t k;

  project_div(rd32(FACEV), rd32(FACEV + 4), rd32(FACEV + 8), &x, &y);
  if (size <= 2)
  {
    poly_plot(x, y, rd32(M_COLOUR));
    return;
  }
  r = mulsh(size, rd32(M_SCALE), rd32(M_SHIFT) - 4);
  rx = r;
  if (size == 0x14)
  {
    rx = (int32_t)((uint32_t)rx << 10);
    rx += asr(rx, 3);
    for (k = rd32(M_BALL); k >= 0; k--)
      rx -= asr(rx, 5);
    rx = asr(rx, 10);
  }
  poly_ellipse(x, y, r, rx, rd32(M_COLOUR));
}

/* &25F68: ellipse at vertex 0, its height from vertex 1 and width from vertex 2,
 * both projected at the depth of vertex 0.
 */
static void ellipse(void)
{
  int32_t x;
  int32_t y;
  int32_t ry;
  int32_t rx;

  project_div(rd32(FACEV + 24), rd32(FACEV + 4), rd32(FACEV + 32), &x, &y);
  wr32(M_ELL_X, x);
  project_div(rd32(FACEV + 12), rd32(FACEV + 4), rd32(FACEV + 20), &x, &y);
  wr32(M_ELL_Y, y);
  project_div(rd32(FACEV), rd32(FACEV + 4), rd32(FACEV + 8), &x, &y);
  ry = rd32(M_ELL_Y) - y;
  if (ry < 0)
    ry = -ry;
  rx = rd32(M_ELL_X) - x;
  if (rx >= 0)
    return;
  poly_ellipse(x, y, ry, -rx, rd32(M_COLOUR));
}

/* &25470: a two-point face, clipped to the near plane. */
static void line(int behind)
{
  int32_t v[6];
  int32_t x;
  int32_t y;

  if (behind == 2)
    return;
  if (behind <= 0)
  {
    project_at(PROJ, FACEV);
    project_at(PROJ + 8, FACEV + 12);
  }
  else
  {
    load6(v, FACEV);
    if (v[1] > v[4])
      clip_b(v, rd32(M_NEAR));
    else
      clip_a(v, rd32(M_NEAR));
    store(FACEV, v, 6);
    project_at(PROJ + 8, FACEV);
    project(v[3], v[4], v[5], &x, &y);
    wr32(PROJ, x);
    wr32(PROJ + 4, y);
  }
  model_poly(PROJ, rd32(M_COLOUR), 2);
}

/* Face vertex number i (0-7) of the face words w0, w1. */
static int face_vert(uint32_t w0, uint32_t w1, int i)
{
  return (int)((i < 4 ? w0 : w1) >> (i & 3) * 8 & 0xFF);
}

/* &251D0: faces with each vertex tested against the near plane. */
static void faces_near(uint32_t f, int32_t nf)
{
  int32_t  dist;
  int32_t  near;
  uint32_t w0;
  uint32_t w1;
  int      i;
  int      n;
  int      idx;
  int      behind;
  uint32_t a;
  uint32_t o;

  for (; nf >= 0; nf--, f += 16)
  {
    w0 = (uint32_t)rd32(f);
    w1 = (uint32_t)rd32(f + 4);
    dist = rd32(M_DIST);
    if (rd32(f + 12) < dist)
      continue;
    wr32(M_COLOUR, rd32(f + 8));
    near = rd32(M_NEAR);
    behind = 0;
    o = FACEV;
    for (n = 0; n < 8; n++)
    {
      idx = face_vert(w0, w1, n);
      if (n == 1 && idx == 0xFF)
        break;
      if (n >= 2 && idx == 0)
        break;
      if (n == 3 && idx == 0xF6)
        break;
      a = VERT1 + (uint32_t)idx * 16;
      if (rd32(a + 4) < near)
        behind++;
      copy_words(o, a, 3);
      o += 12;
    }
    if (n == 1)
    {
      if (behind == 0)
        ball(face_vert(w0, w1, 2));
      continue;
    }
    if (n == 3 && face_vert(w0, w1, 3) == 0xF6)
    {
      if (behind == 0)
        ellipse();
      continue;
    }
    if (n == 2)
    {
      line(behind);
      continue;
    }
    if (behind > 0)
    {
      n = clip_face(n, behind);
      if (n < 0)
        continue;
    }
    for (i = 0; i < 3; i++)
      project_at(PROJ + (uint32_t)i * 8, FACEV + (uint32_t)i * 12);
    if (culls() && back_face(PROJ))
      continue;
    for (i = 3; i < n && i < 8; i++)
      project_at(PROJ + (uint32_t)i * 8, FACEV + (uint32_t)i * 12);
    model_poly(PROJ, rd32(M_COLOUR), n);
  }
}

/* &25638: far away, all vertices are projected once and no face is clipped. */
static void faces_far(uint32_t f, int32_t nf)
{
  uint32_t w0;
  uint32_t w1;
  int32_t  i;
  int      n;
  int      idx;
  uint32_t a;
  uint32_t o;

  for (i = rd32(M_NVERT), a = VERTS; i >= 0; i--, a += 16)
    project_at(a, a);
  for (; nf >= 0; nf--, f += 16)
  {
    w0 = (uint32_t)rd32(f);
    w1 = (uint32_t)rd32(f + 4);
    if (rd32(f + 12) < rd32(M_DIST))
      continue;
    wr32(M_COLOUR, rd32(f + 8));
    o = FACEV;
    for (n = 0; n < 8; n++)
    {
      idx = face_vert(w0, w1, n);
      if (n >= 2 && idx == 0)
        break;
      copy_words(o, VERT1 + (uint32_t)idx * 16, 2);
      o += 8;
    }
    if (n != 2 && culls() && back_face(FACEV))
      continue;
    model_poly(FACEV, rd32(M_COLOUR), n);
  }
}

void model_draw(uint32_t e)
{
  int32_t  dist;
  int32_t  type;
  uint32_t h;
  int32_t  x;
  int32_t  y;
  int32_t  z;
  uint32_t cam;
  int32_t  dx;
  int32_t  dy;
  int32_t  dz;
  int32_t  nf;
  int32_t  nv;
  uint32_t v;
  uint32_t o;
  uint32_t m;
  int32_t  vx;
  int32_t  vy;
  int32_t  vz;
  int32_t  t;

  dist = rd32(e + 0x10);
  if (rd32(M_VIEW) == 0x1F)
    dist = asr(dist, 1);
  wr32(M_DIST, dist);
  type = rd32(e + 0xC);
  wr32(M_TYPE, type);
  h = (uint32_t)rd32(MODELS + (uint32_t)type * 4);
  x = rd32(e) + rd32(h + 0x28);
  y = rd32(e + 4) + rd32(h + 0x2C);
  z = rd32(e + 8);
  cam = (uint32_t)rd32(type >= 0 ? M_CAM : M_CAM_NEG);
  dx = rd32(cam) - x;
  dy = rd32(cam + 4) - y;
  dz = rd32(cam + 8) - z;
  nf = rd32(h + 4);
  nv = rd32(h + 8);
  wr32(M_NEAR, rd32(h + 0x18));
  wr32(M_FACES, rd32(h + 0x20));
  wr32(M_CULL, rd32(h + 0xC));
  wr32(M_FAR, rd32(h + 0x10));
  wr32(M_NVERT, nv);

  /* &25058: rotate into the view. */
  v = h + 0x30;
  o = VERTS;
  m = M_MATRIX;
  for (; nv >= 0; nv--, v += 12, o += 16)
  {
    wr32(M_COUNTER, rd32(M_COUNTER) + 1);
    vx = rd32(v) - dx;
    vy = rd32(v + 4) - dy;
    t = mul12(vx, rd32(m + 12)) + mul12(vy, rd32(m + 8));
    vx = mul12(vy, rd32(m)) + mul12(vx, rd32(m + 4));
    vz = rd32(v + 8) - dz;
    wr32(o + 4, mul12(vx, rd32(m + 28)) + mul12(vz, rd32(m + 24)));
    vz = mul12(vz, rd32(m + 16)) + mul12(vx, rd32(m + 20));
    wr32(o + 8, mul12(vz, rd32(m + 32)) + mul12(t, rd32(m + 36)));
    wr32(o, mul12(t, rd32(m + 44)) + mul12(vz, rd32(m + 40)));
  }

  if (type >= 0x118 && (nf == 0x46 || nf == 0x1A))
    extra_verts();
  if ((int64_t)dist + rd32(M_FAR) > 0 && type >= 0 && type != 0x81 && type != 0xD8)
    faces_far((uint32_t)rd32(M_FACES), nf);
  else
    faces_near((uint32_t)rd32(M_FACES), nf);
}

/* Depth-sorted draw list (&23164-&23238). Nodes are (entry, key, offset to
 * the next node) in the buffer at &23238, linked from the largest key (the
 * furthest model) down to the smallest.
 */
#define L_USED 0x23224u
#define L_MAX 0x23228u
#define L_HEAD 0x2322Cu
#define L_MIN 0x23230u
#define L_MINNODE 0x23234u
#define L_BUF 0x23238u

/* &2313C */
void model_sort_reset(void)
{
  wr32(L_USED, 0);
  wr32(L_BUF + 4, 0);
  wr32(L_MINNODE, 0);
  wr32(L_HEAD, 0);
  wr32(L_MAX, -1);
  wr32(L_MIN, -1);
}

/* &23164. A middle insert leaves the new node's offset in R10, which the
 * scene loop goes on to use (see model_scene), so it is passed back in *sl.
 */
static void sort_insert(uint32_t e, int32_t key, int32_t *sl)
{
  int32_t  used;
  uint32_t node;
  int32_t  min;
  int32_t  next;
  uint32_t p;
  uint32_t prev;

  used = rd32(L_USED);
  node = L_BUF + (uint32_t)used;
  min = rd32(L_MIN);
  if (key <= min || min < 0)
  {
    if (min == -1)
    {
      wr32(L_MAX, key);
      wr32(L_HEAD, used);
    }
    wr32(L_MIN, key);
    p = L_BUF + (uint32_t)rd32(L_MINNODE);
    wr32(p + 8, (int32_t)(node - p));
    wr32(L_MINNODE, used);
    next = 0;
  }
  else if (key >= rd32(L_MAX))
  {
    wr32(L_MAX, key);
    next = rd32(L_HEAD) - used;
    wr32(L_HEAD, used);
  }
  else
  {
    p = L_BUF + (uint32_t)rd32(L_HEAD);
    prev = p;
    while (key < rd32(p + 4))
    {
      prev = p;
      p += (uint32_t)rd32(p + 8);
    }
    next = (int32_t)(prev + (uint32_t)rd32(prev + 8) - node);
    wr32(prev + 8, (int32_t)(node - prev));
    *sl = next;
  }
  wr32(node, (int32_t)e);
  wr32(node + 4, key);
  wr32(node + 8, next);
  wr32(L_USED, used + 12);
}

/* &25E3C: draw the list, furthest first. */
static void sort_draw(void)
{
  uint32_t p;
  int32_t  next;

  p = L_BUF + (uint32_t)rd32(L_HEAD);
  for (;;)
  {
    model_draw((uint32_t)rd32(p));
    next = rd32(p + 8);
    if (next == 0)
      break;
    p += (uint32_t)next;
  }
}

/* &25F38: the ball size counter bounces between 0 and 6. */
static void ball_tick(void)
{
  int32_t n;
  int32_t step;

  n = rd32(M_BALL);
  step = rd32(M_BALL + 4);
  n += step;
  if (n < 0)
  {
    n = 1;
    step = 1;
  }
  if (n > 6)
    step = -1;
  wr32(M_BALL, n);
  wr32(M_BALL + 4, step);
}

#define S_NOSKY 0x2499Cu
#define S_FRAME 0x249A4u
#define S_LIST 0x249A8u
#define S_COUNT 0x249ACu
#define S_SKY 0x249C0u
#define S_SKY_LEVEL 0x249C4u
#define S_FILL 0x249D0u
#define S_SCREEN 0x249E0u
#define S_TIMER 0x249E4u
#define S_CAMERA 0x249FCu
#define S_CULLED 0x24A10u
#define S_SORTED 0x24DD4u
#define S_VIEW_SRC 0x230DCu
#define S_POS 0x24E70u
#define S_RAW 0x24E7Cu

/* &24E88 (and &5D184 for the radar): rotate the (x, y, z) at out + 12 by the
 * matrix m into out as (x, depth, y).
 */
void model_rotate(uint32_t m, uint32_t out)
{
  int32_t x;
  int32_t y;
  int32_t z;
  int32_t t;

  x = rd32(out + 12);
  y = rd32(out + 16);
  t = mul12(x, rd32(m + 12)) + mul12(y, rd32(m + 8));
  wr32(out, t);
  x = mul12(y, rd32(m)) + mul12(x, rd32(m + 4));
  z = rd32(out + 20);
  wr32(out + 4, mul12(x, rd32(m + 28)) + mul12(z, rd32(m + 24)));
  z = mul12(z, rd32(m + 16)) + mul12(x, rd32(m + 20));
  wr32(out + 8, mul12(z, rd32(m + 32)) + mul12(t, rd32(m + 36)));
  wr32(out, mul12(t, rd32(m + 44)) + mul12(z, rd32(m + 40)));
}

void model_scene(uint32_t screen,
                 int32_t  a0,
                 int32_t  a1,
                 int32_t  a2,
                 int32_t  cx,
                 int32_t  cy,
                 int32_t  cz,
                 int32_t  sky,
                 int32_t  w,
                 int32_t  h)
{
  int32_t  d;
  uint32_t src;
  uint32_t p;
  uint32_t end;
  int      i;
  int32_t  sl;
  uint32_t e;
  int32_t  n;
  uint32_t cam;
  int32_t  camx;
  int32_t  camy;
  int32_t  camz;
  int32_t  x;
  int32_t  y;
  int32_t  z;
  int32_t  type;
  uint32_t hd;
  int32_t  cull;
  int32_t  rad;
  int32_t  sh;
  int32_t  px;
  int32_t  py;
  int32_t  sb;
  int32_t  depth;
  int32_t  t;
  int32_t  key;

  poly_window(screen, w, h);
  wr32(S_SKY, sky);
  wr32(0x25E0C, h);
  wr32(0x25E10, w);
  wr32(0x25FF8, h);
  wr32(0x25FFC, w);
  wr32(S_FILL, (h + 1) * 160);
  wr32(0x25E20, (int32_t)screen);
  wr32(0x26004, (int32_t)screen);
  wr32(S_SCREEN, (int32_t)screen);
  wr32(M_ANGLES, a0);
  wr32(M_ANGLES + 4, a1);
  wr32(M_ANGLES + 8, a2);
  wr32(S_CAMERA, cx);
  wr32(S_CAMERA + 4, cy);
  wr32(S_CAMERA + 8, cz);

  /* &24A88: sky, 40 bytes repeated over the window, 320 bytes a pass.
   * The level-view pattern is used when the pitch is near &1100.
   */
  d = a1 - 0x1100;
  if (d < 0)
    d = ~d;
  src = (uint32_t)rd32(d < 0x280 ? S_SKY_LEVEL : S_SKY);
  sl = sky;
  if (rd32(S_NOSKY) == 0)
  {
    p = (uint32_t)rd32(0x25E20);
    end = p + (uint32_t)rd32(S_FILL);
    do
    {
      for (i = 0; i < 320; i++, p++)
        *screen_at(p) = rd8(src + (uint32_t)(i % 40));
    }
    while ((int32_t)p < (int32_t)end);
    sl = (int32_t)p;
  }

  model_matrix();
  model_horizon();
  wr32(S_SORTED, 0);
  e = (uint32_t)rd32(S_LIST);
  n = rd32(S_COUNT);
  cam = (uint32_t)rd32(M_CAM);
  camx = rd32(cam);
  camy = rd32(cam + 4);
  camz = rd32(cam + 8);
  wr32(M_VIEW, rd32(S_VIEW_SRC));

  /* &24B38: each display-list entry. Entries of negative type keep their
   * world position and are tested against R10 as the previous entry left
   * it.
   */
  do
  {
    x = rd32(e);
    y = rd32(e + 4);
    z = rd32(e + 8);
    type = rd32(e + 12);
    hd = (uint32_t)rd32(MODELS + (uint32_t)type * 4);
    x += rd32(hd + 0x28);
    y += rd32(hd + 0x2C);
    cull = rd32(hd + 0xC);
    rad = rd32(hd);
    if (camz >= 0x400 && cull < 4)
      continue;
    if (type < 0)
    {
      wr32(S_RAW, x);
      wr32(S_RAW + 4, y);
      wr32(S_RAW + 8, z);
    }
    else
    {
      sh = rd32(M_VIEW) & 0xFF;
      rad -= asr(rad, sh > 31 ? 31 : sh);
      sl = rd32(hd + 0x10);
      x -= camx;
      wr32(S_RAW, x);
      x = iabs(x);
      if (x > rad)
        continue;
      y -= camy;
      wr32(S_RAW + 4, y);
      y = iabs(y);
      if (y > rad)
        continue;
      z -= camz;
      wr32(S_RAW + 8, z);
      z = iabs(z);
    }
    model_rotate(M_MATRIX, S_POS);
    if (rd32(S_POS + 4) < sl)
      continue;

    /* &24BD8: skip models wholly off the screen. */
    project_div(rd32(S_POS), rd32(S_POS + 4), rd32(S_POS + 8), &px, &py);
    px = iabs(px);
    py = iabs(py);
    sb = asr((int32_t)((uint32_t)iabs(sl) * (uint32_t)rd32(M_SCALE)), rd32(M_SHIFT));
    if (px - sb > 0xA0 || py - sb > 0x80)
    {
      wr32(S_CULLED, rd32(S_CULLED) + 1);
      continue;
    }

    /* &24C50: distance for the face thresholds, and the sort key. */
    if (x < y)
      x = y;
    if (x == 0)
      continue;
    if (x < z)
      x = z;
    if (rd32(S_POS + 4) < 0)
      x = (int32_t)(0u - (uint32_t)x);
    x += sl;
    /* &24E28 */
    wr32(S_POS + 4, mul12(rd32(S_RAW + 4), rd32(M_MATRIX)) + mul12(rd32(S_RAW), rd32(M_MATRIX + 4)));
    depth = rd32(S_POS + 4);
    if (rd32(SIN + (uint32_t)rd32(M_ANGLES + 4)) < 0)
      depth = (int32_t)(0u - (uint32_t)depth);
    t = asr((int32_t)((uint32_t)iabs(rd32(hd + 0x24)) * (uint32_t)iabs(rd32(SIN + (uint32_t)rd32(M_ANGLES)))), 12) +
        asr((int32_t)((uint32_t)iabs(rd32(hd + 0x1C)) *
                      (uint32_t)iabs(rd32(SIN + 0x5A0 + (uint32_t)rd32(M_ANGLES)))), 12);
    key = depth + iabs(t);
    if (camz <= 0 && cull == 5)
      continue;
    wr32(e + 0x10, x);
    if (cull == 0 || cull == 2)
    {
      /* ponytail: R10 after a model is drawn is whatever its last
       * face left; kept as it was. Matters only to a following
       * negative-type entry.
       */
      model_draw(e);
    }
    else
    {
      wr32(S_SORTED, 0x24D24); /* str pc: any non-zero value */
      sort_insert(e, key + 0x20000, &sl);
    }
  }
  while (e += 0x14, --n >= 0);

  n = rd32(S_FRAME) - 1;
  wr32(S_FRAME, n < 0 ? 5 : n);
  if (rd32(S_SORTED) != 0)
    sort_draw();
  /* ponytail: OS_Word 4 reads the interval timer into &249E4; left 0. */
  wr32(S_TIMER, 0);
  wr32(S_TIMER + 4, 0);
  ball_tick();
}
