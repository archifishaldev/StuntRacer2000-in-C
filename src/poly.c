/* poly.c -- polygon, line and pixel drawing (Poly_Code &C480-&D880) */

/* Poly_Code polygon, line and pixel drawing (&C480-&D880).
 *
 * The state lives where the ARM code keeps it, in its literal pools:
 *   [&C68C] screen address, [&C690] window width - 1, [&C694] height - 1,
 *   [&C698] first row, [&C69C] last row, [&C6A0] points, [&C6A4] colour.
 * Edges are walked into a table of (left, right) x pairs, one per row, at
 * &B824. The span writers (tables at &CC24) are unrolled code; poly_span does
 * the same job.
 */
#include "poly.h"
#include "fixmath.h"
#include "mem.h"

#define P_SCREEN 0xC68Cu
#define P_W 0xC690u
#define P_H 0xC694u
#define P_TOP 0xC698u
#define P_BOTTOM 0xC69Cu
#define P_PTS 0xC6A0u
#define P_COLOUR 0xC6A4u
#define EDGE_L 0xB824u
#define EDGE_R 0xB828u
#define ROW 0xA0

static int32_t shl(int32_t v, int n)
{
  return (int32_t)((uint32_t)v << n);
}

static int32_t clamp(int32_t v, int32_t hi)
{
  if (v < 0)
    v = 0;
  if (v > hi)
    v = hi;
  return v;
}

/* x - dx * t >> 13, with the magnitude multiplied as the ARM code does. */
static int32_t lerp_back(int32_t x0, int32_t x1, int32_t t)
{
  int32_t dx;
  int32_t m;

  dx = x1 - x0;
  m = (int32_t)((uint32_t)t * (uint32_t)(dx < 0 ? -dx : dx));
  if (dx < 0)
    m = -m;
  return x1 - asr(m, 13);
}

static void put_nibble(struct sr *g, uint32_t row, int32_t x, int nib)
{
  uint8_t *p = screen_at(g, row + (uint32_t)asr(x, 1));

  if (x & 1)
    *p = (uint8_t)((*p & 0x0F) | nib << 4);
  else
    *p = (uint8_t)((*p & 0xF0) | nib);
}

/* The span writers: pixels x .. x + width, none when width is 0. Whole bytes
 * take pat. A lone odd first pixel or even last pixel comes from edge instead:
 * its low nibble for the first, its high nibble for the last.
 */
static void poly_span(struct sr *g,
                      uint32_t   row,
                      int32_t    x,
                      int32_t    width,
                      int        pat,
                      int        edge)
{
  int32_t end;
  int32_t i;

  if (width == 0)
    return;
  end = x + width;
  for (i = x; i <= end; i++)
  {
    if (i == x && (i & 1))
      put_nibble(g, row, i, edge & 0xF);
    else if (i == end && !(i & 1))
      put_nibble(g, row, i, edge >> 4);
    else
      put_nibble(g, row, i, i & 1 ? pat >> 4 : pat & 0xF);
  }
}

void poly_window(struct sr *g, uint32_t screen, int32_t w, int32_t h)
{
  wr32(g, P_SCREEN, (int32_t)screen);
  wr32(g, P_W, w);
  wr32(g, P_H, h);
}

/* &D1A0: edge from (x0, y0) to (x1, y1), all inside the window. Upward edges
 * fill the left column, downward ones the right column.
 */
static void edge(struct sr *g,
                 int32_t    x0,
                 int32_t    y0,
                 int32_t    x1,
                 int32_t    y1)
{
  int32_t  dy;
  int32_t  step;
  uint32_t a;
  int32_t  x;
  int32_t  n;

  dy = y0 - y1;
  step = arc_div(shl(x1 - x0, 13), dy);
  x = shl(x0, 13);
  if (dy > 0)
  {
    a = EDGE_L + (uint32_t)y0 * 8;
    for (n = dy; ; n--)
    {
      wr32(g, a, asr(x, 13));
      if (n == 0)
        break;
      a -= 8;
      x += step;
    }
  }
  else if (dy < 0)
  {
    a = EDGE_R + (uint32_t)y0 * 8;
    for (n = -dy; ; n--)
    {
      wr32(g, a, asr(x, 13));
      if (n == 0)
        break;
      a += 8;
      x -= step;
    }
  }
  else
  {
    a = EDGE_L + (uint32_t)y0 * 8;
    wr32(g, a, x0 < x1 ? x0 : x1);
    wr32(g, a + 4, x0 < x1 ? x1 : x0);
  }
}

