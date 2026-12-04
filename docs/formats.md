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
| `Tracks-S1/RecNN`             | 24936 each          | One per track: the computer cars' recorded driving. At `&75CCC` in dump 00. See below.               |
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

`Tracks-S1/Track<league><track>,154` and `Tracks-S2/Track<league><track>,400`: leagues 1–4 tracks 1–4, league 5 track 1 (the final) and league 9 tracks 7 and 8 (Killer's). Both file types hold the same `,154` packing and unpack to 25936 (`&6550`) bytes with the same layout. The front end loads the file to `&5444C` (`[&23058]`), so a track offset `o` is address `&5444C + o`. Words are little-endian and signed. Port: `load_race` (`src/load.c`), `world_probe` and `world_map` (`src/world.c`).

The object coordinates X and Y lie in the ground plane and Z is the height: 0 on the ground, negative above it. A car's position (car `+&64`, `+&68`, `+&6C`) is in units 1024 times finer: object units `<< 10`.

| Offset  | Size        | Content                                                          |
| ------- | ----------- | ---------------------------------------------------------------- |
| `&0000` | `&27EC`     | Object list: up to 511 records of 20 bytes.                      |
| `&27EC` | 20          | Fine grid header.                                                |
| `&2800` | `&27EC`     | Fine grid cells: up to 2555 words.                               |
| `&4FEC` | 20          | Coarse grid header.                                              |
| `&5000` | `&116C`     | Coarse grid cells: up to 1115 words.                             |
| `&616C` | 32          | Killer's spare grid places: four (X, Y) pairs.                   |
| `&618C` | 4 + 40 × 12 | Track-side cameras: the count minus 1, then (X, Y, Z) each.      |
| `&6370` | 12          | Prize money for places 1–3 (`Ka%` = `&5A7BC`).                   |
| `&637C` | 11 × 12     | Reset points for reset tiles 0–10: (X, Y, Z) each, in car units. |
| `&6400` | 336         | Trailer (`Ia%` = `&5A84C`).                                      |

Unused space is mostly 0, but the camera, reset and name slots often hold leftover bytes past their last entry.

### Object list

Each record is five words: X, Y, Z, type and distance. The type indexes the model table at `&2B8CC` in `Code` (see Models below). The distance is 0 in the file; the scene code (`&24B38`) writes each frame's distance from the camera into it.

Trailer word +0 is the index of the last static record (records 0 to n). It goes to `[&249B0]`; each frame `&24868` resets the frame's count `[&249AC]` to it, and `world_insert` (`&244E4`) adds the cars, their shadows and other moving models after it. The records come in order: first those indexed by the fine grid, then those of the coarse grid (one record is often in both), then a few with no grid cell. The last group includes types −2 and −3, models whose pointers lie just before the table; the scene code keeps their world position instead of taking the camera's off it (`M_CAM_NEG`). The animated parts are types 143–145: `&29D2C` puts a frame's model pointer into those table slots.

### Grids

The collision probe (`world_probe`, `&23CB4`) finds the objects near a point from two grids over the object list. Each header is five words:

| Offset | Content            |
| ------ | ------------------ |
| +0     | Columns            |
| +4     | Rows               |
| +8     | X origin           |
| +12    | Y origin           |
| +16    | Columns × rows − 1 |

The cells follow the header at once, row by row (cell = row × columns + column). The fine grid has cells of `&2000` units: column = (X − origin X) >> 13. The coarse grid has cells of `&4000` units and stores its origin negated: column = (X + origin X) >> 14. A point outside a grid has no cell. A cell word is the cell's first record's offset from the track start shifted left by 8, ORed with its record count minus 1. An empty cell is 0, which the probe still reads as record 0 alone. The probe checks the 3 × 3 cells round the point in each grid, and each record's model's surface handler (model `+&14`), until one hits.

`world_map` (View Track) takes the plan's extent from the fine grid's origin (`&56C40`, `&56C44`) and the coarse grid's columns, rows and origin (`&59438`–`&59444`).

### Track-side cameras

`&5DA10` in `Car_code` aims the track-side camera view from whichever of these points is nearest the car (by the largest of the three coordinate distances, the car's position `>> 10`). The count word is the number of cameras minus 1. There is room for 40; a stored 40 also reads the prize words as a 41st.

### Reset points

Killer's tracks and The Ultimate have reset tiles: surface types −`&12` to −`&1C`. When trailer byte +5 is 1, a car on one moves to that tile's reset point (`race.c` `reset_tile`, the table pointer `[&6FC6C]` = `&5A7C8`) with the `Transport` sound. In Killer the HUD shows the last reset tile.

### Trailer

| Offset | Size    | Content                                                                                                                                                               |
| ------ | ------- | --------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| +0     | word    | Index of the last static object (see above).                                                                                                                          |
| +4     | byte    | Type: 0 Country, 1 Arctic, 2 Desert, 3 Lunar (`?Ma%`). Names the type on Track information and picks the sky and ground colours (`PROCfb`).                           |
| +5     | byte    | 1: the track has reset tiles (`&5A851`).                                                                                                                              |
| +8     | word    | Animation speed (`[&710EC]`, then `[&2B4A4]`): the wave's phase step a frame. Signed: −144 to 128.                                                                    |
| +12    | byte    | Goes to `[&6FCA0]`. 0 on every track; use unknown.                                                                                                                    |
| +13    | byte    | Laps (`[&70260]`).                                                                                                                                                    |
| +14    | byte    | Rating, 0 Novice to 7 Stunt Racer (`& 7`).                                                                                                                            |
| +15    | byte    | Grid layout (`?Va%`, `&5A85B`): index into the grid tables at `&6ECE0`, `&6ED14` and `&6ED24`. 0–3.                                                                   |
| +16    | byte    | Series (`?Wa%`).                                                                                                                                                      |
| +17    | byte    | League (`?Xa%`).                                                                                                                                                      |
| +18    | byte    | Track (`?Ya%`). With +16 and +17, checked against the file name: a mismatch is a renamed file (`load_race` returns −2).                                               |
| +19    | byte    | 3 on every track; use unknown.                                                                                                                                        |
| +20    | byte    | 1: computer cars may start at the spare grid places at `&616C` (`&5A860`). Set on Killer's tracks, except `Tracks-S1O/Track97`. `car_reset` shifts the pairs `<< 10`. |
| +21    | byte    | 1 on Killer's tracks, else 0; use unknown.                                                                                                                            |
| +24    | 40      | Track name, `&0D` terminated.                                                                                                                                         |
| +64    | 5 words | Checkpoints (`[&6FB34]`): fine grid cell numbers, in ascending order. A lap counts when the car has passed all five. 0 on Killer's tracks.                            |
| +96    | 5 × 48  | Advice: five lines, each `&0D` terminated, with `#nn` colour codes.                                                                                                   |

Bytes +6, +7, +22, +23 and +84 to +95 are 0 on every track.

## `RecNN` and `Recorder` videos (24936 bytes, loaded at `&75CCC`)

Each track's `RecNN` file and each video in `Recorder` (or saved from the
results screen) is the same block, `&75CCC` to `&7BE34` (`ih%` to `uh%`). The
track files are packed (`Tracks-S1/RecNN,ffd`, `Tracks-S2/RecNN` with no type).
The `Recorder` files are stored unpacked. The port's `load_race` loads the
track's file after the track. Killer tracks (league 9) have no `RecNN`. Once
a race is over, the block holds that race, so a saved video is the last
session.

| Offset  | Size        | Content                                    |
| ------- | ----------- | ------------------------------------------ |
| `&0000` | 6 × `&1000` | Control streams, one for each car slot 0–5 |
| `&6000` | `&168`      | Header (`&7BCCC`)                          |

### Streams

Slot s's stream is the `&1000` bytes from `[&75090 + s·4]` = `&75CCC` +
s·`&1000`. A stream is a list of (bits, frames) byte pairs, and `&FF &FF`
follows the last one. A car holds the bits for the step's count of frames,
then moves to the next step (`&753F0`). Bits `&FF` play back as 0.

| Bit   | Meaning                                       |
| ----- | --------------------------------------------- |
| `&01` | Steer left                                    |
| `&02` | Steer right                                   |
| `&04` | Accelerate                                    |
| `&08` | Brake                                         |
| `&10` | Nitro                                         |
| `&20` | Turbo boost                                   |
| `&40` | Set by the recorder once the car's laps are done |

The recorder (`&7557C`, `&75674`) starts a new step when the bits change or
the count reaches 255. A stream that reaches `&FFC` bytes stops and its slot
is noted in `[&7505C]`. A car's frame total is its race time plus 65 (the
start). In the video files many streams carry steps left over from earlier
recordings after the length of the video.

