/* hud.c -- race overlay text (Control &70204-&70850) */

#include "hud.h"
#include "car.h"
#include "mem.h"
#include "race.h"

#define CARS 0x6ECF0u
#define P1 0x6FB0Cu
#define H_BASE 0x70C28u   /* the screen base, bank 0 */
#define H_SCREEN 0x70C18u /* the bank being drawn */
#define NUMBER 0x708D8u   /* one-character string for the small font */

/* &73B78: n characters of the big font from the string at s, at screen
 * address at. Each glyph is 16 rows of 16 pixels (an AND and an OR word
 * pair a row); the table at &73AB4 holds its address and its advance.
 */
static void text(struct sr *g, uint32_t at, uint32_t s, int n)
{
  int      i;
  int      c;
  uint32_t glyph;
  int32_t  adv;
  uint32_t p;
  int      row;

  for (i = 0; i < n; i++)
  {
    c = rd8(g, s + (uint32_t)i);
    glyph = (uint32_t)rd32(g, 0x73AB4u + (uint32_t)c * 8);
    adv = rd32(g, 0x73AB8u + (uint32_t)c * 8);
    p = at;
    for (row = 0; row < 16; row++)
    {
      arc_store(g, p, (arc_load(g, p) & (uint32_t)rd32(g, glyph)) | (uint32_t)rd32(g, glyph + 4));
      arc_store(g, p + 4, (arc_load(g, p + 4) & (uint32_t)rd32(g, glyph + 8)) | (uint32_t)rd32(g, glyph + 12));
      glyph += 16;
      p += 0xA0;
    }
    at += (uint32_t)adv;
  }
}

/* &71880: n characters (at least one) from s in the small font, 8 pixels by
 * 8 rows, ORed over the screen at at + bg and written at at, then a ninth row
 * copied plain.
 */
static void small(struct sr *g,
                  uint32_t   at,
                  uint32_t   s,
                  int        n,
                  int32_t    bg,
                  int        glyph_shift)
{
  uint32_t src;
  uint32_t end;
  uint32_t glyph;
  int      row;

  src = at + (uint32_t)bg;
  end = s + (uint32_t)n;
  do
  {
    glyph = 0x71A54u + (uint32_t)((int)rd8(g, s++) + glyph_shift) * 32;
    for (row = 0; row < 8; row++)
    {
      arc_store(g, at, arc_load(g, src) | (uint32_t)rd32(g, glyph));
      glyph += 4;
      at += 0xA0;
      src += 0xA0;
    }
    arc_store(g, at, arc_load(g, src));
    at -= 0x4FC;
    src -= 0x4FC;
  }
  while (s < end);
}

/* &70328: the radar arrow for a nearby car, its colour from the car's
 * model (+&F8) in the table at &70B88.
 */
static void arrow(struct sr *g, uint32_t car, uint32_t at, int left)
{
  uint32_t e;
  int      n;

  e = 0x70B88u + (uint32_t)rd32(g, car + 0xF8) * 16;
  n = rd8(g, e + 0xF);
  if (!left)
    at += (uint32_t)(0x10 - n) * 4;
  small(g, at, e, n, 0, 0);
}

/* A countdown in [t]: while it runs draw n characters of s at at. */
static void flash(struct sr *g, uint32_t t, uint32_t at, uint32_t s, int n)
{
  if (rd32(g, t) == 0)
    return;
  text(g, at, s, n);
  wr32(g, t, rd32(g, t) - 1);
}

/* &70470/&70484: player p's [&708E0 + 4p] digit after the lives drawn last. */
static void tail(struct sr *g, int p)
{
  text(g, (uint32_t)rd32(g, 0x70458) + 0x10, 0x708E0u + (uint32_t)p * 4, 1);
}

/* &70428/&708F4: Killer, player p's lives (the big font's glyph n is the
 * digit n), on the screen's top bank while the car's countdown runs, then
 * the digit from tail.
 */
static void lives(struct sr *g, int p, uint32_t at)
{
  uint32_t n_at;
  uint32_t s;
  int32_t  n;

  n_at = 0x701B0u + (uint32_t)p * 4;
  s = n_at;
  n = rd32(g, n_at);
  if (n >= 10)      /* &70498 */
  {
    wr32(g, 0x7045C, (int32_t)at);
    wr32(g, 0x70460, n / 10);
    wr32(g, 0x70464, n % 10);
    text(g, at, 0x70460, 1);
    at += 8;
    s = 0x70464;
  }
  wr32(g, 0x70458, (int32_t)at);
  text(g, at, s, 1);
  tail(g, p);
}