/* &CF80: as edge(), clipped to rows 0..h and with x clamped to 0..w. */
static void edge_clip(struct sr *g,
                      int32_t    x0,
                      int32_t    y0,
                      int32_t    x1,
                      int32_t    y1,
                      int32_t    w,
                      int32_t    h)
{
  int32_t  dy;
  int32_t  step;
  int32_t  lo;
  int32_t  hi;
  uint32_t a;
  int32_t  x;
  int32_t  n;

  dy = y0 - y1;
  step = arc_div(shl(x1 - x0, 13), dy);
  if (dy > 0)
  {
    if (y1 > h || y0 < 0)
      return;
    x = x0;
    if (y0 > h)
    {
      x = lerp_back(x0, x1, arc_div(shl(h - y1, 13), dy));
      y0 = h;
    }
    a = EDGE_L + (uint32_t)y0 * 8;
    x = shl(x, 13);
    lo = y1 < 0 ? 0 : y1;
    for (n = y0 - lo; ; n--)
    {
      wr32(g, a, clamp(asr(x, 13), w));
      if (n == 0)
        break;
      a -= 8;
      x += step;
    }
  }
  else if (dy < 0)
  {
    if (y1 < 0 || y0 > h)
      return;
    x = x0;
    if (y0 < 0)
    {
      x = lerp_back(x0, x1, arc_div(shl(y1, 13), y1 - y0));
      y0 = 0;
    }
    a = EDGE_R + (uint32_t)y0 * 8;
    x = shl(x, 13);
    hi = y1 > h ? h : y1;
    for (n = hi - y0; ; n--)
    {
      wr32(g, a, clamp(asr(x, 13), w));
      if (n == 0)
        break;
      x -= step;
      a += 8;
    }
  }
  else
  {
    if (y1 < 0 || y1 > h)
      return;
    a = EDGE_L + (uint32_t)y0 * 8;
    if (x0 > x1)
    {
      x = x0;
      x0 = x1;
      x1 = x;
    }
    wr32(g, a, clamp(x0, w));
    wr32(g, a + 4, clamp(x1, w));
  }
}

/* &D160 / &CF40: a line edge always runs upwards, one row at least. */
static void line_edge(struct sr *g,
                      int32_t    x0,
                      int32_t    y0,
                      int32_t    x1,
                      int32_t    y1,
                      int        clip,
                      int32_t    w,
                      int32_t    h)
{
  int32_t t;

  if (y1 > y0)
  {
    t = y0;
    y0 = y1;
    y1 = t;
    t = x0;
    x0 = x1;
    x1 = t;
  }
  else if (y1 == y0)
  {
    y0++;
  }
  if (clip)
    edge_clip(g, x0, y0, x1, y1, w, h);
  else
    edge(g, x0, y0, x1, y1);
}

/* &CA80: fill rows top..bottom between the two edge columns. */
static void fill(struct sr *g)
{
  int32_t  top;
  int32_t  rows;
  uint32_t a;
  uint32_t row;
  int      pat;
  int32_t  l;
  int32_t  r;
  int32_t  t;

  pat = rd8(g, P_COLOUR);
  top = rd32(g, P_TOP);
  rows = rd32(g, P_BOTTOM) - top;
  a = EDGE_L + (uint32_t)top * 8;
  row = (uint32_t)rd32(g, P_SCREEN) + (uint32_t)top * ROW;
  for (;;)
  {
    l = rd32(g, a);
    r = rd32(g, a + 4);
    a += 8;
    if (l > r)
    {
      t = l;
      l = r;
      r = t;
    }
    poly_span(g, row, l, r - l, pat, (pat >> 4 | pat << 4) & 0xFF);
    if (--rows < 0)
      break;
    pat = (pat >> 4 | pat << 4) & 0xFF;
    row += ROW;
  }
}

/* &CDB0: a line fills from each row's x to the next row's, solid colour. */
static void fill_line(struct sr *g)
{
  int32_t  top;
  int32_t  rows;
  uint32_t a;
  uint32_t row;
  int      pat;
  int32_t  l;
  int32_t  r;
  int32_t  t;

  pat = rd8(g, P_COLOUR);
  top = rd32(g, P_TOP);
  rows = rd32(g, P_BOTTOM) - top - 1;
  a = EDGE_L + (uint32_t)top * 8;
  row = (uint32_t)rd32(g, P_SCREEN) + (uint32_t)top * ROW;
  for (;;)
  {
    l = rd32(g, a);
    r = rd32(g, a + 8);
    a += 8;
    if (l > r)
    {
      t = l;
      l = r;
      r = t;
    }
    if (r - l - 1 < 1)
      *screen_at(g, row + (uint32_t)asr(l, 1)) = (uint8_t)pat;
    else
      poly_span(g, row, l, r - l - 1, pat, pat);
    if (--rows < 0)
      break;
    row += ROW;
  }
}

