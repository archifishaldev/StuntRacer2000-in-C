/* front.h -- the front end */

/* The front end: menus for the season, the garage, the gears and the
 * controls, drawn with the game's small font into a 320 by 256 picture of
 * palette numbers. A rewrite: the original's is BASIC with sprites.
 */
#ifndef SR_FRONT_H
#define SR_FRONT_H

#include <stdint.h>
#include "game.h"
#include "sr2000.h"

struct sr;

#define FRONT_W 320
#define FRONT_H 256

/* The redefinable controls' names (sr2000.h). */
extern const char *const front_control[CONTROLS];

/* What the front end wants next. */
enum { FRONT_MENU, FRONT_RACE, FRONT_SAVE, FRONT_BIND, FRONT_QUIT, FRONT_MUSIC, FRONT_OPTION, FRONT_REPLAY, FRONT_DEMO,
       FRONT_SAVE_VIDEO, FRONT_LOAD_VIDEO, FRONT_LIST, FRONT_SAVE_DRIVER, FRONT_LOAD_DRIVER,
       FRONT_INFO, FRONT_WIPE, FRONT_START, FRONT_SHOW_KEYS, FRONT_RESULTS, FRONT_LOAD_CONFIG, FRONT_SAVE_CONFIG,
       FRONT_CHEAT
     };

struct front
{
  struct driver d;  /* the driver chosen: one session's, player 1's in two */
  struct driver other;  /* the other driver: player 2 in a two-player session */
  int who;    /* which of the two drivers d is, 0 or 1 */
  int screen;
  int row;
  int kind;   /* the session to run: GAME_PRACTICE... */
  int others;   /* practice with the computer cars */
  int two;    /* a two-player session */
  int both;   /* ob% = 3: both players drive in practice and qualifying */
  int teller;   /* PROCGa's driver for the story: 0, or 1 for player 2 */
  int title;    /* hb%: the main menu's title glyphs, 0 or 1 */
  int killer;   /* Killer's track, 1 or 2 (0: off) */
  int32_t lives;    /* Killer's lives, 1-99 */
  int32_t map_x;    /* View Track (PROCLa): Tk%, the plan's offset across */
  int32_t map_y;    /* Uk%, down */
  int32_t map_zoom; /* Vk%, the shift, 7 (near) to 11 */
  int32_t practice_league;  /* O%: practice's league, up to the driver's and 4 */
  int32_t practice_track;   /* `a%: practice's track, 1-4 */
  int bind;   /* the binding being redefined, or -1 */
  int full;   /* jf%: the gears are tested with full nitro (else 1/3) */
  struct result r;
  uint32_t time;    /* the host's milliseconds, for FNC's flashing cursor */
  char name[16];    /* the name being entered */
  int saving;   /* the file name is to save (else load) */
  int drivers;    /* the file is a driver's (else a video's) */
  char file[16];    /* the file name being entered */
  char list[77][11];  /* FNy (c$(77)): the files there are, shown as the name is entered */
  int listed;
  int have;   /* a driver exists */
  int menu_music;   /* M%: music in the menus (default on) */
  int drive_music;  /* W%: music while driving, the car sounds on 5-8 */
  int tune;   /* ib%: the menus' tune, 0-2 */
  int pictures;   /* _f%: pictures behind the results (default on) */
  int32_t series;   /* d%: the track series, 1 or 2 (Tracks-S1, Tracks-S2) */
  int detail;   /* na%: graphics detail, 0 V.High to 3 Low */
  int car_detail;   /* oa%: the cars' models, 1 High or 0 Amiga */
  int volume;   /* cb%: 0 Sound Off, 1-3, 4 Full */
  int sound_fx;   /* la%: the car sounds with driving music, and any sound without */
  int fast;   /* ma%: Fast Menu, no zoom (FNk) before a screen (default off) */
  int speaker;    /* pp%: Speaker, *SPEAKER ON or OFF (default on): kept, but nothing to switch */
  int save_status;  /* Ub%: Save Status, the drivers and Config saved on quitting: kept, but the port saves as it goes */
  int pressed;    /* fb%: "Do not press" was pressed once */
  int starting;   /* Track information before the session loaded */
  int from;   /* the screen Gear Ratios returns to: the garage or the main menu */
  int back;   /* the screen the marshals' notice returns to */
  int renamed;    /* the notice is PROCab's (else line 7330's) */
  const char *warn;  /* PROCd's panel over the menu until a key (lines 3890, 4380 and 9660) */
  int warn_style;
  int page;   /* PROCla's page: the series table, then two of statistics */
  int again;  /* PROCwa's Be% FALSE: the garage fades in again */
  int recorded;   /* kb%: the last session's recording is there to replay or save */
  int second;   /* a%(2,2): player 2 exists (P% = 2) */
  int lent;   /* a main menu button swapped d and other for player 2's (or 1's) screen */
  int drive;    /* T%: Change Drive's hard disc (else floppy); nothing to change */
  int serial_speed; /* G%: Serial Speed, 1-4; no serial link to set */
};

