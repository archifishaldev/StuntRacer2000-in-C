# TODO

Features of the original game that the port lacks. Line numbers are those of `!RunImage` (`orig/re/runimage.bas`).

## Results

- FNs's table lacks the `\xB3` marker by each wrecked car in a race (line 11290). The port does not record which computer cars crashed.

## Attract modes

- The entrant browser (FNk, FNm(7)) lacks PROCja's wipe (PROClb) and title scroll (PROCnb) after 30 s idle (line 990). The port draws the browser's live view on its own path, apart from the menus.

## RISC OS only (probably not worth porting)

- Make Players Disk (PROCya, line 12680).
- RAM disc 2 MB mode (PROCqb, line 15790, and `!Run2`).
- Change Drive.
- Serial game (PROCqa, line 1920).
- Tag game (`[&7046C]`), which needs the serial link.
- Save Status.
- The control method button.
