# Stunt Racer 2000 file formats

Paths are relative to `!SR2000`. A suffix `,xxx` is the RISC OS file type.

## Boot chain

`!Run` first runs `QCR`, then `!Run2`. `QCR` is not part of the game: it is a cracker's "Quality Control Report" screen, signed Zappo. It sets MODE 15, draws one picture and waits for a key or a mouse button. The port leaves it out. `!Run2` is a utility that probably sets `StuntRun` and handles the 2 MB RAM-disc question; this is unconfirmed. If `StuntRun` is TRUE, `!Run` then runs `!Run3`, which:

1. sets `SR2000$Dir`;
2. loads the `Code.CDA`, `Code.CDA2Mg` and `Code.Wcw` utilities;
3. runs `AutoDrive`;
4. runs `Code.decomp`;
5. starts `Intro.Intro`.

- `AutoDrive,ffc` is the copy protection. It has four or more self-decrypting layers: byte add with stride 0x2c, then XOR, then more. `tools/runarm.py` peels them under Unicorn up to the first SWI. The result inserts module `Trackman` (SWI base `&B8500`), which checks for the original disc. On failure it runs `RENAME ADFS::0.!Sr2000 ADFS::0.Copied`. The port drops all of this.
- `!Runimage,ffb` is encrypted BBC BASIC V, decrypted at load. In dump 00 the plain program lies at logical `&7C254`–`&8FA4F` (1675 lines). It is the front end: menus, players and the serial game.

## `,154` packed files

Packed by the `DeComp` module ("DeCompression module ©1993 The fourth dimension", SWI base `&E400`, command `*CLoad`). The file is decompressed to its load address. Port: `src/unpack.c`. Python reference: `tools/decomp.py`.

```
u32 LE   unpacked length
bits...  LSB-first within each byte
  1 bit flag
    0: literal = 8 bits
    1: offset = 9 bits
       length = 8 bits if offset >= 256, else 9 bits
       copy `length` bytes from out_pos - 512 + offset, byte by byte
       (overlap allowed; bytes before the output start read as 0)
```

The original stops at the end of the file (OS_BGet returns C set). The port also stops at the header length.

Verification: unpacked `Code/DashBd2` and `Code/Names` match dump 00 byte for byte (`make test`). Other files match except for regions patched at runtime.

## Catalogue (unpacked sizes)

| File                          | Size                | Notes                                                                                                |
| ----------------------------- | ------------------- | ---------------------------------------------------------------------------------------------------- |
| `Code/Code`                   | 228468              | Starts with a table of word offsets (`&24A18`, …). Data, not code. Not in dump 00 as a single block. |
| `Code/Poly_Code`              | 106780              | Loaded at `&8F00` (dump 00 matches 106374/106780). Starts with an offset table.                      |
| `Code/Control`                | 32328 (1998: 32312) | Strings include "Arctic", "Lunar", "Transport".                                                      |
| `Code/Car_code`               | 25000               | ARM code. Starts with a branch table (`B` …).                                                        |
| `Code/DashBd1`                | 31716               | Dashboard graphics, at `&61058` in dump 00.                                                          |
| `Code/DashBd2`                | 13832               | Dashboard graphics, at `&68C44` in dump 00.                                                          |
| `Code/Messages`               | 6637                | Eight offset-indexed message entries in a custom character encoding. The 1994 and 1998 offset tables match; entries 0–3 use the same glyph codes, while some glyph codes in entries 4–7 are three higher in 1994. |
| `Code/Names`                  | 1632                | Driver names and HUD labels ("Walter WingNut", …).                                                   |
| `Tracks-S1/TrackNN`           | 25936 each          | 17 tracks (11–44, 51) plus 97 and 98. At `&5444C` in dump 00 (track 11).                             |
| `Tracks-S1/RecNN`             | 24936 each          | One per track. At `&75CCC` in dump 00. Probably AI or demo driving data.                             |
| `Pictures/PicN`, `Intro/Pic1` | 81920               | 320×256 at 8 bpp: MODE 13 screen images.                                                             |
| `Intro/PromoPic`              | 40960               | 640×256 at 2 bpp (MODE 8), the intro's picture.                                                      |

## Screen

The pictures are MODE 13 screens in its default palette: a byte is
B3 G3 G2 R3 B2 R2 T1 T0, the tint bits shared by all three guns (4 bits a
gun). `Pictures/Pic2`–`Pic8` go behind the results (`PROCM`, `PROCT`): 2
qualified, 3 failed, 4 crashed or suspended, 5–7 first to third in a race,
8 the championship won. `Intro/Pic1` shows while the game loads.

## Memory dumps

`orig/dumps/dump00_*`: taken from the 1998 build (see `docs/code.md`), in a race on track 11, with `SIGUSR1` sent to the Arculator patched by `tools/arculator-dump.patch`.

- `log`: logical `&0`–`&3FFFFF`
- `rma`: `&1800000`, 1 MB
- `phys`: `&2000000`, 2 MB
- `regs`: R0–R15

## `TrackNN` (25936 bytes, loaded at `&5444C`)

