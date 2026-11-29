/* view.h -- player view (Car_code &5B120) */

#ifndef SR_VIEW_H
#define SR_VIEW_H

#include <stdint.h>

struct sr;

/* &5B120: draw the view of the car record at car into the next screen bank.
 * split is 0 for a full screen, 1 and 2 for the top and bottom halves; dash
 * is the dashboard sprite code; radar_on is 1 for the radar. r4 and r5 are
 * stored for the sound code.
 */
void view_draw(struct sr *g,
               uint32_t   car,
               int32_t    split,
               uint32_t   dash,
               int32_t    radar_on,
               int32_t    r4,
               int32_t    r5);

#endif
