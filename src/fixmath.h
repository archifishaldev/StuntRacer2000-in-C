/* fixmath.h -- ARM arithmetic helpers */

#ifndef SR_FIXMATH_H
#define SR_FIXMATH_H

#include <stdint.h>

int32_t arc_div(int32_t num, int32_t den);

/* ARM ASR on a signed value; C leaves >> of negative values implementation-defined. */
static inline int32_t asr(int32_t v, int n)
{
  return v < 0 ? ~(~v >> n) : v >> n;
}

/* ARM SUBS then RSBMI #0: the absolute value, wrapping at -2^31. */
static inline int32_t iabs(int32_t v)
{
  return v < 0 ? (int32_t)(0u - (uint32_t)v) : v;
}

#endif
