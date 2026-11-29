/* Loading a race from the original game files. */
#ifndef SR_LOAD_H
#define SR_LOAD_H

/* Unpack the code, dashboard, track and recording files from the game
 * directory `dir` (the one holding Code and Tracks-S1) to their addresses in
 * arc_mem, then set what the BASIC front end sets before it calls the race:
 * a one-player race on track `track` of league `league` in series `series`
 * (Tracks-S<series>.Track<league><track> and Rec<league><track>), the player
 * in grid slot 4. Call race_start next. Returns 0, or -1 if a file is
 * missing or bad.
 */
int load_race(const char *dir, int series, int league, int track);

#endif
