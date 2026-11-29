/* mem.c -- the game state */

#include <stdlib.h>
#include "mem.h"

struct sr *sr_new(void)
{
  struct sr *g;

  g = calloc(1, sizeof *g);
  if (g == NULL)
    return NULL;
  g->snd.voices_on = SND_CHANNELS;
  g->snd.master = 4096;
  return g;
}

void sr_free(struct sr *g)
{
  if (g == NULL)
    return;
  free(g->music.song);
  free(g->music.arena);
  free(g);
}

uint8_t *sr_mem(struct sr *g)
{
  return g->mem;
}

uint8_t *sr_screen(struct sr *g)
{
  return g->screen;
}

uint8_t *sr_keys(struct sr *g)
{
  return g->key_state;
}

int32_t *sr_snd_log(struct sr *g, int32_t **nlog, char **names)
{
  *nlog = &g->snd.nlog;
  *names = &g->snd.log_name[0][0];
  return &g->snd.log[0][0];
}