Offsets are from the start of the unpacked file. Units: 1 tile = `&800`? (unconfirmed). Coordinates are signed 32-bit.

| Offset  | Content                                                                                                                              |
| ------- | ------------------------------------------------------------------------------------------------------------------------------------ |
| `&0000` | Object list: `[&6400]` records of 5 words: X, Z, Y (0 so far), type (index into the model table at `&2B8CC`), 0.                     |
| `&27EC` | Grid A header: columns, rows, origin X, origin Z, count. Followed by one word per cell: `offset << 8 \| count`.                      |
| `&4FEC` | Grid B header, same layout (coarser grid).                                                                                           |
| `&618C` | Path: count, then count × (X, Y, Z). Used by `Car_code` at `&5DDA0`, probably for AI.                                                |
| `&6374` | Three record times (`&1388`, `&125C`, `&10CC` for track 11).                                                                         |
| `&6400` | Header: object count, …; then text: track name (`Scalextric City`) and the welcome messages, each `&0D` terminated in 32-byte slots. |

## Models (in `Code`, table of 256 pointers at `&2B8CC`)

Header of &30 bytes. Word 2 is the vertex count minus 1. Words `&28` and `&2C` are X and Z offsets. Vertices of 3 words follow at `+&30`, then faces. A face word packs up to four vertex indices as bytes (`&FF` ends the list); the next word, if above `&1000`, marks the end. Read by the front-end track map routine `gl%` at `&25B74`. Details still unconfirmed.

## Voice modules (`Code/Sounds/*`, file type `&FFA`)

Relocatable modules, one voice each, built from the same generator code.
Word 4 is the init offset. At init+4 is `sub r0, pc, #imm` (the module
base); the `ldr`s at init+8 and init+`&14` load the offsets of the segment list
and of the sample data. The voice header is the target of the
`add r0, pc, #imm` 8 bytes before `swi Sound_InstallVoice` (`&EF040183`):
`+&1C` is the offset of the voice name, `+&38` is 1 to step by the channel's
pitch and 0 (`Fuzz`) to step by the segment's.

Segments are 5 words, ending at `-1`: start and end (offsets into the data),
repeat count, pitch (`&100`, one byte a sample) and stereo (`&80`). Every
voice has one segment over all its data except `Fuzz` (two, `&270F` repeats).
The data is 8-bit signed linear.

| File                         | Voice        | Used for                                        |
| ---------------------------- | ------------ | ----------------------------------------------- |
| `Engine`                     | `Engine`     | engines (channels 1 and 3)                      |
| `EMOD`                       | `Engine`     | unused: another engine, loaded by neither build |
| `Mod2`                       | `WHEELMD`    | skids on tarmac                                 |
| `grass_skid`                 | `grass_skid` | skids on grass                                  |
| `BottomOut`                  | `BottomOut`  | landing hard                                    |
| `SCrash`                     | `SCrash`     | scraping a wall                                 |
| `ExplodeMD2`                 | `EXPLODEMD2` | crash                                           |
| `Transport`                  | `Transport`  | reset to the track                              |
| `CheckPt`, `Lap`, `Finished` | same         | race progress                                   |
| `Start`, `Fuzz`, `Zoom`      | same         | front end and the attract mode                  |

RISC OS 3.10 Sound_Control (SoundChannels `+&B10`): an amplitude of -15..-1
becomes the logarithmic `((amp - 1) & 15) << 2 ^ &7F` (4 log steps a linear
step, 16 an octave); a pitch of `&100`–`&7FFF` becomes the increment
`T[r >> 24] >> ((r ^ &1F) & &FF)`, with `r` = (pitch + `&6AB0`) rotated right
12 with bits 16–23 cleared and `T[i]` = 2^30 · 2^(i/256). A linear amplitude
always gates the voice on, so it restarts its sample. Each sample adds the
increment to the top 16 bits of the channel's pitch word; the byte read is
256 times the carries plus the top 8 bits, so `&2000` (increment 203) plays
at about 16.5 kHz at the game's 48 µs a sample.

## Music (`Music/Type0`–`Type3`, file type `&C75`) and samples (`Notes/*`, `&C74`)

Played by the ExSound module (`Code/ExSound`, v3.30) on channels 1–4 with its
`ExtensionMod` voice. The tunes are `Fandango`, `Burnin' Up`, `Crusty Rolls`
(the menu's choice, `ib%`, default 1) and `Finale` (the championship's end).

A tune starts with a word of flags (bits 0–7 the last order position, 8–15
the position to loop back to, bit 31 a fade over the last six positions), the
offset of the pattern area and 32 offsets of sample names
(`<Sounds$Dir>.NAME` ending in a control character, 0 for none; the names
are upper case, the files in `Notes` mixed case). The pattern area holds two
bytes for each order position (ticks a row, rows / 4), then at `+&200` four
rows of 256 pattern numbers (one row for each channel), then at `+&600` the
patterns: 32 rows of one word, `&80` bytes each. A row word of 0 rests the
channel and -1 leaves it alone. Otherwise:

