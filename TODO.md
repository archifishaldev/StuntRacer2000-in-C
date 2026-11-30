# TODO

Features of the original game that the port lacks. Line numbers are those of `!RunImage` (`orig/re/runimage.bas`).

## Screens

- **Loading screen.** `!Run` runs `QCR` (absolute, 42 KB, compiled C) before `!Run2`. It is probably the loading picture. Not yet examined.
- **Show Keys** (PROCua, line 1890, main menu item 22). Scrolls Messages entries 1 and 2 over FNk(TRUE)'s view of the track. The port's Controls screen redefines the keys but does not show this text.
- **Main menu title glyphs** (line 530).

## Front end

- **New Driver cheats** (PROCka, lines 2620-2800). The typed name is compared with four names held in `k%()` (offsets 0, 8, 17 and 25). The matches give $50,000 (`a%(,7)` = 49997 + 3), the next track (PROCGa: league up after track 4), qualification with a random grid place and no best lap (`a%(,60 + d%)`, `50 + d%`, `70 + d%`) and one more `a%(,24)` (meaning unknown). Any match marks the driver (`a%(,23)` = TRUE) and flashes colour 0 at random for half a second instead of creating the driver (PROCN).
- **Idle routine at 20 seconds** (FNm, line 980). Between 20 and 27.5 seconds of each 20-second cycle in a menu, `Kb%` (Control code, `b%(7)!488`) is called every 10 centiseconds. Unknown: find out what it does.
- **Letter-by-letter titles** (PROCa). The port draws the title whole, then plays the clicks.
- **Garage bar arrowheads** (PROCG).
- **Killer lives in big digits** (PROCPa). The port prints them in the small font.
- **Instant Replay buttons** on the menus. The replay is offered only after a session.
- **`\xEC` marks** round the name in PROCgb's title.

## Race

- **Tag game** (`[&7046C]`). Needs the serial link.

## RISC OS only (probably not worth porting)

- Make Players Disk (PROCya, line 12680).
- RAM disc 2 MB mode (PROCqb, line 15790, and `!Run2`).
- Change Drive.
- Serial game (PROCqa, line 1920).
- Save Status.
- Load and Save Player on the main menu. Options' Load driver and Save driver cover them.
- The control method button.
