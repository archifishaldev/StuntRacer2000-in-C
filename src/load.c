/* load.c -- game files and the front end's race settings */

/* The game files and the front end's race settings (runimage lines 40-260,
 * PROCq, PROC`a, FNi and PROCIa).
 */
#include "load.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "addr.h"
#include "mem.h"
#include "unpack.h"

#define TRAILER 0x5A84Cu  /* the last 336 bytes of the track file */

/* Control's unpacked lengths distinguish the 1994 and 1998 layouts. */
#define CONTROL_1994_SIZE 0x7E48u
#define CONTROL_1998_SIZE 0x7E38u

/* The front end's b%() table (runimage line 14380). */
static const struct
{
  const char *name;
  uint32_t at;
} code[] =
{
  { "Code/Poly_Code", 0x8F00 }, { "Code/Code", 0x23028 }, { "Code/DashBd1", 0x61058 },
  { "Code/DashBd2", 0x68C44 }, { "Code/Car_code", 0x5AC9C }, { "Code/Messages", 0x6C254 },
  { "Code/Control", 0x6DE54 },
};

int load_detect_build(const char *dir)
{
  static const char *const suffix[] = { "", ",ffd", ",154", ",400" };
  FILE    *f;
  size_t   i;
  char     path[512];
  uint8_t  header[4];
  size_t   got;
  uint32_t size;

  f = NULL;
  for (i = 0; f == NULL && i < sizeof suffix / sizeof suffix[0]; i++)
  {
    snprintf(path, sizeof path, "%s/Code/Control%s", dir, suffix[i]);
    f = fopen(path, "rb");
  }
  if (f == NULL)
    return SR_BUILD_UNKNOWN;
  got = fread(header, 1, sizeof header, f);
  fclose(f);
  if (got != sizeof header)
    return SR_BUILD_UNKNOWN;

  size = unpack_size(header, sizeof header);
  if (size == CONTROL_1994_SIZE)
    return SR_BUILD_1994;
  if (size == CONTROL_1998_SIZE)
    return SR_BUILD_1998;
  return SR_BUILD_UNKNOWN;
}

/* What PROCq and its callers set for a one-player race, slot 4 the player. */
static const uint32_t setting[][2] =
{
  { 0x7499C, 0x1FEC000 }, /* the screen base (OS_ReadVduVariables) */
  { R_P1, 4 },   /* player 1's slot */
  { R_P2, 0xFF },  /* no player 2 */
  { R_PLAYERS, 1 },   /* players */
  { R_VIEW, 4 },   /* the slot the view follows */
  { 0x7BDE0, 4 },   /* copies kept with the recording */
  { 0x7BDDC, 4 },
  { R_LIVE, 2 },   /* a live race */
  { 0x6F73C, 2 },
  { 0x70BE8, 1 },   /* !xk%: computer cars race */
  { 0x6F068, 0x6C254 }, /* the Messages file */
  { 0x6FCA8, 7 },   /* the screen mode's palette entries */
  { 0x6FC40, 1 },
  { 0x6FC4C, 1 },
  { 0x74928, 7 },
  { 0x710E4, 1 },
};

/* Unpack dir/name, trying the host file type suffixes, to dst (cap bytes).
 * Returns the unpacked size, or 0.
 */
static uint32_t unpack_file(const char *dir,
                            const char *name,
                            uint8_t    *dst,
                            uint32_t    cap)
{
  static const char *const suffix[] = { "", ",ffd", ",154", ",400" };
  char     path[512];
  FILE    *f;
  size_t   i;
  long     len;
  uint8_t *buf;
  uint32_t size;
  size_t   got;

  f = NULL;
  for (i = 0; f == NULL && i < sizeof suffix / sizeof suffix[0]; i++)
  {
    snprintf(path, sizeof path, "%s/%s%s", dir, name, suffix[i]);
    f = fopen(path, "rb");
  }
  if (f == NULL)
  {
    fprintf(stderr, "%s/%s: not found\n", dir, name);
    return 0;
  }
  fseek(f, 0, SEEK_END);
  len = ftell(f);
  fseek(f, 0, SEEK_SET);
  buf = malloc(len > 0 ? (size_t)len : 1);
  got = buf != NULL ? fread(buf, 1, (size_t)len, f) : 0;
  fclose(f);
  size = got == (size_t)len ? unpack_size(buf, got) : 0;
  if (size == 0 || size > cap || unpack(buf, got, dst, size) != size)
  {
    fprintf(stderr, "%s: bad file\n", path);
    size = 0;
  }
  free(buf);
  return size;
}

static int load_file(struct sr  *g,
                     const char *dir,
                     const char *name,
                     uint32_t    at)
{
  return unpack_file(dir, name, g->mem + at, ARC_MEM_SIZE - at) != 0 ? 0 : -1;
}

/* Read dir/Code/name, with the file type suffix ,type or none, to out
 * (size bytes). Returns the bytes read, or 0.
 */
static size_t load_plain(const char *dir,
                         const char *name,
                         const char *type,
                         uint8_t    *out,
                         uint32_t    size)
{
  char   path[512];
  FILE  *f;
  size_t got;

  snprintf(path, sizeof path, "%s/Code/%s,%s", dir, name, type);
  f = fopen(path, "rb");
  if (f == NULL)
  {
    snprintf(path, sizeof path, "%s/Code/%s", dir, name);
    f = fopen(path, "rb");
  }
  if (f == NULL)
  {
    fprintf(stderr, "%s/Code/%s: not found\n", dir, name);
    return 0;
  }
  got = fread(out, 1, size, f);
  fclose(f);
  return got;
}

int load_icons(const char *dir, uint8_t *out, uint32_t size)
{
  return load_plain(dir, "Icons", "ff9", out, size) >= 12 ? 0 : -1;
}

