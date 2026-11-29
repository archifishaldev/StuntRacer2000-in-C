/* armlet.c -- ARM interpreter for the compiled dashboard sprites */

/* A small ARM interpreter for the dashboard graphics.
 *
 * DashBd1 and DashBd2 hold compiled sprites: ARM code that copies and masks
 * runs of words onto the screen. They are game data, not part of this
 * repository, so the C runs them as loaded instead of translating them.
 * Only the instructions they use are handled: data processing (immediate or
 * register with an immediate shift), single and multiple loads and stores,
 * and branches.
 */
#include "armlet.h"
#include "mem.h"

#define RETURN 0x0FFFFFFCu

struct cpu
{
  uint32_t r[16];
  int n, z, c, v;
};

static int cond(const struct cpu *s, uint32_t op)
{
  switch (op >> 28)
  {
  case 0x0:
    return s->z;
  case 0x1:
    return !s->z;
  case 0x2:
    return s->c;
  case 0x3:
    return !s->c;
  case 0x4:
    return s->n;
  case 0x5:
    return !s->n;
  case 0x6:
    return s->v;
  case 0x7:
    return !s->v;
  case 0x8:
    return s->c && !s->z;
  case 0x9:
    return !s->c || s->z;
  case 0xA:
    return s->n == s->v;
  case 0xB:
    return s->n != s->v;
  case 0xC:
    return !s->z && s->n == s->v;
  case 0xD:
    return s->z || s->n != s->v;
  case 0xE:
    return 1;
  default:
    return 0;
  }
}

/* Register read with the pipeline: PC reads as the instruction address + 8. */
static uint32_t reg(const struct cpu *s, uint32_t n, uint32_t pc)
{
  return n == 15 ? pc + 8 : s->r[n];
}

static uint32_t operand2(const struct cpu *s, uint32_t op, uint32_t pc)
{
  uint32_t v;
  uint32_t sh;

  if (op & (1u << 25))
  {
    sh = (op >> 7) & 0x1E;
    v = op & 0xFF;
    return sh ? v >> sh | v << (32 - sh) : v;
  }
  v = reg(s, op & 15, pc);
  sh = (op >> 7) & 31;
  switch ((op >> 5) & 3)
  {
  case 0:
    return v << sh;
  case 1:
    return sh ? v >> sh : 0;
  case 2:
    return sh ? (uint32_t)((int32_t)v >> sh) : (uint32_t)((int32_t)v >> 31);
  default:
    return sh ? v >> sh | v << (32 - sh) : v;
  }
}

static void flags_sub(struct cpu *s, uint32_t a, uint32_t b, uint32_t r)
{
  s->n = r >> 31;
  s->z = r == 0;
  s->c = a >= b;
  s->v = ((a ^ b) & (a ^ r)) >> 31;
}

static void flags_add(struct cpu *s, uint32_t a, uint32_t b, uint32_t r)
{
  s->n = r >> 31;
  s->z = r == 0;
  s->c = r < a;
  s->v = (~(a ^ b) & (a ^ r)) >> 31;
}

static int data(struct cpu *s, uint32_t op, uint32_t pc)
{
  uint32_t a;
  uint32_t b;
  uint32_t r;
  uint32_t rd;
  int set;

  a = reg(s, (op >> 16) & 15, pc);
  b = operand2(s, op, pc);
  rd = (op >> 12) & 15;
  set = (op >> 20) & 1;
  switch ((op >> 21) & 15)
  {
  case 0x0:
    r = a & b;
    break;
  case 0x1:
    r = a ^ b;
    break;
  case 0x2:
    r = a - b;
    if (set) flags_sub(s, a, b, r);
    break;
  case 0x3:
    r = b - a;
    if (set) flags_sub(s, b, a, r);
    break;
  case 0x4:
    r = a + b;
    if (set) flags_add(s, a, b, r);
    break;
  case 0xA:
    flags_sub(s, a, b, a - b);
    return 0;
  case 0xB:
    flags_add(s, a, b, a + b);
    return 0;
  case 0xC:
    r = a | b;
    break;
  case 0xD:
    r = b;
    break;
  case 0xE:
    r = a & ~b;
    break;
  case 0xF:
    r = ~b;
    break;
  default:
    return -1;
  }
  if (set && ((op >> 21) & 15) != 0x2 && ((op >> 21) & 15) != 0x3 && ((op >> 21) & 15) != 0x4)
  {
    s->n = r >> 31;
    s->z = r == 0;
  }
  s->r[rd] = rd == 15 ? r & 0x03FFFFFCu : r;
  return 0;
}

static void single(struct sr *g, struct cpu *s, uint32_t op, uint32_t pc)
{
  uint32_t base;
  uint32_t off;
  uint32_t a;
  uint32_t rd;

  base = reg(s, (op >> 16) & 15, pc);
  off = op & 0xFFF;
  if (!(op & (1u << 23)))
    off = 0u - off;
  a = op & (1u << 24) ? base + off : base;
  rd = (op >> 12) & 15;
  if (op & (1u << 20))
    s->r[rd] = arc_load(g, a);
  else
    arc_store(g, a, reg(s, rd, pc) + (rd == 15 ? 4 : 0));
  if (!(op & (1u << 24)) || (op & (1u << 21)))
    s->r[(op >> 16) & 15] = base + off;
}

/* Increment-after only, as the sprites use. */
static void multiple(struct sr *g, struct cpu *s, uint32_t op, uint32_t pc)
{
  uint32_t rn;
  uint32_t a;
  uint32_t i;

  rn = (op >> 16) & 15;
  a = reg(s, rn, pc);
  for (i = 0; i < 16; i++)
  {
    if (!(op & (1u << i)))
      continue;
    if (op & (1u << 20))
      s->r[i] = arc_load(g, a);
    else
      arc_store(g, a, reg(s, i, pc));
    a += 4;
  }
  if ((op & (1u << 21)) && !((op & (1u << 20)) && (op & (1u << rn))))
    s->r[rn] = a;
}

int armlet_call(struct sr *g,
                uint32_t   addr,
                uint32_t   r0,
                uint32_t   r1,
                uint32_t   r2)
{
  struct cpu s = { { 0 }, 0, 0, 0, 0 };
  uint32_t pc;
  uint32_t op;
  long     steps;

  s.r[0] = r0;
  s.r[1] = r1;
  s.r[2] = r2;
  s.r[14] = RETURN;
  s.r[15] = addr;
  for (steps = 0; steps < 10000000L; steps++)
  {
    pc = s.r[15] & 0x03FFFFFCu;
    if (pc == (RETURN & 0x03FFFFFCu))
      return 0;
    op = arc_load(g, pc);
    s.r[15] = pc + 4;
    if (!cond(&s, op))
      continue;
    switch ((op >> 25) & 7)
    {
    case 0:
      if ((op & 0x90) == 0x90)
        return -1;  /* multiply, swap, halfword: unused */
    /* fall through */
    case 1:
      if (data(&s, op, pc))
        return -1;
      break;
    case 2:
    case 3:
      single(g, &s, op, pc);
      break;
    case 4:
      if ((op & (7u << 22)) != (1u << 23))
        return -1;  /* only IA without S */
      multiple(g, &s, op, pc);
      break;
    case 5:
      if (op & (1u << 24))
        s.r[14] = pc + 4;
      s.r[15] = pc + 8 + (uint32_t)((int32_t)(op << 8) >> 6);
      break;
    default:
      return -1;
    }
  }
  return -1;
}
