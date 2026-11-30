# TODO

Features of the original game that the port lacks. Line numbers are those of `!RunImage` (`orig/re/runimage.bas`).

## Pictures

- PROCM draws PROCU's bevelled frame (five nested rectangles in GCOL 21, 42 and 63, line 15050) round each `Pictures.PicN` (line 15020). The port shows the pictures without it.

## RISC OS only (probably not worth porting)

- Make Players Disk (PROCya, line 12680).
- RAM disc 2 MB mode (PROCqb, line 15790, and `!Run2`).
- Change Drive.
- Serial game (PROCqa, line 1920).
- Tag game (`[&7046C]`), which needs the serial link.
- Save Status.
- The control method button.
