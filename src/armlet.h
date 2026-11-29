/* armlet.h -- ARM interpreter for the compiled dashboard sprites */

#ifndef SR_ARMLET_H
#define SR_ARMLET_H

#include <stdint.h>

struct sr;

/* Run the code at addr with R0-R2 until it returns (MOV PC, LR).
 * Returns 0, or -1 on an instruction it does not handle.
 */
int armlet_call(struct sr *g,
                uint32_t   addr,
                uint32_t   r0,
                uint32_t   r1,
                uint32_t   r2);

#endif