/* Start at the main menu, or the name entry when there is no driver. */
void front_init(struct front *f, int have_driver);

/* A key: KEY_* or a printable character (for the name). Returns FRONT_*:
 * FRONT_BIND asks the caller for the next key or button for f->bind and
 * FRONT_MUSIC says a music setting changed and FRONT_OPTION another option.
 * FRONT_REPLAY asks for the session's instant replay and FRONT_DEMO for the
 * demonstration of the driver's track. FRONT_SAVE_VIDEO and
 * FRONT_LOAD_VIDEO ask to save or load the video named f->file,
 * FRONT_SAVE_DRIVER and FRONT_LOAD_DRIVER the driver f->d, and FRONT_LIST
 * for f->list, the videos or drivers (f->drivers) there are. FRONT_INFO
 * asks for the practice track to be loaded for its information and FRONT_WIPE
 * for PROClb's wipes five times ("Do not press" pressed again). FRONT_START
 * asks for the session loaded to start, after front_session_info, and
 * FRONT_SHOW_KEYS for front_show_keys' scroll over the view. FRONT_RESULTS
 * shows the results after the marshals' penalty, as after the session.
 * FRONT_LOAD_CONFIG and FRONT_SAVE_CONFIG ask for Configure Game's Load
 * and Save Configuration (PROCV and PROCZ). FRONT_CHEAT is FRONT_SAVE after
 * a cheat's name, with PROCka's border flash first.
 */
int front_key(struct sr *g, struct front *f, int key);

/* A mouse click, key KEY_SELECT, KEY_OK or KEY_ALL (Select, Menu or Adjust), at picture
 * pixel x, y: on a screen of buttons or rows the one under the pointer is
 * chosen and given the key, and a miss does nothing; elsewhere the key.
 */
int front_click(struct sr *g, struct front *f, int key, int x, int y);

/* The pointer moved to picture pixel x, y: on a screen of buttons the one
 * under it is chosen (FNm's PROCX, line 920); a miss keeps the choice.
 */
void front_hover(struct front *f, int x, int y);

/* Make both drivers' season fields those of f->series. */
void front_series(struct front *f);

/* Choose the other driver (the original's menu items for drivers 1 and 2). */
void front_swap(struct front *f);

/* Back on the main menu, swap back the drivers a player's button swapped. */
void front_settle(struct front *f);

/* The screen shows FNk(TRUE)'s view of the loaded track behind it: Track
 * information, and the results when there is no picture for them.
 */
int front_backdrop(const struct front *f);

/* The race marshals' notice over FNk(TRUE)'s view of the loaded track: a
 * driver file failed its check (line 7330), or with `renamed` a track or
 * recording file is not the one its name says (PROCab, line 16750). A key
 * goes back.
 */
void front_suspended(struct front *f, int renamed);

/* Track information for the session loaded (line 3930, before qualifying),
 * until a key starts it.
 */
void front_session_info(struct front *f);

/* PROCAa's new grid places in f->r (line 12440), until a key starts the
 * race.
 */
void front_adjusted(struct front *f);

/* The main menu is showing. */
int front_main(const struct front *f);

/* FNm's menu number (xb%) for the screen showing, or 0 when FNm is not
 * waiting on it: 1 main, 2 practice, 3 Killer, 4 garage and gears, 5
 * options, 8 map.
 */
int front_fnm(const struct front *f);
int front_u(const struct front *f);

/* After a session: the results (from game_finish). */
void front_results(struct front *f);

/* After a session: the championship has just been won, first in the final
 * (PROCgb, the Finale and Pic8).
 */
int front_won(const struct front *f);

/* After a session: the Messages entry PROCgb (line 12500) scrolls over the
 * view, or 0. 5 when the driver has reached league 5 (the final), 7 when
 * the final is won and 6 for second or third in it.
 */
int front_story(const struct front *f);

/* The story is showing: after a key, player 2's follows player 1's. */
int front_telling(const struct front *f);

/* Show Keys (PROCua, line 1890): the Messages entry that scrolls over the
 * view, 1 for one player or 2 for two, or 0 when not shown.
 */
int front_show_keys(const struct front *f);

/* The screen fades in (PROCia, u% = 3): New Driver's name (line 2620) and
 * the video and driver files (lines 7060, 7230 and 7380).
 */
int front_faded(const struct front *f);

/* One of FNm's buttons: KEY_OK, KEY_SELECT or KEY_ALL */
int front_button(int key);