### Header

| Offset  | Address   | Size     | Content                                                                                                                       |
| ------- | --------- | -------- | ----------------------------------------------------------------------------------------------------------------------------- |
| +`&000` | `&7BCCC`  | 6 bytes  | `dh%`: 0 not in the race, 1 follows its stream, 2 parked at a Killer spare place. Bytes +6 and +7 are 0.                      |
| +`&008` | `&7BCD4`  | word     | Type (`!pd%`): 0 practice, 1 qualifying, 2 race, 7 Killer. FNK names it from `&715D8` + 16 × type. 0 in every `RecNN`.        |
| +`&00C` | `&7BCD8`  | 6 words  | Qualifying lap times (`de%`), in frames.                                                                                      |
| +`&024` | `&7BCF0`  | 6 words  | Race times (`ge%`), in frames. 35998 for a wrecked car, 35999 for no time.                                                    |
| +`&03C` | `&7BD08`  | word     | Track (`!gd%`).                                                                                                               |
| +`&040` | `&7BD0C`  | word     | League (`!fd%`).                                                                                                              |
| +`&044` | `&7BD10`  | word     | Series (`!ed%`). The front end checks these three against the file's name.                                                   |
| +`&048` | `&7BD14`  | 6 words  | Grip, to `&6FB54` (16384 = 100%).                                                                                             |
| +`&060` | `&7BD2C`  | 6 words  | Engine, to `&6FB6C` (65536 = 100%).                                                                                           |
| +`&078` | `&7BD44`  | 6 words  | Nitro, to `&6FB9C` (5120 = full).                                                                                             |
| +`&090` | `&7BD5C`  | 6 words  | Turbo boost, to `&6FB84` (64 = one boost).                                                                                    |
| +`&0A8` | `&7BD74`  | 4 × 6 words | Gear change speeds for 2nd to 5th, to `&6FBB4`, `&6FBCC`, `&6FBE4` and `&6FBFC` (628.7 a unit).                            |
| +`&108` | `&7BDD4`  | word     | To `[&6FC54]` at the race's setup. Meaning unknown; 0 in every file.                                                         |
| +`&10C` | `&7BDD8`  | word     | 1 when player 2 leads: player 2 updates first and the players' grid places swap.                                              |
| +`&110` | `&7BDDC`  | word     | The slot the view follows (`!ld%`); 6 for the split screen.                                                                   |
| +`&114` | `&7BDE0`  | word     | Player 1's slot (`!jd%`).                                                                                                     |
| +`&118` | `&7BDE4`  | word     | Player 2's slot (`!kd%`); 255 for none.                                                                                       |
| +`&11C` | `&7BDE8`  | word     | Players (`!hd%`), 1 or 2.                                                                                                     |
| +`&120` | `&7BDEC`  | word     | `!id%`: 1 puts player 1 at grid place 0, otherwise place 2.                                                                   |
| +`&124` | `&7BDF0`  | word     | Length in frames (`!sd%`): player 1's frame total. The details panel shows it in tenths of a second (36000 = an hour).       |
| +`&128` | `&7BDF4`  | 16 bytes | Player 1's name (`$qd%`), `&0D` terminated. Bytes after the `&0D` are left over from earlier names.                          |
| +`&138` | `&7BE04`  | 16 bytes | Player 2's name (`$rd%`), as player 1's. Set even when there is one player.                                                   |
| +`&148` | `&7BE14`  | word     | Sabotage count (`!Gk%`), to `[&5ACD0]`.                                                                                       |
| +`&14C` | `&7BE18`  | word     | To `[&5ACD8]`: the sabotage's position. A car whose `+&EC` >> 6 plus this is `&384` is bumped.                                |
| +`&150` | `&7BE1C`  | 6 words  | Race distances (`fe%`) in 1/100 mile. The penalty uses 95% of the least; Track information shows the mean.                    |

Leaving a race (`&709C4`) copies the car tables at `&6FB54`–`&6FC10` back to
the header, and a live race stores its length. `game_load_video` refuses a
header with players outside 1–2, a slot above 5 or a view above 6.

In the `RecNN` files one player drives a computer car's slot (the view and
player 1 are the same slot, player 2 is 255) and the names are the
developers'. The `Recorder` files hold races (`AceJump`), qualifying (`JC2`, `Spin`),
practice (`LongJump`, `OverTake`, `TEST`, `THOL1`) and Killer games
(`FIGHT1`–`FIGHT5`, `First`), the Killer ones with two players and the other
cars parked (`dh%` 2).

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
