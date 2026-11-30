# TODO

Features of the original game that the port lacks. Line numbers are those of `!RunImage` (`orig/re/runimage.bas`).

## Front end differences

- Track Information (PROCMa, lines 10920-10950): build it from FNd's lines through PROCd as the original does, with the `\x89` separators, the awards' SRText place glyphs (`\xA8\x8D` etc.) and `£` amounts, and the original's colours.
- Gear Ratios: FNq's times and top speeds beside the graph when `bi%` is TRUE (lines 8010-8050).
- Remove the port's own help lines, such as View Track's "Arrows move  +/- zoom  Escape back" and the results' "Return: menu  R: replay  S: save".
- View Track's map offsets (PROCf at 264, 104 and 332, 104) are drawn in colour 14, the map's background, following line 10730's GCOL 14: confirm against the original.

## RISC OS only (probably not worth porting)

- Make Players Disk (PROCya, line 12680).
- RAM disc 2 MB mode (PROCqb, line 15790, and `!Run2`).
- Change Drive.
- Serial game (PROCqa, line 1920).
- Tag game (`[&7046C]`), which needs the serial link.
- Save Status.
- The control method button.
