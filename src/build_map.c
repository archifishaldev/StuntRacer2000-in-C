/* build_map.c -- addresses shared by the 1994 and 1998 game modules */

#include "build_map.h"
#include <stddef.h>
#include "sr.h"

struct build_map_entry
{
  uint32_t logical;
  uint32_t physical;
  uint32_t size;
};

#include "build_map.inc"

static uint32_t map_forward(uint32_t address)
{
  size_t low;
  size_t high;
  size_t mid;

  low = 0;
  high = sizeof build_map / sizeof build_map[0];
  while (low < high)
  {
    mid = low + (high - low) / 2;
    if (address < build_map[mid].logical)
      high = mid;
    else if (address >= build_map[mid].logical + build_map[mid].size)
      low = mid + 1;
    else
      return build_map[mid].physical + (address - build_map[mid].logical);
  }
  return address;
}

static uint32_t map_reverse(uint32_t address)
{
  size_t low;
  size_t high;
  size_t mid;

  low = 0;
  high = sizeof build_map / sizeof build_map[0];
  while (low < high)
  {
    mid = low + (high - low) / 2;
    if (address < build_map[mid].physical)
      high = mid;
    else if (address >= build_map[mid].physical + build_map[mid].size)
      low = mid + 1;
    else
      return build_map[mid].logical + (address - build_map[mid].physical);
  }
  return address;
}

uint32_t build_map_address(const struct sr *g, uint32_t address)
{
  return g->build == SR_BUILD_1994 ? map_forward(address) : address;
}

uint32_t build_map_pointer_from_memory(const struct sr *g, uint32_t value)
{
  if (g->build != SR_BUILD_1994 || value >= ARC_MEM_SIZE || (value & 3u) != 0)
    return value;
  return map_reverse(value);
}

uint32_t build_map_pointer_to_memory(const struct sr *g, uint32_t value)
{
  if (g->build != SR_BUILD_1994 || (value & 3u) != 0)
    return value;
  return map_forward(value);
}
