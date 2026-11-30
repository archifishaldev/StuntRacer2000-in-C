# TODO

Features of the original game that the port lacks. Line numbers are those of `!RunImage` (`orig/re/runimage.bas`).

## RISC OS only (probably not worth porting)

- Make Players Disk (PROCya, line 12680).
- RAM disc 2 MB mode (line 310 and `!Run2`).
- Change Drive.
- Serial game (PROCqa, line 1920).
- Tag game (`[&7046C]`), which needs the serial link.
- Save Status.
- The control method button.

## Differences from the original

- Configure Game's Load and Save Configuration (PROCV and PROCZ, `Code.Config`, line 15420) are the port's Load Driver and Save Driver.
- The arrow keys move the pointer 16 OS units a step (lines 1000-1040); the port jumps from button to button.
- The control method buttons (`con0`) open the port's own text screen for binding keys.
