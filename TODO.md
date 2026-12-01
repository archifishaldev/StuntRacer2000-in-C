# TODO

Features of the original game that the port lacks. Line numbers are those of `!RunImage` (`orig/re/runimage.bas`).

## Check against a live run

- The entrant browser's Advice for Racers page (PROCMa(FALSE), line 13460) draws into bank 2 without the `A%=3` copy that the Information and Performance pages make first, so its background is whatever bank 2 last held. The port clears it to the menus' background. Dump bank 2 from Arculator on that page (the browser appears on the grid before a race, line 4430).
- The championship messages (PROCgb, line 12510) draw the driver's name over `FNk(TRUE,-1,-1,-1,-1,TRUE,1,1,-1)`'s screen. The port draws it over black. Find what that FNk call draws.

## RISC OS only (probably not worth porting)

- Make Players Disk (PROCya, line 12680).
- RAM disc 2 MB mode (line 310 and `!Run2`).
- Change Drive.
- Serial game (PROCqa, line 1920).
- Tag game (`[&7046C]`), which needs the serial link.