/* &70630: the second player's half, 0x5000 bytes (128 rows) lower. */
static void second(struct sr *g, uint32_t base)
{
  uint32_t scr;
  uint32_t car;
  uint32_t l;
  uint32_t r;

  scr = (uint32_t)rd32(g, H_SCREEN);
  if (rd32(g, 0x7046C) == 1 || rd32(g, 0x6FC8C) == 7)
  {
    if (rd32(g, 0x6FC8C) != 7)
      return;
    if (rd32(g, 0x701BC) != 0xFF)  /* &708F4 */
      scr = base;
    lives(g, 1, scr + (rd32(g, 0x7046C) != 0 ? 0x80u : (uint32_t)rd32(g, 0x70C1C)));
    return;
  }
  if (rd32(g, 0x7046C) != 0)
    return;
  scr += (uint32_t)rd32(g, 0x70C1C);
  wr32(g, H_SCREEN, (int32_t)scr);
  wr32(g, 0x70458, (int32_t)(scr + 0x80));
  text(g, scr, (uint32_t)rd32(g, 0x6FC24), 7);
  if (rd32(g, 0x6FC8C) == 6)
  {
    tail(g, 1);
    return;
  }
  car = (uint32_t)rd32(g, CARS + (uint32_t)rd32(g, 0x6FB10) * 4);
  if (rd32(g, 0x70BE8) != 0)
  {
    /* P1's countdown already ran this frame: P2 looks at 0. */
    if (rd32(g, 0x70B70) == 0)
    {
      car_nearest(g, car, &l, &r);
      wr32(g, 0x70B7C, (int32_t)l);
      wr32(g, 0x70B80, (int32_t)r);
    }
    if (rd32(g, 0x70B7C) != 0)
      arrow(g, (uint32_t)rd32(g, 0x70B7C), scr + 0x10E0, 1);
    if (rd32(g, 0x70B80) != 0)
      arrow(g, (uint32_t)rd32(g, 0x70B80), scr + 0x1140 - 4, 0);  /* &7071C: 15 - n */
  }
  flash(g, 0x703F8, scr + 0x66, (uint32_t)rd32(g, 0x6FC1C), 8);
  flash(g, 0x70400, scr + 0x50, 0x70B4C, 2);
  if (rd32(g, 0x708DC) != 0 && rd32(g, car + 0x18) == 0)
  {
    wr32(g, NUMBER, rd32(g, 0x70260) - rd32(g, 0x6FC34) + 0x10);
    small(g, scr + 0x4AD8, NUMBER, 0, 0, 0);
    if (rd32(g, 0x70BE8) != 0)
    {
      wr32(g, NUMBER, rd32(g, car + 0x118) + 0x10);
      small(g, scr + 0x4AE0, NUMBER, 0, 0, 0);
    }
  }
  flash(g, 0x70408, base + 0x5050, 0x70B6C, 2);
}

static void first(struct sr *g, uint32_t scr, uint32_t car, uint32_t base);

/* &717D8 with no offsets: message m of the Messages file (&6C254), lines
 * of (row, column byte, length, glyphs) ended by &FF, in the small font.
 * The clipping of the first line's top 8 rows never bites on the messages
 * drawn here.
 */
static void message(struct sr *g, uint32_t at, int m)
{
  uint32_t p;
  uint32_t y;
  int      n;

  p = 0x6C254u + (uint32_t)rd32(g, 0x6C254u + (uint32_t)m * 4);
  while (rd8(g, p) != 0xFF)
  {
    y = rd8(g, p) * 8u;
    n = rd8(g, p + 2);
    if (y >= 0xF6)
      return;
    if (n > 0)
      small(g, at + rd8(g, p + 1) + y * 0xA0, p + 3, n, 0,
            g->build == SR_BUILD_1994 ? -3 : 0);
    p += 3 + (uint32_t)n;
  }
}

/* &70234-&702DC: a replay's controls and captions. A camera key (1-7)
 * follows a car in the race, or the split view; paused, left Alt rewinds,
 * right Alt steps 3 frames and Shift-right Alt 20. The caption glyph goes
 * in [&6FC61]; "R" ([&6FC60]) marks a replay below session state 10.
 */
