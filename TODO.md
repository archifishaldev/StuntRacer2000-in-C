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
- FNm's buttons (lines 930-1090): Select or Space gives `p%` = -1, Menu or Return +1 and Adjust or Shift 0. So Select sells in the garage, lowers a gear by 4 (line 5400) and steps Configure Game's volume, detail, tune and series backwards, and Adjust leaves those alone. The port takes Select as Return (+1) and Adjust as Delete (-1), and ignores Menu and Space.
- The arrow keys move the pointer 16 OS units a step (lines 1000-1040); the port jumps from button to button.
- The control method buttons (`con0`) open the port's own text screen for binding keys.
- New Driver (PROCka, line 2620) is a panel of style 3 with "New Driver n", the player's glyph (CHR$ 253 or 254) and PROCFa's "Name >" field at 420, 650; the port shows "Enter your name" as plain text.
- FNC (line 9510) takes 9 characters for a driver's name and 8 for a file name, only codes 48-122, `|`, `~` and (in a name) space, with a flashing cursor. The port takes 15 printable characters for a name and 10 letters or digits for a file name.
- Save Driver's "Save >" starts with the driver's last file name (`b$(1,n)`, line 7400); the port's starts empty.
- FNC greets the developers (PROCeb, line 9630) for any name typed, video and driver file names too; the port does so only for a new driver's name.
- The port's notes "Not possible" and "Cannot sell that" in the garage and "Not enough money" for the gear searches (line 5410) have no counterpart: the original does nothing.
- The port draws a red "STUNT RACER 2000" heading at the top of the screens without the button grid: Track Information (PROCMa), Adjusted racing positions (PROCAa), New Driver and the keys screen. The original has none.