| Bits      | Use                                                  |
| --------- | ---------------------------------------------------- |
| 0–4       | sample number                                        |
| 5–8       | duration (buffers), × 16 with bit 9, × 4 with bit 10 |
| 11–12, 13 | stereo position × 32, negative with bit 13           |
| 14–24     | pitch                                                |
| 25        | re-pitch the playing note instead of starting one    |
| 26–31     | volume × 2                                           |

The sequencer runs at 100 Hz on TickerV. A sample file has four header words
(loop length or 0 for none, end offset or 0 for the whole file, envelope with
bit 31 meaning hold, pitch offset) and then VIDC log bytes (sign in bit 0).

## The port's saved files

The port keeps its own files in SDL's preference directory for
`sr2000`/`StuntRacer2000` (on macOS
`~/Library/Application Support/sr2000/StuntRacer2000/`). All are plain text
except the original-format `Config`, `Drivers.` and `Recorder.` files. A missing or
unreadable file leaves the defaults.

### `driver.txt` and `driver2.txt`: the saved game

Drivers 1 and 2, each with its season in both series (`game_save` and
`game_load` in `src/game.c`). Each line is a field name, a space and a
value: `name` is followed by the rest of the line (up to 15 characters);
the others are decimal integers. Lines may come in any order; unknown names
are skipped and missing ones keep a new driver's value. A file with no
name does not load. The season fields are always written for series 1,
whichever series is chosen; series 2's are in `other[0]` to `other[4]`.

| Field                 | `a%()` | Meaning                                                      |
| --------------------- | ------ | ------------------------------------------------------------ |
| `money`               | 7      | credits                                                      |
| `grip`                | 8      | tyres, 40–200                                                |
| `engine`              | 9      | 60–300                                                       |
| `nitro`               | 10     | 0–100                                                        |
| `turbo`               | 11     | turbo boost bought, 0 or 1                                   |
| `scanner`             | 4      | radar bought, 0 or 1                                         |
| `sabotage`            | 5      | 0 or 1                                                       |
| `gear[0]`–`gear[3]`   | 19–22  | change speeds of gears 2 to 5                                |
| `league`              | 31     | series 1: league 1–5 (5 is the final)                        |
| `track`               | 41     | series 1: track 1–4                                          |
| `grid`                | 51     | series 1: grid place 0–5 once qualified                      |
| `qualified`           | 61     | series 1: qualified for the next race                        |
| `best`                | 71     | series 1: qualifying lap, 1/10 s                             |
| `practices`           | 14     | sessions of each kind driven                                 |
| `qualifies`           | 15     |                                                              |
| `races`               | 16     |                                                              |
| `poles`               | 26     | pole positions                                               |
| `places[0]`–`[2]`     | 27–29  | firsts, seconds and thirds                                   |
| `other[0]`–`other[4]` | 32–72  | series 2's `league`, `track`, `grid`, `qualified` and `best` |
| `time`                | 12     | driving time, 1/10 s                                         |
| `crashes`             | 13     |                                                              |
| `distance`            | 17     | 1/100 mile                                                   |
| `speed`               | 18     | highest average speed, 1/100 mph                             |
| `killers`             | 0      | Killer games played                                          |
| `killer_wins`         | 3      | Killer games won                                             |
| `cheat`               | 23     | a cheat's name was entered, 0 or 1                           |
| `factor`              | 24     | multiplies the car's grip, engine and gears, 1 to start      |
| `control`             | 1      | control method: 0 Keyboard, 1 Mouse, 2 Joystick              |
| `mouse`               | 6      | the mouse's speed, 1–3 (MOUSESTEP twice it)                  |

`a%()` is the original's driver array (`a%(player, i)`), whose `Drivers`
files the main menu's Load and Save Player read and write (see
`docs/code.md`). The port does not keep the other `a%()` entries.

### `options.txt`

One line of eleven integers (`save_options` in `src/runimage.c`): menu
music, driving music, the menus' tune (0–2), pictures behind the results,
track series (1 or 2), graphics detail (0 V.High to 3 Low), car models
(1 High, 0 Amiga), volume (0 off to 4 full), sound effects, Fast Menu and
Speaker. The flags are 0 or 1. Older files with fewer numbers load as far
as they go.

### `Config`

Configure Game's Save Configuration writes the original's `Code.Config`
(PROCZ, lines 16100-16110), 14 bytes: Save Status (always 1, as Auto Config
sets it; the port has no Save Status), menu music, driving music, pictures,
speaker, Fast Menu, volume (0–4), players (2 once a second driver exists,
else 1), tune (0–2), sound effects, graphics detail (0–3), track series,
car models and 1. Load Configuration reads it, or the game's own
`Code/Config` when there is none, and keeps the result in `options.txt`
too; it loads no drivers and ignores Save Status.

### `keys.txt`

Twelve lines, one for each binding (player 1's six controls, then player
2's: steer left, steer right, accelerate, brake, nitro, turbo boost), each
an SDL scancode and an SDL gamepad button number (`save_keys` in
`src/sdl.c`).

### `Drivers.<name>` and `Recorder.<name>`

Drivers and videos saved from the main menu (videos from the results too), in the original's formats
so that the original loads them: see the driver files and videos in
`docs/code.md`.