static void replay(struct sr *g, uint32_t scr, uint32_t base)
{
  int32_t k;
  int     caption;

  k = rd32(g, 0x75050);
  caption = 0;
  if (k == 0xFF)
  {
    if (rd32(g, 0x75054) != 0)
    {
      wr8(g, 0x6FC61, 0xC);
      caption = 1;
    }
  }
  else if (k <= 6)      /* &70938 */
  {
    if (k == 6 ? rd32(g, 0x6FB50) == 1
        : k == rd32(g, P1) || k == rd32(g, 0x6FB10) || rd32(g, 0x75024u + (uint32_t)k * 4) != 0)
    {
      wr32(g, 0x6FC14, k);
      wr8(g, 0x6FC61, (uint8_t)(k < 6 ? k + 1 : 2));
      caption = 1;
    }
  }
  else if (k == 0xB || k == 0xD)
  {
    wr8(g, 0x6FC61, 0xE);
    race_rewind(g);
    caption = 1;
  }
  else if (k == 0xC)
  {
    wr8(g, 0x6FC61, 0xF);
    race_run(g, 3, 1, 1);
    caption = 1;
  }
  else if (k == 0xE)
  {
    wr8(g, 0x6FC61, 0x10);
    race_run(g, 0x14, 1, 1);
    caption = 1;
  }
  if (caption)
    text(g, scr + 0x40, 0x6FC61, 1);
  if (rd32(g, 0x6FC8C) < 10)
    text(g, base + 0x38, 0x6FC60, 1);
  /* &6F070: the end of the recording. The original draws it once, into
   * bank 0, as race_run starts; here it goes over every frame drawn.
   */
  if (rd32(g, 0x75058) >= rd32(g, 0x7BDF0) && (rd32(g, 0x6FC8C) == 3 || rd32(g, 0x6FC8C) == 4))
    message(g, scr, 4);
}

void hud_draw(struct sr *g)
{
  uint32_t base;
  uint32_t scr;
  int32_t  n;
  uint32_t car;
  uint32_t l;
  uint32_t r;

  base = (uint32_t)rd32(g, (uint32_t)rd32(g, 0x703EC));
  wr32(g, H_BASE, (int32_t)base);
  scr = base + (uint32_t)rd32(g, 0x5AD78) * 0xA000;
  wr32(g, H_SCREEN, (int32_t)scr);
  wr32(g, 0x70C30, (int32_t)scr);
  if (rd32(g, 0x6FB18) != 0)
    replay(g, scr, base);
  car = (uint32_t)rd32(g, CARS + (uint32_t)rd32(g, P1) * 4);
  if (rd32(g, 0x70BE8) != 0)
  {
    n = rd32(g, 0x70B70) - 1;
    wr32(g, 0x70B70, n < 0 ? 7 : n);
    if (n < 0)
    {
      car_nearest(g, car, &l, &r);
      wr32(g, 0x70B74, (int32_t)l);
      wr32(g, 0x70B78, (int32_t)r);
    }
    if (rd32(g, 0x70B74) != 0)
      arrow(g, (uint32_t)rd32(g, 0x70B74), scr + 0x10E0, 1);
    if (rd32(g, 0x70B78) != 0)
      arrow(g, (uint32_t)rd32(g, 0x70B78), scr + 0x1140, 0);
  }
  if (rd32(g, 0x6FC8C) == 7)
  {
    lives(g, 0, rd32(g, 0x701B8) != 0xFF ? base : scr);
  }
  else
  {
    text(g, scr, (uint32_t)rd32(g, 0x6FC20), 7);
    if (rd32(g, 0x6FC8C) == 6)
      tail(g, 0);
    else
      first(g, scr, car, base);
  }
  if (rd32(g, 0x6FB18) != 1 && rd32(g, 0x701A4) == 2)
    second(g, base);
}

/* &703AC-&70614: the rest of player 1's text. */
static void first(struct sr *g, uint32_t scr, uint32_t car, uint32_t base)
{
  flash(g, 0x703F4, scr + 0x66, (uint32_t)rd32(g, 0x6FC18), 8);
  flash(g, 0x703FC, scr + 0x50, 0x70B48, 2);
  if (rd32(g, 0x708DC) != 0 && rd32(g, car + 0x18) == 0)
  {
    wr32(g, NUMBER, rd32(g, 0x70260) - rd32(g, 0x6FC30) + 0x10);
    small(g, scr + (rd32(g, 0x6FB50) == 0 ? 0x8D20u : 0x4AD8u), NUMBER, 0, 0, 0);
    if (rd32(g, 0x70BE8) != 0)
    {
      wr32(g, NUMBER, rd32(g, car + 0x118) + 0x10);
      small(g, scr + (rd32(g, 0x6FB50) == 0 ? 0x94A0u : 0x4AE0u), NUMBER, 0, 0, 0);
    }
  }
  flash(g, 0x70404, base + 0x50, 0x70B68, 2);
}

