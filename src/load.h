/* load.h -- loading a race from the original game files */

#ifndef SR_LOAD_H
#define SR_LOAD_H

#include <stdint.h>

struct sr;

/* Identify the supported game build from Code.Control's unpacked size. */
int load_detect_build(const char *dir);

/* Unpack the code, dashboard, track and recording files from the game
 * directory `dir` (the one holding Code and Tracks-S1) to their addresses in
 * arc_mem, then set what the BASIC front end sets before it calls the race:
 * a one-player race on track `track` of league `league` in series `series`
 * (Tracks-S<series>.Track<league><track> and Rec<league><track>), the player
 * in grid slot 4. Call race_start next. Returns 0, -1 if a file is
 * missing or bad, or -2 (FNi, line 7180) when the track file's own series,
 * league and track (bytes 16-18 of its trailer), or the Rec file's
 * (FNj(FALSE), line 6980: &7BD10, &7BD0C and &7BD08), are not those asked
 * for: a renamed file, loaded all the same.
 */
int load_race(struct sr  *g,
              const char *dir,
              int         series,
              int         league,
              int         track);

/* Unpack Code/Names (17 tracks of 6 computer drivers, 16 bytes each, ended
 * by a CR) from `dir` to out, which holds size bytes. Returns 0 or -1.
 */
int load_names(const char *dir, uint8_t *out, uint32_t size);

/* *SLOAD Code.Icons (line 240): the front end's sprite file, read from
 * `dir` to out, which holds size bytes. Returns 0 or -1.
 */
int load_icons(const char *dir, uint8_t *out, uint32_t size);

/* Code.Config (PROCV, line 15880): the settings PROCZ saves, 14 bytes
 * read from `dir` to out. Returns 0 or -1.
 */
int load_config_file(const char *dir, uint8_t out[14]);

/* Code.Ptr, which the intro passes to OS_Word 21 as pointer shape 2: 32
 * rows of 8 bytes, 2 bits a pixel from the low bits up, after a 16-byte
 * header. Returns 0 or -1.
 */
int load_pointer(const char *dir, uint8_t out[256]);

/* Code.SRText (line 50): VDU 23 definitions of the characters the front
 * end prints (' ' to '~' and 128 to 255) go to glyph, a byte a row, the left
 * pixel in bit 7 (all 0 if the file is missing). Returns 0 or -1.
 */
int load_text(const char *dir, uint8_t glyph[256][8]);

/* *CLOAD: unpack dir/name (a ,154 packed file such as Pictures/Pic2) to
 * out, which holds size bytes, the file's unpacked size. Returns 0 or -1.
 */
int load_unpacked(const char *dir,
                  const char *name,
                  uint8_t    *out,
                  uint32_t    size);

/* PROCob: write the name s in the race font's code (ASCII - 32) at `at`,
 * 15 bytes and its length in the 16th.
 */
void load_name(struct sr *g, uint32_t at, const char *s);

/* PROCIa: each car's grip, engine, turbo, nitro and gears from the
 * recording's copy at &7BD14 (PROC`a then gives the players' cars their
 * own). load_race does this for the track's recording.
 */
void load_cars(struct sr *g);

#endif