void poly_draw(struct sr *g, uint32_t pts, int32_t colour, int32_t n)
{
  int32_t  w;
  int32_t  h;
  int32_t  i;
  int32_t  cnt;
  int32_t  x;
  int32_t  y;
  int32_t  top;
  int32_t  bottom;
  int32_t  left;
  int32_t  right;
  int      inside;
  uint32_t p;

  w = rd32(g, P_W);
  h = rd32(g, P_H);
  for (i = 0; i < (n > 4 ? 16 : 8); i++)
    wr32(g, pts + (uint32_t)i * 4, rd32(g, pts + (uint32_t)i * 4) + asr(i & 1 ? h : w, 1));

  /* Bounding box. Counts outside 2..8 fall through all eight points. */
  cnt = n >= 2 && n <= 8 ? n : 8;
  top = bottom = rd32(g, pts + 4);
  left = right = rd32(g, pts);
  for (i = 1; i < cnt; i++)
  {
    x = rd32(g, pts + (uint32_t)i * 8);
    y = rd32(g, pts + (uint32_t)i * 8 + 4);
    if (y < top)
      top = y;
    if (y > bottom)
      bottom = y;
    if (x < left)
      left = x;
    if (x > right)
      right = x;
  }
  if (bottom < 0 || right < 0 || top > h || left > w)
    return;

  wr32(g, pts + (uint32_t)n * 8, rd32(g, pts));
  wr32(g, pts + (uint32_t)n * 8 + 4, rd32(g, pts + 4));
  inside = top >= 0 && bottom <= h && left >= 0 && right <= w;
  if (!inside)
  {
    top = top < 0 ? 0 : top;
    bottom = bottom > h ? h : bottom;
  }
  wr32(g, P_TOP, top);
  wr32(g, P_BOTTOM, bottom);
  if (inside || n == 2)
    wr32(g, P_COLOUR, colour);
  else
    wr8(g, P_COLOUR, (uint8_t)colour);
  wr32(g, P_PTS, (int32_t)pts);

  if (n == 2)
  {
    line_edge(g, rd32(g, pts), rd32(g, pts + 4), rd32(g, pts + 8), rd32(g, pts + 12), !inside, w, h);
    fill_line(g);
    return;
  }
  cnt = n >= 3 && n <= 7 ? n : 8;
  for (i = 0; i < cnt; i++)
  {
    p = pts + (uint32_t)i * 8;
    if (inside)
      edge(g, rd32(g, p), rd32(g, p + 4), rd32(g, p + 8), rd32(g, p + 12));
    else
      edge_clip(g, rd32(g, p), rd32(g, p + 4), rd32(g, p + 8), rd32(g, p + 12), w, h);
  }
  fill(g);
}

void poly_plot(struct sr *g, int32_t x, int32_t y, int32_t colour)
{
  int32_t w;
  int32_t h;

  w = rd32(g, P_W);
  h = rd32(g, P_H);
  x += asr(w, 1);
  y += asr(h, 1);
  if (x < 0 || y < 0 || x >= w || y >= h)
    return;
  *screen_at(g, (uint32_t)rd32(g, P_SCREEN) + (uint32_t)y * ROW + (uint32_t)asr(x, 1)) = (uint8_t)colour;
}

/* &C4C4: filled ellipse at x, y with half-height ry and half-width rx. Each
 * row's half-width comes from the quarter-circle table at &C048.
 */
void poly_ellipse(struct sr *g,
                  int32_t    x,
                  int32_t    y,
                  int32_t    ry,
                  int32_t    rx,
                  int32_t    colour)
{
  int32_t w;
  int32_t h;
  int32_t top;
  int32_t bottom;
  int32_t sx;
  int32_t step;
  int32_t i;
  int32_t dx;
  int32_t l;
  int32_t r;
  int32_t row;

  w = rd32(g, P_W);
  h = rd32(g, P_H);
  x += asr(w, 1);
  y += asr(h, 1);
  bottom = y + ry;
  if (bottom < 0 || x + rx < 0 || x - rx > w)
    return;
  wr8(g, P_COLOUR, (uint8_t)colour);
  top = y - ry;
  if (top > h || ry <= 0)
    return;
  wr32(g, P_TOP, top < 0 ? 0 : top);
  wr32(g, P_BOTTOM, bottom > h ? h : bottom);
  sx = arc_div(shl(rx, 10), 0x100);
  step = arc_div(0x40000, ry);
  for (i = 0; i <= ry; i++)
  {
    dx = asr((int32_t)((uint32_t)rd32(g, 0xC048u + (uint32_t)asr((int32_t)((uint32_t)i * (uint32_t)step), 10) * 4) * (uint32_t)sx), 10);
    l = clamp(x - dx, w);
    r = clamp(x + dx, w);
    row = y + i;
    if (row >= 0 && row <= h)
    {
      wr32(g, EDGE_L + (uint32_t)row * 8, l);
      wr32(g, EDGE_R + (uint32_t)row * 8, r);
    }
    row = y - i;
    if (row >= 0 && row <= h)
    {
      wr32(g, EDGE_L + (uint32_t)row * 8, l);
      wr32(g, EDGE_R + (uint32_t)row * 8, r);
    }
  }
  fill(g);
}