/* ----- the start sign (&71388) ----- */

/* Pixel x, y of the screen at scr in colour c (mode 9: two a byte, the even
 * one in the low nibble).
 */
static void dot(struct sr *g, uint32_t scr, int x, int y, int c)
{
  uint8_t *p;

  if (x < 0 || x >= 320 || y < 0 || y >= 256)
    return;
  p = screen_at(g, scr + (uint32_t)(y * 160 + x / 2));
  *p = (uint8_t)(x & 1 ? (*p & 0x0F) | c << 4 : (*p & 0xF0) | c);
}

/* PLOT 85: the triangle with corners in OS units (y up), origin oy. */
static void triangle(struct sr *g, uint32_t scr, const int *v, int oy, int c)
{
  int pt[6];
  int i;
  int top;
  int bottom;
  int y;
  int lo;
  int hi;
  int a;
  int b;
  int x;

  for (i = 0; i < 3; i++)
  {
    pt[2 * i] = v[2 * i] >> 2;
    pt[2 * i + 1] = (1023 - v[2 * i + 1] - oy) >> 2;
  }
  top = pt[1] < pt[3] ? pt[1] : pt[3];
  top = top < pt[5] ? top : pt[5];
  bottom = pt[1] > pt[3] ? pt[1] : pt[3];
  bottom = bottom > pt[5] ? bottom : pt[5];
  for (y = top; y <= bottom; y++)
  {
    lo = 320;
    hi = -1;
    for (i = 0; i < 3; i++)
    {
      a = 2 * i;
      b = 2 * ((i + 1) % 3);
      if ((y < pt[a + 1] && y < pt[b + 1]) || (y > pt[a + 1] && y > pt[b + 1]))
        continue;
      x = pt[a + 1] == pt[b + 1] ? pt[b] : pt[a] + (y - pt[a + 1]) * (pt[b] - pt[a]) / (pt[b + 1] - pt[a + 1]);
      lo = x < lo ? x : lo;
      hi = x > hi ? x : hi;
    }
    for (x = lo; x <= hi; x++)
      dot(g, scr, x, y, c);
  }
}

/* VDU 5 with VDU 23,17,7 (50 by 40 pixels): SRText's character ch with its
 * top left at x, y (OS units), origin oy.
 */
static void big(struct sr *g,
                uint32_t   scr,
                int        x,
                int        y,
                int        oy,
                int        ch,
                int        c)
{
  int i;
  int j;

  x >>= 2;
  y = (1023 - y - oy) >> 2;
  for (j = 0; j < 40; j++)
    for (i = 0; i < 50; i++)
      if (g->text[ch][j / 5] << (i * 8 / 50) & 0x80)
        dot(g, scr, x + i, y + j, c);
}

void hud_start(struct sr *g, int n)
{
  static const int half[4][6] =
  {
    { 640, 970, 404, 812, 640, 654 }, { 640, 970, 876, 812, 640, 654 },
    { 640, 940, 434, 812, 640, 684 }, { 640, 940, 846, 812, 640, 684 }
  };
  static const int colour[4] = { 11, 10, 0, 0 };
  static const int shadow[4][2] = { { 554, 848 }, { 566, 880 }, { 548, 880 }, { 548, 880 } };
  static const int face[4][2] = { { 546, 858 }, { 558, 890 }, { 540, 890 }, { 540, 890 } };
  uint32_t scr;
  int      oy;
  int      inner;
  int      i;
  int      ch;

  scr = ARC_SCREEN + 0xA000;  /* the VDU's bank, where race_step drew */
  /* VDU 29: two players (not the tag game) take the sign down 226 */
  oy = rd32(g, 0x701A4) == 2 && rd32(g, 0x7046C) == 0 ? -226 : 0;
  inner = n == 3 ? 0 : n == 0 ? 3 : 7;
  for (i = 0; i < 4; i++)
    triangle(g, scr, half[i], oy, i < 2 ? colour[i] : inner);
  ch = n == 0 ? 0xB2 : '0' + n;
  big(g, scr, shadow[n][0], shadow[n][1], oy, ch, 9);
  big(g, scr, face[n][0], face[n][1], oy, ch, n == 0 ? 12 : 15);
}
