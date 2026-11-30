# TODO

Features of the original game that the port lacks. Line numbers are those of `!RunImage` (`orig/re/runimage.bas`).

## RISC OS only (probably not worth porting)

- Make Players Disk (PROCya, line 12680).
- RAM disc 2 MB mode (PROCqb, line 15790, and `!Run2`).
- Change Drive.
- Serial game (PROCqa, line 1920).
- Tag game (`[&7046C]`), which needs the serial link.
- Save Status.
- Load and Save Player on the main menu. Options' Load driver and Save driver cover them.
- The control method button.

## Missing

- Two players racing together: PROCAa's "Adjusted racing positions" table (line 12440) is not shown, though the grid places change; FNk's entrant browser before the race; the final's pictures and story for player 2.
