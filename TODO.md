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

- Two players qualifying and racing together (`ob%` = 3 with two drivers loaded, `j%` = 2 in PROC\` and PROCDa, lines 3680 to 3760): the split-screen session against the computer cars, both drivers' results, PROCRa's penalty for player 2 and "Incompatible qualifications" (line 3900). The port has two players only in practice and Killer.
