/* test_mem.c -- tests for build-specific pointer mapping */

/* Pointer words map between the 1994 and 1998 address layouts. Scalar words
 * keep their exact value in both builds, even when it looks like an address.
 */
#include <assert.h>
#include <stdio.h>
#include "../src/mem.h"

static void test_build(enum sr_build build)
{
  const uint32_t logical = 0x6E09Cu;
  const uint32_t physical = 0x6E0A8u;
  const uint32_t field = 0x6E064u;
  struct sr    *g;

  g = sr_new();
  assert(g != NULL);
  g->build = build;

  if (build == SR_BUILD_1994)
  {
    assert(build_map_address(g, logical) == physical);
    assert(build_map_pointer_from_memory(g, physical) == logical);
    assert(build_map_pointer_to_memory(g, logical) == physical);
  }
  else
  {
    assert(build_map_address(g, logical) == logical);
    assert(build_map_pointer_from_memory(g, physical) == physical);
    assert(build_map_pointer_to_memory(g, logical) == logical);
  }

  /* A numeric value that resembles a mapped pointer must remain unchanged. */
  wr32(g, field, (int32_t)physical);
  assert((uint32_t)rd32(g, field) == physical);
  assert(rdptr(g, field) == (build == SR_BUILD_1994 ? logical : physical));

  /* Pointer helpers store physical 1994 addresses and read logical ones back. */
  wrptr(g, field, logical);
  assert((uint32_t)rd32(g, field) == (build == SR_BUILD_1994 ? physical : logical));
  assert(rdptr(g, field) == logical);
  /* An unaligned pointer into a mapped span maps too (byte pointers). */
  assert(build_map_pointer_to_memory(g, logical + 1) == (build == SR_BUILD_1994 ? physical + 1 : logical + 1));
  assert(build_map_pointer_from_memory(g, physical + 1) == (build == SR_BUILD_1994 ? logical + 1 : physical + 1));
  assert(build_map_pointer_from_memory(g, ARC_SCREEN) == ARC_SCREEN);
  assert(build_map_pointer_to_memory(g, ARC_SCREEN) == ARC_SCREEN);

  sr_free(g);
}

int main(void)
{
  test_build(SR_BUILD_1994);
  test_build(SR_BUILD_1998);
  puts("mem ok");
  return 0;
}
