/* fixmath.c -- ARM arithmetic helpers */

#include "fixmath.h"

/* &26350: signed division R3 = R8 / R1, truncating towards zero.
 * Division by zero gives &7FFFFFFF with the sign of the numerator. */
int32_t arc_div(int32_t num, int32_t den)
{
  uint32_t n;
  uint32_t d;
  uint32_t q;
  int      neg;

  n = num < 0 ? 0u - (uint32_t)num : (uint32_t)num;
  d = den < 0 ? 0u - (uint32_t)den : (uint32_t)den;
  neg = (num < 0) != (den < 0);
  q = d == 0 ? 0x7FFFFFFFu : n / d;
  return neg ? (int32_t)(0u - q) : (int32_t)q;
}