/* How a screen shows when it is come to from another, or 0: 1, h%'s
 * reveal, for the practice menu (PROCna, vd% FALSE, line 3060), View Track
 * (PROCLa, line 10730), the gearbox (PROCTa's kf% = 1, line 5390) and
 * Configure Game (PROCza's op% = 1, line 15310); 3, PROCia's fade, for the
 * garage (PROCwa, line 4980); 5, h%'s strips, for the series table (PROCla,
 * line 7640); 6, h%'s slide, for the Killer Tracks menu
 * (PROCva's Jd% FALSE, line 3360).
 */
int front_entry(const struct front *f);

/* PROCg's wait in seconds before a screen goes on as for Return, or 0 for
 * none: 30 for the warning panels (lines 3890 to 4380), 60 for each page
 * of PROCla (lines 7640 to 7720), 1 for the marshals' notices (lines 7330
 * and 16750) and PROCeb's greeting (line 9660).
 */
int front_wait(const struct front *f);

/* The screen's titles are typed (PROCa): the results over the view (PROCXa,
 * lines 6320-6590).
 */
int front_typed(const struct front *f);

/* The driver's name for PROCgb's scroll; a key then shows the results. */
void front_tell(struct front *f);

/* PROCT: the picture (Pictures/Pic2-8) behind the current screen, or 0;
 * player 2's after a key when two drove and theirs differs.
 */
int front_picture(const struct front *f);

/* PROCQ's panel (line 2920) over a loaded video's first frame: its type,
 * date, players, series and length, from the header in memory.
 */
void front_video(struct sr *g, uint8_t *px, const char *date);

/* FNk (line 13350): the entrant browser's text over its view of grid slot
 * `slot`: the entrant's name, position and rating with its word, and its
 * buttons with `chosen` framed.
 */
void front_browse(struct sr  *g,
                  uint8_t    *px,
                  const char *name,
                  int         slot,
                  int         rating,
                  const char *word,
                  int         chosen);

/* A key in the entrant browser at grid slot `slot`: the arrows move
 * `chosen` between its shown buttons (and give 0); Return gives the chosen
 * button's key: KEY_LEFT and KEY_RIGHT for Previous and Next Driver, 'i',
 * 'a' and 'p' for Information, Advice and Performance and KEY_OK for Play.
 * Others are given back.
 */
int front_browse_key(int *chosen, int slot, int key);

/* PROCib (line 13840): the browser's Information over its view of the
 * grid, a table of the six entrants (the player in slot `player`, and d2
 * in `player2` when two race, else -1) on the loaded track, the player's
 * car marked PERSPEX1 or 2 by `who` (0 or 1), d2's PERSPEX2.
 */
void front_entrants(struct sr           *g,
                    uint8_t             *px,
                    const struct driver *d,
                    const struct driver *d2,
                    int                  league,
                    int                  track,
                    int                  player,
                    int                  player2,
                    int                  who);

/* The browser's Advice (line 13460): PROCMa(FALSE), the loaded track's
 * advice and information as Track information shows them, drawn into
 * bank 2, which holds what line 13370's A%=3 B%=2 copied from bank 1: the
 * view and the browser's panel and buttons for slot, before its text and
 * the chosen button's frame and label.
 */
void front_advice(struct sr *g, uint8_t *px, int slot);

/* A Select click in the entrant browser at picture pixel x, y: the button
 * under the pointer is chosen and given KEY_OK as front_browse_key; a
 * miss gives 0.
 */
int front_browse_click(int *chosen, int slot, int x, int y);

/* The pointer moved to picture pixel x, y in the entrant browser: the
 * button under it is chosen. Returns it, or -1 for a miss.
 */
int front_browse_hover(int *chosen, int slot, int x, int y);

/* PROCjb (line 14030): the browser's Performance over its screen (drawn
 * here by front_browse) moved up: FNq's graph of slot's gears and the
 * engine, tyres, nitro, turbo boost and rating icons with their values.
 */
void front_performance(struct sr           *g,
                       uint8_t             *px,
                       const struct driver *d,
                       int                  league,
                       int                  track,
                       int                  slot,
                       int                  player);

/* Messages entry `entry` scrolled `up` pixel rows over px, as Zb% (&717D8)
 * draws it with the other bank for background (D% = 40960); the top 8 rows
 * stay clear. PROCnb's attract mode scrolls entry 0 (the title) one row
 * each 1/50 s over the menu.
 */
void front_scroll(struct sr *g, uint8_t *px, int entry, int32_t up);

/* The palette number front_draw clears to: a picture shows through it. */
#define FRONT_CLEAR 9

/* Numbers from FRONT_MODE13 are mode 13's colours, for text over a picture:
 * GCOL n & 63 with TINT 255 when FRONT_TINT is set, else TINT 0.
 */
#define FRONT_MODE13 128
#define FRONT_TINT 64

/* Draw the current screen. `bound` names each binding's key. */
void front_draw(struct sr          *g,
                const struct front *f,
                uint8_t            *px,
                const char *const   bound[BINDINGS]);

#endif
