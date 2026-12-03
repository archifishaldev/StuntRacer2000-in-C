/* build_map.h -- map logical 1998 addresses to the selected game build */

#ifndef SR_BUILD_MAP_H
#define SR_BUILD_MAP_H

#include <stdint.h>

struct sr;

uint32_t build_map_address(const struct sr *g, uint32_t address);
uint32_t build_map_pointer_from_memory(const struct sr *g, uint32_t value);
uint32_t build_map_pointer_to_memory(const struct sr *g, uint32_t value);

#endif