int load_config_file(const char *dir, uint8_t out[14])
{
  return load_plain(dir, "Config", "ffd", out, 14) == 14 ? 0 : -1;
}

int load_pointer(const char *dir, uint8_t out[256])
{
  uint8_t buf[272];

  if (load_plain(dir, "Ptr", "ffd", buf, sizeof buf) != sizeof buf)
    return -1;
  memcpy(out, buf + 16, 256);
  return 0;
}

int load_text(const char *dir, uint8_t glyph[256][8])
{
  uint8_t buf[2560];
  size_t  n;
  size_t  i;

  memset(glyph, 0, 256 * 8);
  n = load_plain(dir, "SRText", "ff7", buf, sizeof buf);
  for (i = 0; i + 10 <= n && buf[i] == 23; i += 10)
    memcpy(glyph[buf[i + 1]], buf + i + 2, 8);
  return n > 0 ? 0 : -1;
}

int load_names(const char *dir, uint8_t *out, uint32_t size)
{
  return load_unpacked(dir, "Code/Names", out, size);
}

int load_unpacked(const char *dir,
                  const char *name,
                  uint8_t    *out,
                  uint32_t    size)
{
  return unpack_file(dir, name, out, size) == size ? 0 : -1;
}

/* PROCob: a name in the font's code (ASCII - 32), its length in byte 15. */
void load_name(struct sr *g, uint32_t at, const char *s)
{
  size_t n;
  size_t i;

  n = strlen(s) < 15 ? strlen(s) : 15;
  for (i = 0; i < 15; i++)
    wr8(g, at + (uint32_t)i, i < n ? (uint8_t)(s[i] - 32) : 0);
  wr8(g, at + 15, (uint8_t)n);
}

void load_cars(struct sr *g)
{
  uint32_t j;

  for (j = 0; j < 24; j += 4)
  {
    wr32(g, 0x6FB54 + j, rd32(g, 0x7BD14 + j));
    wr32(g, 0x6FB6C + j, rd32(g, 0x7BD2C + j));
    wr32(g, 0x6FB84 + j, rd32(g, 0x7BD5C + j));
    wr32(g, 0x6FB9C + j, rd32(g, 0x7BD44 + j));
    wr32(g, 0x6FBB4 + j, rd32(g, 0x7BD74 + j));
    wr32(g, 0x6FBCC + j, rd32(g, 0x7BD8C + j));
    wr32(g, 0x6FBE4 + j, rd32(g, 0x7BDA4 + j));
    wr32(g, 0x6FBFC + j, rd32(g, 0x7BDBC + j));
  }
}

int load_race(struct sr  *g,
              const char *dir,
              int         series,
              int         league,
              int         track)
{
  char     file[64];
  size_t   i;
  uint32_t s;
  int      renamed;
  char     driver[16];
  uint32_t j;

  if (g->build == SR_BUILD_UNKNOWN)
    g->build = (enum sr_build)load_detect_build(dir);
  if (g->build != SR_BUILD_1994 && g->build != SR_BUILD_1998)
  {
    fprintf(stderr, "%s: unsupported game build (Code/Control has an unknown size or is missing)\n", dir);
    return -1;
  }
  memset(g->mem, 0, ARC_MEM_SIZE);
  for (i = 0; i < sizeof code / sizeof code[0]; i++)
    if (load_file(g, dir, code[i].name, code[i].at) != 0)
      return -1;
  snprintf(file, sizeof file, "Tracks-S%d/Track%d%d", series, league, track);
  if (load_file(g, dir, file, 0x5444C) != 0)
    return -1;
  renamed = rd8(g, TRAILER + 16) != series || rd8(g, TRAILER + 17) != league || rd8(g, TRAILER + 18) != track;
  snprintf(file, sizeof file, "Tracks-S%d/Rec%d%d", series, league, track);
  if (league != 9 && load_file(g, dir, file, 0x75CCC) != 0)  /* Killer's have none */
    return -1;
  /* FNj(FALSE) (line 6980): the Rec file's own, !ed%, !fd% and !gd%.
   * ponytail: a video's track load checks it too, where the original
   * loads no Rec file.
   */
  if (league != 9)
    renamed |= rd32(g, 0x7BD10) != series || rd32(g, 0x7BD0C) != league || rd32(g, 0x7BD08) != track;

  /* FNi: the track's settings from its trailer */
  wr32(g, 0x249B0, rd32(g, TRAILER));   /* objects before the cars' */
  wr32(g, 0x710EC, rd32(g, TRAILER + 8)); /* animation speed */
  wr32(g, 0x6FCA0, rd8(g, TRAILER + 12));
  wr32(g, 0x70260, rd8(g, TRAILER + 13));
  wr32(g, 0x5ACC4, rd8(g, TRAILER + 4));  /* PROCq: !Ca% = ?Ma% */
  for (j = 0; j < 20; j += 4)   /* the checkpoint order */
    wr32(g, 0x6FB34 + j, rd32(g, TRAILER + 64 + j));
  load_cars(g);
  for (i = 0; i < sizeof setting / sizeof setting[0]; i++)
    wr32(g, setting[i][0], (int32_t)setting[i][1]);
  /* PROC`a: the computer cars follow their recordings, the player does not */
  for (s = 0; s < 6; s++)
    wr32(g, R_ACTIVE + s * 4, s != 4);
  /* Numbered names for a track loaded alone (the tests): game_setup puts
   * PROCA's in from the driver and the league tables.
   */
  for (s = 0; s < 6; s++)
  {
    snprintf(driver, sizeof driver, s == 4 ? "PLAYER" : "DRIVER %u", (unsigned)s + 1);
    load_name(g, 0x70B88 + s * 16, driver);
  }
  return renamed ? -2 : 0;
}
