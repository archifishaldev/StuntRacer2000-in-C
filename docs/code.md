# Stunt Racer 2000 code map

Addresses are logical addresses in the race dump (`orig/dumps/dump00_log.bin`).
The dump comes from the 1998 build in the emulator's HostFS (see "Versions" below).

## Versions

The source material covers three builds:

| Build         | Where                                                        | Notes                                                                                                         |
| ------------- | ------------------------------------------------------------ | ------------------------------------------------------------------------------------------------------------- |
| 1993          | `orig/!SR2000`                                               | 14 Sep 1993 files; `Code` and `Control` dated 29 Sep 1993. `AutoDrive` copy protection. Season 1 tracks only. |
| 1994 RPC      | `orig/SR2000-1994`                                           | RPC-compatible ADFS release. Its `Extras1` directory supplies `Tracks-S2`.                                   |
| 1998          | `orig/SR2000-1998` (copy of the emulator's HostFS `!Sr2000`) | 18 Aug 1998 files. No `AutoDrive`. Adds `Tracks-S2`, `Drivers`, `Recorder` data, `Connect` and `SwapTracks`.  |

Dump 00 and `orig/re/runimage.bas` are from the 1998 build. Its files match the dump at 94–100 % of words; the difference is runtime data. The 1993 `Control` is a different build: its vectors are shifted, so it must not be mixed with the dump. The port supports the 1994 RPC and 1998 builds, detected from the unpacked `Control` size (`0x7E48` and `0x7E38` respectively); its address map translates the 1998 logical addresses to the 1994 module layout.

The supported builds' packed files carry either `,154` or `,ffd`, so the loader ignores the type suffix.

## The BASIC front end

`orig/re/runimage.bas` is `!RunImage` detokenised by `tools/basic.py`. The program was crunched before release: its first line reads `REM>RAM::RamDisc0.$.!RunImage squished by MH's BASIC cruncher v1.30 16/9/89 On 23 Jul 1993`. The cruncher removed the comments and spaces, joined statements onto long lines and renamed every procedure, function and variable to a short generated name (`PROCaa`, `FNk`, `PROCja`, `Jl%`, `zg%` and so on). The original names are lost. The names in these notes and in the port's comments are the crunched ones, so they can be found in `runimage.bas`, and line numbers are those of `runimage.bas`. What a routine does has to be worked out from its code: a name says nothing about it.

The 1998 build also holds `!RunImageO`, which looks like the unedited program. `!RunImage` differs from it in four lines:

- Line 150 opens the serial port with `OS_SerialOp 1,0` instead of `1,28`.
- Lines 510 and 1620 drop `MOUSESTEP2`.
- Line 4910 starts the garage with `V%=50000:REMa%(l%,7)` instead of the driver's money, `V%=a%(l%,7)`. Line 5140 writes `V%` back, so each visit to the garage gives 50000 credits.

The port follows `!RunImageO` in the garage, which starts with the driver's money. The menus' pointer is the host's mouse, so `MOUSESTEP2` has no counterpart.

## Memory layout (from the BASIC `b%()` table, line 14380)

| `b%()` | Address  | File        | Role                                                                                                            |
| ------ | -------- | ----------- | --------------------------------------------------------------------------------------------------------------- |
| 0      | `&8F00`  | `Poly_Code` | Five vectors at `&8F00`, then dense code (polygon drawing).                                                     |
| 1      | `&23028` | `Code`      | Vector and pointer table at the start; code to about `&2B000`, then data. `[&23058]` = `&5444C` = track buffer. |
| 2      | `&61058` | `DashBd1`   | Dashboard graphics. Passed to the renderer.                                                                     |
| 3      | `&68C44` | `DashBd2`   | Dashboard graphics.                                                                                             |
| 5      | `&5AC9C` | `Car_code`  | Branch table, then car update and render code.                                                                  |
| 7      | `&6DE54` | `Control`   | Front-end vector table (`b%(7)!n`), car records and the race loop.                                              |
| 8      | `&6C254` | `Messages`  |                                                                                                                 |
| —      | `&5444C` | `TrackNN`   | Loaded per race.                                                                                                |
| —      | `&75CCC` | `RecNN`     | Loaded per race; overlaps the end of `Control`.                                                                 |

## Entry points

BASIC starts a race with `!td%=3 : CALL od%`. Here `od%` is `Control` vector 0, a command dispatcher, and 3 means "race" (`PROCDa`, line 4450).

`Car_code` branch table:

| Vector   | Target   | Role                                                                                                                                      |
| -------- | -------- | ----------------------------------------------------------------------------------------------------------------------------------------- |
| `&5AC9C` | `&5BA5C` | Update one car. R0 = car record, R1 = 0 for a human player and 1 for AI, R2 = 0. The player path reads keys with OS_Byte &81 at `&5DA10`. |
| `&5ACA0` | `&5B120` | Render a view. R0 = car record, R2 = `&61058` (dashboard), R3–R5 = flags. Starts with the sky and the dashboard needles (`&25FDC`).       |
| `&5ACC0` | `&5D35C` | Once per frame after all cars: car-to-car collisions over the list at `&5D808`, then sparks (`&5AFFC`). C: `car_collide`.                 |
| `&5ACC8` | `&5D830` | Nearest two other cars to R0 and which side they are on.                                                                                  |
| `&5ACCC` | `&5AD88` | Unknown.                                                                                                                                  |
| `&5ACD4` | `&5AD4C` | Clear the spark slots at `&60098`.                                                                                                        |

## Race frame loop (`Control`, `&6F758`–`&6F8FC`)

The lap logic (`&6F100`) calls `&6F758` once a frame with R0 (stored at `&5ACA8` and `&6F72C`) and R1 (stored at `&6F730`). The return address goes in `[&6F724]`.

0. Call `&24868`. It resets the world object list (`[&24394]` = `[&24398]`, `[&2439C]` = `[&243A0]`, `[&249AC]` = `[&249B0]`) and empties the depth-sort list (`&2313C`). The sort list has no bound. Without this reset it grows by about ten nodes a frame. After roughly 200 nodes it overwrites the literals of `world_probe` at `&23B98`.
1. For each car slot from 5 down to 0, skip the human players and call `Car_code` update (`&5AC9C`). The car record pointers are in a table at `&6ECF0`.
2. Update player 1 (`[&6FB0C]`) and player 2 (`[&6FB10]`, `&FF` = none). The player index for the view is `[&6FC14]`.
3. Call `&5ACC0`.
4. Frame limiter: read OS_Byte &B0 (the 50 Hz vsync countdown) until it is 0 or above 5, then write 5. The game logic therefore runs at most once per 5 vsyncs, which is **10 Hz** on a 50 Hz display. This still needs confirming in the emulator.
5. Wait until the previous flip is done (`[&6ED10]` ≠ `&FF`).
6. Render the player's view (`&5ACA0`).
7. Set `[&6ED10]` = `&FF` and claim EventV (OS_Claim &10) with the handler at `&6E8B8`.
8. Loop back via `[&6F724]` = `&6F54C`. The top bits are 26-bit PSR flags.

The EventV handler (`&6E8B8`) acts only on event 4 (vsync). It swaps the display bank (OS_Byte &71 and &70 with two banks), sets `[&6ED10]` = 1 and releases itself. When a fade is active it writes the palette with OS_Word &0C instead.

## Race control pass (`&6F0EC`–`&6F57C`)

`&6F0EC` runs R0 frames. R1 goes to the frame loop as the camera mode and R2 is 1 to play or 0 while paused (`1 − [&75054]`). When `[&6FB18]` = 1 (a replay) and the frame count has reached the recording's end `[&7BDF0]`, `&6F0A0` pauses instead. Each frame:

1. `&75200` reads the keys. Escape on its own sets `[&7504C]` = `&FE` (quit). In a race (`[&75040]` ≠ 0) P toggles the pause flag `[&75054]`. In a replay the keys choose a camera into `[&75050]`.
2. `&753F0` fills the control bits of each car at `&75074`. The players' bits come from the input driver `&7555C`. Each computer car plays back a stream of (bits, frames) byte pairs from `[&750C0 + slot·4]`; `&FF` ends the stream.
3. If playing: animate the track parts (`&2B4B0`, `&2B64C`, `&2B594`, each picking a model frame with `&29D2C`) and copy the bits to car `+&54`. Increment the frame count `[&75058]`. While `[&6FC8C]` < 6, count the lap time in frames (`&70418`) and in digits (`&6F618`).
4. Checks for a finished car, the reset tiles (types −&12…−&1C, from the table at `[&6FC6C]`) and, while `[&6FC8C]` < 3, the checkpoints and the line (`&70C60`). The five checkpoints are fine grid cells at `&5A88C`. A lap counts when all five are passed (`&71084`, a byte each). `&70FA4` then sets the race position at car `+&118`.
5. Call the frame loop `&6F758`.

The timed mode (`[&6FCA4]` ≠ 0, set by `race_start` when `[&6FC8C]` = 7) is Killer. A crashed player's car (`+&FC` set) starts a countdown of `&32` frames in `[&701B8]` or `[&701BC]` (`&6F5A8`; `&FF` is off). When it runs out (`&6F1C4`–`&6F30C`) the car loses a life (`[&701B0]`, `[&701B4]`) and, with lives left, goes back to its start (`&6EA40`). A player with no lives left ends the game (`[&7504C]` = 0), and the other player loses a life too if its countdown was running.

## Two players

PROCq with `_%` = 2 sets the split screen: P2's slot in `[&6FB10]` (`!nd%`) and `[&7BDE4]`, the view `[&6FC14]` = 6, `[&6FB50]` (`!Fk%`) = 1 for the half-height dashboard and lap counter, two players in `[&701A4]` and two input players in `[&7503C]`. P2's scanner flag is `sk%!4` (`[&6F738]`). The frame loop (`&6F9E8`) then updates both cars (P2 first when `[&7BDD8]` = 1), runs the collisions and draws P1's view in the top half and P2's in the bottom, resetting the model sort between them. The HUD draws P2's half at `&70618`, `[&70C1C]` (`&5000`) bytes lower.

Killer (PROCEa) is two players on Track97 or Track98 (league 9, tracks 7 and 8; no recording) in slots 0 and 1, with state `[&6FC8C]` = 7 and 1 to 99 lives each (3 by default). The HUD shows each player's lives and the last reset tile `[&708E0 + 4p]` instead of the times (`&70428`, `&708F4`). The winner is the player with more lives left. The tag game (`[&7046C]`) needs the serial link and is not ported.

## Race loop (`&6FFC0`–`&709C0`)

Each pass:

1. Advance the race order of the computer cars on a checkpoint or the line (`&6FFE4`: car `+&120`, once per visit by `+&11C`).
2. Run one control pass (`&6F0EC`).
3. If `[&6FC78]` = 1 (the race is over), hand the players' cars to the computer (`&70070`–`&70200`).
4. Draw the overlay (`&70204`) into the bank just drawn. The lap time uses the big font (`&73B78`, 16×16 glyphs with an AND and an OR mask, table at `&73AB4`). The laps left, position and radar arrows use the small font (`&71880`, 8×8, at `&71A54`). The arrows show the nearest car on each side, found by `&5D830` every eighth frame. Messages (best lap, checkpoint, laps) stay up while their countdowns at `&703F4`–`&70404` run.
5. While left Ctrl (internal key 4) is held, wait (`&70850`).
6. Play the checkpoint sounds (`&70868`).
7. Count down `[&701AC]` (the end-of-race timer; `&FF` is off). At 0 (`&70ADC`) the race ends (`[&7504C]` = 0), unless a car's `+&FC` is between 1 and &1D; then the timer restarts at &3C.
8. Loop while `[&7504C]` = `&FF`.

## Car record

The records are &124 bytes each; seven of them start at `&6E0BC`.

| Offset   | Meaning                                                                 |
| -------- | ----------------------------------------------------------------------- |
| `+&64`   | Position X, Y, Z (3 words). Copied to `+&C4` at the start of an update. |
| `+&7C`   | Two words, probably angles. Copied to `+&E0`.                           |
| `+&EC`   | Value used `>> 6`, compared with &384. Possibly a track position.       |
| `+&FC`   | 1 or 2.                                                                 |
| `+&104…` | Pointers into `Poly_Code` (models).                                     |

## C port

The C code has no mutable statics. Everything it keeps lives in one game
state, `struct sr` (`src/sr.h`). `sr_new` creates it and every function that
needs it takes it as `g`. The state holds a copy of the original memory
(`g->mem`, see `src/mem.h`). Routines read and write the same addresses as the
ARM code, including the globals that live in literal pools, so
`tools/difftest.py` can run a routine under Unicorn and in C from the same dump
and compare all of `&0`–`&80000`. It reaches the state through the accessors
`sr_mem`, `sr_screen`, `sr_keys` and `sr_snd_log`.

The game and its host are apart, as in ChaseHQ. `src/sr2000.h` is all a host
sees: `sr_new`, `sr_run`, `sr_free`, `snd_mix` and `struct sr_host`, the
callbacks for the screen, the clock, events, the controls and their bindings
and the sound's lock. `sr_run` (`src/runimage.c`, after `!RunImage`) keeps the
original's blocking loop: the intro, the front end, the entrant browser, the
sessions, the wipes and the attract modes, its own state in
`struct runimage`. `src/sdl.c` is the SDL3 host: the window, the key and game
controller mapping, `keys.txt`, the audio stream and `SR_SHOT`'s `shot.ppm`,
its state in `struct platform`. Only `sdl.c` includes SDL, and it includes
only `sr2000.h`.

| Routine                                                                                                       | C                                                    | Test                              |
| ------------------------------------------------------------------------------------------------------------- | ---------------------------------------------------- | --------------------------------- |
| `&26350` divide                                                                                               | `arc_div`                                            | `div`                             |
| `&5DE00` gear test (`ki%`)                                                                                    | `game_gear_test`                                     | `gears`                           |
| `&6EEC8` entrant browser view (`pn%`)                                                                         | `race_view`                                          | `browse`                          |
| `&5AD88` one model alone, no sky (`Da%`, PROCOa)                                                              | `race_model`                                         | `killer`                          |
| `&25B74` View Track plan (`gl%`)                                                                              | `world_map`                                          | `map`                             |
| `&23CB4` collision probe and its 130 surface handlers (`&23C94`–`&2B3E8`)                                     | `world_probe`                                        | `probe`, `tracks`                 |
| `&244E4` display-list insert                                                                                  | `world_insert`                                       | `insert`                          |
| `&5BA5C` car update                                                                                           | `car_update`                                         | `car`                             |
| `&5D35C` collisions and sparks                                                                                | `car_collide`                                        | `car`                             |
| `&C480` set window                                                                                            | `poly_window`                                        | —                                 |
| `&C6B0` polygon and line fill                                                                                 | `poly_draw`                                          | `poly`                            |
| `&C5EC` plot a byte                                                                                           | `poly_plot`                                          | `poly`                            |
| `&C4C4` filled ellipse                                                                                        | `poly_ellipse`                                       | `model`                           |
| `&25530` view matrix                                                                                          | `model_matrix`                                       | `model`                           |
| `&26054` ground quad                                                                                          | `model_horizon`                                      | `model`                           |
| `&24FD0` draw one model                                                                                       | `model_draw`                                         | `model`                           |
| `&24A18` sky and scene                                                                                        | `model_scene`                                        | `scene`                           |
| `&2313C` / `&23164` / `&25E3C` depth-sorted list                                                              | `model_sort_reset`, `sort_insert`, `sort_draw`       | `scene`                           |
| `&61058`, `&68C44` dashboard sprites                                                                          | `armlet_call` (interpreted)                          | `dash`                            |
| `&5B120` player view, with the engine and skid sounds                                                         | `view_draw`                                          | `view`                            |
| `&6F77C` race frame, one player                                                                               | `race_frame`                                         | `frame`                           |
| `&6F0EC` race control pass (no replay or timed mode)                                                          | `race_run`                                           | `run`                             |
| `&2B4B0`, `&2B64C`, `&2B594` track animations                                                                 | `world_animate`                                      | `run`                             |
| `&6FFC0` race loop pass (one player)                                                                          | `race_loop`                                          | `loop`, `finish`                  |
| `&70204` overlay, `&73B78` big font, `&71880` small font                                                      | `hud_draw`                                           | `loop`                            |
| `&5D830` nearest car each side                                                                                | `car_nearest`                                        | `loop`                            |
| `&6FCD0` race start, `&710F8` setup, `&6EA40` grid, `&750DC` streams                                          | `race_start`                                         | `start`                           |
| front end file loads and race settings                                                                        | `load_race`                                          | `start`                           |
| front end season rules (`PROCN`, `PROCq`, `PROC_a`, `PROC\`a`, `PROCA`, `FN\``, `PROCSa`, `PROCGa`, `PROCwa`) | `game_setup`, `game_finish`, `game_buy`, `game_gear` | `ctest`                       |
| SoundChannels SWIs (ROM) and the voice modules                                                                | `snd_attach`, `snd_control`, `snd_mix`               | every test (SWI log), `ctest` |

## Starting a race from the files

The BASIC front end (`!RunImage`) loads each code file with `*CLoad` (the
`,154` packing) at the address in its `b%()` table: `Poly_Code` &8F00, `Code`
&23028, `DashBd1` &61058, `DashBd2` &68C44, `Car_code` &5AC9C, `Messages`
&6C254 and `Control` &6DE54. For a race it loads `Tracks-S<n>.Track<LT>` at
&5444C and `Rec<LT>` at &75CCC, then pokes its settings through the pointer
table at the start of `Control` and calls the routine named by its first entry (&6FCD0).

The settings `load_race` makes:

- From the track's trailer at &5A84C (`FNi`): [&249B0] = trailer+0 (the
  objects before the cars'), [&710EC] = +8 (animation speed), [&6FCA0] = byte
  +12, [&70260] = byte +13, [&6FB34] = 5 words at +64.
- From the recording (`PROCIa`): each car's parameters, 8 tables of 6
  words copied from &7BD14… to &6FB54…: grip (&6FB54, 16384 = 100%), engine
  (&6FB6C, 65536 = 100%), turbo (&6FB84, 64 = one boost), nitro used
  (&6FB9C, 5120 = all) and the four gear change speeds (&6FBB4–&6FBFC, 628.7
  a unit). They reach car `+&A4`, `+&A8`, `+&AC`, `+&8C` and `+&100`.
- `PROCq` for one player in slot 4: players [&701A4] = 1, slots [&6FB0C] = 4
  and [&6FB10] = &FF, view [&6FC14] = 4, live race [&75040] = 2, computer
  cars [&70BE8] = 1, screen base [&7499C], Messages pointer [&6F068].
- `PROC\`a`: [&75024 + 4s] = 1 for each computer car, 0 for the player.
- `PROCA`: driver names at &70B88, 16 bytes each (ASCII − 32, length in byte
  15). `load_race` uses numbered names; `game_setup` replaces them.

For the season `game_setup` then makes the session's own settings:

| Session  | [&6FC8C], [&715D4] | Player's slot  | Computer cars       |
| -------- | ------------------ | -------------- | ------------------- |
| Practice | 0                  | 4              | the player's choice |
| Qualify  | 1                  | 0              | none                |
| Race     | 2                  | the grid place | all                 |

It writes the slot to [&6FB0C], [&6FC14], [&7BDE0] and [&7BDDC], the
scanner to [&6F734], sabotage (a race only) to [&7BE14], the driver's car
(`PROC_a`) into the tables above, and the names from `Code/Names` (17 tracks
of 6 names, 16 bytes each, ended by a CR, at slot·16 + (track−1)·96 +
(league−1)·384).

After the session `game_finish` reads the best lap (&71094), the race time
(&6FC38), each car's wreck flag (car `+&FC`) and the recorded times of the
computer drivers: qualifying laps at &7BCD8 and race times at &7BCF0, 6
words each from the Rec file. The prize money for places 1–3 is 3 words at
&5A7BC, just before the track's info text. The rules:

- Qualify: the player's lap is sorted with the 6 recorded laps; places 1–6
  qualify on that grid place. A first pole earns 500 credits. A worse result
  never replaces an earlier qualification.
- Race: a wrecked car has no time, and more than three wrecks suspend the
  session. Places 1–3 earn the prize, end the qualification and move the
  driver to the next track (after track 4, the next league; league 5 is the
  Final).
- After a qualify that improves the grid, or a placed race, the car's grip,
  engine, turbo and nitro are read back from its record (`PROCSa`), so nitro
  and the turbo boost used are gone.

`race_start` then puts the cars on the grid: the X and Z of slot s come from
the tables at [&6ED24 + 4g] and [&6ED14 + 4g], where g is the trailer byte
+15. The heading comes from [&6ECE0 + 4g]. Below state 10 the first frame then
stands 1.5 s on the grid (&6FE30, 75 vsyncs): the port's runimage holds it
15 frames before the race loop, after a video's panel. Before a qualify, a race or Killer (`[&6FCC8]`, states 1, 2 and
6-9) the grid stands under a start sign (&6FF14-&6FFB0): `[&70410]` counts
3, 2, 1 and 0, each for 11 frames (`[&70414]` = 10 down) with the `Start`
voice at pitch `[&6FCC4]` (&1C00) on its first. Each frame puts the cars back
(&6EA40), draws the view (&6F758) into the bank at &1FF6000 and the sign over
it by VDU (&71388), which h% A%=3 B%=1 copies onto the bank shown. The sign
is a diamond, grey halves 11 and 10 from (404, 812) to (876, 812) and
(640, 654) to (640, 970), its face 0, 7 or 3 (GO); SRText's digit or `&B2`
(GO) at 50 by 40 pixels (VDU 23,17,7) in 9 then 15 (12 for GO), 8 left and
10 up. Two players (not the tag game) move it down 226. The port runs it in
`race_loop`, a frame a call. The screen wipe
away before a session (`Vb%`, &7460C, line 3940), after a video's panel
(line 2940) and before the attract mode's replay (line 14560) is in the
port's `wipe_away`.

`h%` (&749F8, `Control` vector) copies between the two screen banks; `A%`
picks the routine from the table at &749CC and `B%` the direction (1: the
bank at &1FF6000 onto the one at &1FEC000). The front end draws each panel
into the hidden bank (`PROCc(2)`, OS_Byte 112) and shows it with
`A%=1:B%=1:CALLh%`, 31 times in `!RunImage`: the notices (`PROCd`), Track
information (`PROCMa(TRUE)`, lines 3120 and 3930), a video's panel (line
2940), the entrant browser's pages (lines 14060 and 14070) and the menus'
title (line 12510). `A%=1` is a reveal over 36 vsyncs (0.72 s) of the
screen in 8 by 8 blocks, 40 by 32 (&74A44). Each vsync copies the even rows
of the blocks on diagonals d and d + 36 (column + row), d from 35 down to 0
(&74E30), and the odd rows of the blocks opposite them through the centre
(&74E58). So the even rows sweep from the middle to the top left and from
the bottom right to the middle, the odd rows the other way.
`A%=5` (&74BC4) brings in the series table (PROCla, line 7640) in the
same 8 strips of 32 rows as `A%=6`, but a pair at a time from the bottom,
20 vsyncs a pair, the even strip from the right and the odd from the left.
`A%=10` (&74DD0) sets every other pixel of the hidden bank to colour 9 in a
checker, darkening the view of the track before the scrolls of Show Keys (PROCua,
line 1890) and PROCgb (line 12510), whose title stays clear in the port.

The main menu (lines 830 to 900) shows by `u%`, which the screen before it
sets: 1 (the other menus, the garage, Configure Game and Track information)
slides it in with `A%=6` (&74C24), 8 strips of 32 rows over the old screen,
the even ones from the left and the odd ones from the right, 16 pixels a
vsync for 20; 2 copies it; 3 (New Driver and FNy's file panels, which show
with `A%=1`) fades it with PROCia; 4 (after a session) reveals it with
`A%=1`; 5 (Show Keys and PROCgb) calls `wb%` (&73DDC); 6 (a race's results,
line 4720) scrolls the screen away with `A%=8` (&74D60), which moves the
display start (OS_Word 22) 4 rows a vsync for 64, so the menu in the hidden
bank comes up from below. `wb%` runs 220 steps, two a vsync: step n takes the odd
pixels of the top half's rows n − 6j (j from 0 to 6) a colour darker through
the table at &73DB0, and the even pixels of the bottom half's rows
255 − n + 6j, then copies in the next screen's rows n − 42 and 297 − n, so
two darkening fronts meet in the middle. The port picks the transition in
`runimage` from `front_u`, the `u%` of the screen drawn before the menu.
With Fast Menu on, `!rp%` (&749C8, `b%(7)!472`) = `ma%` = 1 and every
`A%` but 2, 7 and 10 becomes 3, a plain copy (&74B3C), so the panel shows
at once. The port's `reveal` does it for a video's panel, each screen over
FNk(TRUE)'s view after the zoom (which shows the view alone): Track
information, the results, PROCgb's story and line 7330's notice, and the
browser's Performance page, opened and closed. Its other panels (the menus'
title, PROCd's other notices, which the port gives as a line under the menu)
show at once: the reveal is only a 0.72 s effect, so nothing waits on it.

Dump 01 is on track 11, which has no loops, ramps or water, so the car code for
surface types −8, −10, −2, −5, −11, −12, −51 and −14…−17 is not yet tested.
The `tracks` test covers the surface handlers on all 17 series 1 tracks.

### Surface handlers

Each model's word `+&14` is its collision handler, called with the probe
point relative to the object in r0, r1 and the model in r3. It returns the
surface type in fp (1 for none) and the ground height in ip. The probe height
is `[&23CA0]`. The handlers come in families that differ only in constants:
squares, bars, quarter rings (some raised to &2000 or &8000), ramps and
jumps (type −30), banked rings with heights from the table at &26C5C, boxes
with their limits in four literal words before the code, and slopes that take
their heights from the model's vertices. Two handlers (`&2A4EC` and
`&2B230`) walk a table of rows (x, y, −height) and interpolate between rows.
Some models point one word before the code, at a literal that runs as a
harmless `ANDEQ`.

## Screen and polygons

The race screen is mode 9: 320 × 256, 4 bits a pixel, 160 bytes a row, two
banks of &A000 bytes from `&1FEC000`. A colour byte holds two nibbles: even
pixels take the low one and odd pixels the high one. Polygons swap the nibbles
on every other row, so two-nibble colours dither. Lines (`n` = 2) do not swap,
and their single edge pixels take the swapped nibble.

`&C6B0` (R0 = points, R1 = colour, R2 = count 2–8) moves the points by half the
window in place, copies the first point after the last, walks each edge into
the (left, right) table at `&B824` and fills the rows with unrolled span
writers (tables at `&CC24`, indexed by x & 7 and then width). Upward edges
fill the left column and downward edges the right one, so either winding works.

## Models

`&24FD0` draws one display-list entry (pointer in R11: x, y, z, type at +&C,
distance at +&10). The type indexes the model table at `&2B8CC`. A model
header holds:

| Offset | Meaning                                                                                                                                                           |
| ------ | ----------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `+&04` | Face count − 1.                                                                                                                                                   |
| `+&08` | Vertex count − 1.                                                                                                                                                 |
| `+&0C` | Cull mode. 0 and 3 draw both sides of every face.                                                                                                                 |
| `+&10` | Far threshold (negative). When distance + threshold > 0, all vertices are projected once and nothing is clipped. Types below 0, &81 and &D8 never take this path. |
| `+&18` | Near plane depth.                                                                                                                                                 |
| `+&20` | Faces.                                                                                                                                                            |
| `+&28` | X and Y offset added to the entry position.                                                                                                                       |
| `+&30` | Vertices, 12 bytes each.                                                                                                                                          |

The vertices are moved relative to the camera (`[&255F8]`, or `[&24FB8]` for
negative types) and rotated by the matrix at `&25594` into `&4AFF8`, 16 bytes
each, as (x, depth, y). Each face is four words: vertex numbers as bytes
(counted from 1; a 0 from the third on ends the face), more vertex numbers,
colour and a distance threshold (the face is skipped when the entry is
further away). A second vertex of &FF makes a dot (third byte ≤ 2) or a ball
of that size, and a fourth vertex of &F6 makes an ellipse. Faces with a
vertex behind the near plane are clipped (`&25968`), then projected with the
table at `&4BB5C` and back-face culled by the sign of a cross product.

Models with &46 or &1A faces and a type ≥ &118 get 79 extra vertices
interpolated by `&258AC`.

## Scene

`&24A18` (R0 = screen, R1–R3 = view angles, R4–R6 = camera, R10 = sky
pattern, R11/R12 = window width and height − 1) fills the window with a
40-byte sky pattern (a level-view pattern at `&26008` when the pitch is near
&1100), draws the ground quad and walks the display list (`[&249A8]`,
`[&249AC]` + 1 entries of &14 bytes). An entry is skipped when it is outside
the model radius, behind its far threshold (header `+&10`) or off the
screen. Models with cull mode 0 or 2 are drawn at once. The others go into a
list sorted by depth (`&23164`) and are drawn furthest first (`&25E3C`) after
the walk.

Entries of negative type keep their world position and compare their depth
with whatever R10 holds: the far threshold of an earlier entry, a list offset
from `&23164` or a value left by `&24FD0`. The C reproduces the first two but
not the last; the `scene` difftest restores R10 across `&24FD0` in the ARM run
to match.

## Dashboard

`DashBd1` (`&61058`) and `DashBd2` (`&68C44`) are compiled sprites: ARM code
that copies runs of words from the data after it onto the screen, then masks
the needle area and branches on R1 (1–5) to more code for each variant. They
are game data, so the C runs them with a small interpreter (`src/armlet.c`)
that handles only the instructions they use.

## Player view

`&5B120` (R0 = car, R1 = split mode, R2 = dashboard code, R3 = radar on)
picks the screen bank (or the bottom half for split mode 2), draws the scene
from the car record's first seven words (angles, camera and an outside-view
flag at `+&18`) and, unless that flag is set, the dashboard: the sprite with a
variant from `+&70`, three needles from `+&74`, `+&70` and `+&EC` and a bar
from `+&8C`. Between the dashboard and the radar (`&5B454`–`&5B880`, unless
`[&5ACA4]` is 1) come the sounds. The two nearest cars in the list at `&5C9C4`
(normally the player's own car first) get engines on channels base+1 (or +3 in
split mode 2) and base+3, the base being `[&5ACDC]` (0, or 4 for player 2).
The pitch is `+&EC >> 4 + &1C00 + speed >> 5` plus half the clamped change in
distance along the line to the camera (Doppler, kept at `&5B9D8`/`&5B9DC`).
The amplitude falls by one step per `&4000` of distance. Channel base+2 gets
the skid (`WHEELMD`, or `grass_skid` on surface 1) and, from the control bits
at `+&54`, `BottomOut` (bit 0) and `SCrash` (bit 1, set by the sparks).
The sparks routine (`&5AE2C`) plays `EXPLODEMD2` on base+4 and base+2 for a
crash and mutes the skids for `&1E` frames (`[&5AE20]`). The race code plays
`Transport` (reset, if `[&6F188]`), `CheckPt`, `Lap` and `Finished` on
`[&70D8C]`+4.
The radar draws two lines and a dot for each car in the list at `&5D808`,
rotated by the car's heading (`+&58`).

## Palette

The game never sets the palette with VDU 19 or OS_Word &0C (only the fade in
the EventV handler touches it). The race palette was read from the kernel's
VIDC copy at `&1388` in the race dump: `&008 &00A &00F &050 &0A0 &0F0 &500 &A00
&F44 &000 &555 &666 &0FF &F83 &181 &FFF` (VIDC1 `&BGR`, 4 bits a gun).
BASIC's PROCfb(?Ma%) (line 16670, before a race at line 10500 and in FNk)
sets colours 13 and 14, the sky and the ground, with COLOUR from the track
type's 8 bytes at Zp% (`&6E09C`, Control's word 126): Country (the dump's),
Arctic, Desert and Lunar (series 1 tracks 21 and 32, series 2 tracks 14 and
23: a purple sky over grey). The colours stay until the next call, so the
menus after a race keep them. The port calls it at the same places: PROCq's
`start` and FNk's `browse_begin` and `backdrop_begin` in `src/runimage.c`.

## Input

The player's control bits are in car `+&54`: 1 and 2 steer, 4 accelerates,
8 brakes, `&10` burns nitro (with 4 or 8) and `&20` fires the turbo boost.
They come from the input driver at `&7555C`, which jumps through the
table at `&75540` by the player's device (FNJ of the driver's control
method `a%(player, 1)`, line 2580): 0 and 1 the keys (`&7574C`, `&757CC`),
3 the mouse (`&75A34`), 4 the serial link, 5 the RTFM joystick and 6
Acorn's. The mouse steers by the pointer's x, which line 10560 puts at 640
with MOUSESTEP `a%(player, 6)`·2: 64 OS units or more either side steers;
Menu accelerates, Select brakes and Adjust burns nitro, with Space the
turbo boost. The main menu's control method buttons (PROCY, line 2440)
step `a%(player, 1)` through Keyboard, Mouse and Joystick (FNt); Adjust on
Mouse steps its speed 1 to 3, and two drivers may not both have the mouse
(a loaded driver gives it up, PROCY(eh%, 99)). The port's `controls`
callback is given each racing player's method: the keys or game
controller buttons, which are redefinable and kept in `keys.txt` in the
SDL preference directory, beside `driver.txt` and `driver2.txt`, or
the host's mouse, its moves stepped as RISC OS's. The port's Adjust on
Keyboard or Joystick opens the screen that redefines them. As in the
original there are three sets of six keys. Device 0 reads the keys of a
player alone at the keyboard (`&7574C`: Z, X, ', /, Return and Space),
whichever player it is. When both players race on the keys, the race start
(`stream_reset`) makes both device 1 (`&757CC`): player 1 has X, C, A, Z, V
and Space and player 2 the keypad's 2, 3, −, +, Enter and 1 (`&75898`). The
port's defaults are these; its `controls` callback is given
`CONTROL_SHARED` for device 1. The original takes no turbo boost from
Space while keypad +, keypad Enter and C are all held; the port does.
Player 1's and player 2's game controller buttons are kept with the
first two sets. The input driver's common tail (`&7557C`) adds bit `&40` once the player's laps are done and records the bits for the instant replay.

As in the original, whose main menu has New, Load, Save, Garage and Series table items for drivers 1 and 2, there are two drivers, each with its own season. With both drivers, `ob%`'s button (line 800) picks who plays: Player 1 Only, Player 2 Only or Both Players. Driver 1 is kept in `driver.txt`, driver 2 in `driver2.txt`. The Options screen's Load driver and Save driver (PROCO and PROCP, lines 7200 and 7370) read and write the original's `Drivers` files, so the game's own (`Default`, `Jesper`, `Restore1`...) load and the port's saves (`Drivers.<name>` in the preference directory) load in the original. A file is BASIC's `PRINT#` of the name (`&00`, the length, the characters reversed) and `a%(player, 0)` to `a%(player, 79)` EOR 170, then their sum AND 65535 (each `&40` and four bytes, high byte first). A wrong sum suspends the driver, as line 7330 does: FNk(TRUE)'s zoom of the loaded track and the race marshals' notice over it (PROCd style 1 at 640, 654), until a key. The port keeps only the fields it uses: on saving, the rest are those of a new driver (`a%(2)` TRUE, the seasons of series 3 to 9 in league 1 at track 1), so `Drivers.Default` saves back the same, byte for byte.

A new driver's name can be a cheat (PROCka, lines 2670-2780, `game_cheat`): the names are in `k%()` (line 14420) as letters less 65, and the name need only begin with one. XtraWonga sets the money to $50,000, SkiptraXB moves to the next track (PROCGa), AardvarK qualifies with no best lap at a random grid place and BettaCar adds 1 to `a%(24)`, which PROC_a multiplies into the car's grip, engine and gears. The cheat is applied to the other driver (`a%(3 − n)`), which is marked (`a%(23)` = TRUE), and no new driver is made. The border then flashes a random red and blue (`VDU 19,0,24`) for half a second; the port flashes its frame for the border, as for Quit.

The main menu is PROCha's (lines 430-820): GCOL 16,1's pattern (ECF 1, colours 9 and 10 in a check), the SR1 logo, PROCd's two panels and PROCb's buttons, Code.Icons' sprites (`*SLOAD` at line 240) on a grid of 100 by 80 OS units from PROCe's offset; type 2 buttons are drawn twice the size (`CALL ia%`). Each button has a frame in colour 9, the chosen one 15, and PROCX prints the chosen one's label at PROCu's 640, 238. The original moves a pointer with the mouse or the arrow keys (FNm, lines 1000-1040: the arrows or ', /, Z and X move it 16 OS units a vsync while held, FNz, FNA, FNV and FNW); the button under it is chosen, and a click (front_click) chooses the button whose frame is under the pointer, with the button pressed: FNm's `p%` (lines 930-1090) is -1 for Select or Space, +1 for Menu or Return and 0 for Adjust or Shift, and each choice that steps a setting adds it (`KEY_SELECT`, `KEY_OK` and `KEY_ALL`). With two players line 800 draws `ob%`'s button (`2play1`, `2play2` and `2play3`: Player 1 Only, Player 2 Only and Both Players, line 1860) at the bottom; each player's row has its own Garage, New, Load and Save Player, control method and Statistics. Each row's control method button steps Keyboard, Mouse and Joystick (PROCY, line 2440). Killer (`killer`) opens PROCva's screen. The clock's hands show the local time (line 820). After 20 s without a key FNm (line 980) calls `Kb%` (`&74F80`) each 10 cs until 27.5 s: it passes each pixel of the screen's top 65 rows through a table, so colours 0, 12, 15, 13, 8, 7 and 2 cycle over the logo while the pattern stays. A key or a move of the mouse (line 970) redraws the menu and starts the 30 s again. FNm runs it on each of its menus but the entrant browser (FNm(7)); the port does it on all those but the browser. Line 530 prints the title in SRText's glyphs (colour 12), one of two lines chosen by `hb%`: 1 at the start, flipped with a chance of 1 in 10 each time the menu is entered (line 510). All of PROCha's buttons are drawn where the original draws them, player 2's row too; Make players disk and Serial Game do nothing, Serial Speed and Change Drive change only their own sprite and label.

The practice menu (PROCna, lines 2970-3180) and Killer's (PROCva, lines 3290-3430) are button grids too. A button whose PROCb `tc%` is 0 or more has PROCf's digit printed over its sprite (`tc%` − 10 lower when it is 10 or more): the practice League and Track, Killer's track. Practice has Start, the `solo0`/`solo1` toggle (`ab%`: "Other Players", the default, or "Solo Game"; in two players, head to head), League, Track, Track Information, View Track, Demonstration and Return to Menu, under the title "PLAYER n PRACTICE" or "2 PLAYER PRACTICE" and the line "Practice - League n Track n Series n". Killer has Start, Killer Track 1 or 2, Increase and Decrease Lives (1 to 99) and Return to Menu. The garage (PROCwa, lines 4910-5150) has Extra Grip, Tune Engine, 2 Units Nitro, Turbo Boost and Scanner, Masonic Help and Sabotage, Gear Ratios and Return to Menu, with the player's sprite and money in the top panel (PROCd style 4: colour 3). The money and Killer's lives (line 3360) are PROCPa's big digits: FNL's digits with no leading zeros in the race's big font (`&73B78`; glyph 18 is £), 32 pixels apart and doubled by CALL ia% and PROCG's bars for grip, engine (out of 300), nitro (twice), turbo and scanner. Each bar is a block drawn with PLOT 117's parallelograms: two slanted faces in two colours changing at 80 and 140 (1 and 2 for turbo and scanner), lines in colour 9 down the middle and along the top, and a diamond top face (colour 0, 3, 7 or 12) over a patch of colour 6. The first three have PROCf's half their height and "%" over them. In the original Return (Menu) buys, Space (Select) sells and Shift (Adjust) buys as many steps of grip, engine or nitro as the money and the cap allow (FNE, line 5160: nitro by single units at 10); so does the port. Masonic Help is shown only when qualified outside the final with a grid place to gain, Sabotage only when qualified outside the final and not yet bought (lines 4930-4940). Gear Ratios (PROCTa, line 5360) has Change 2nd to 5th Gear (`gears1`, PROCb's `tc%` printing the gear), the four 50cr searches (High Top Speed, Acceleration, Mid Range Power, Top Range Power: PROCVa), Nitro (Full) or (1/3) (`jf%`) and Return to Garage, which goes back to the screen it came from (`from`: the garage, or the port's main menu button). Return moves a gear up 4, Select down and Adjust not at all (line 5400: `p%` << 2); the searches take any button. Under them are FNq's axes and its two runs of ki% from a standing start, full nitro in colour 2 and a boost each fourth step in 5, PROCUa's markers for the change speeds on the left and in the top panel, and the money (PROCa's "£ n" in colour 5). FNq (line 7730) draws its axes with SRText's glyphs (`Code.SRText`, VDU 23 definitions loaded by `load_text`): "MPH" and "TIME" (215-218), PROCf's narrow digits (167 + n, 164 for 0, 132 the point, 189 "%", line 12900), each run a line every 12 steps labelled "NITRO" (128-130, "1/3" 131 before the second) and lines in colour 8 from where the full nitro run reaches 60 and 120 mph (`N%!36`, `N%!40`) to the right. Configure Game (PROCza, lines 15310-15700) is a grid of small buttons whose sprites show each setting (`0` or `1` from STR$, `s`, `g`, `!` or `!!`) with PROCa's labels beside them in 15 when on and 0, unseen on the panel, when off; along the top are Volume, Alter Track Series, Load and Save Configuration (PROCV and PROCZ: `Code.Config`, see `docs/formats.md`) and Main Menu. Return steps Volume, detail, tune and series one way, Select the other and Adjust not at all; the toggles take any button. Speaker (`pp%`, line 15560) toggles and is saved, but does nothing: the original's `*SPEAKER ON` or `OFF` (line 16150) has no counterpart. Save Status (`Ub%`, line 15520) toggles and is saved in Config's byte 0, but does nothing more: the original saves the drivers and Config on quitting when it is on (line 1580), and the port saves them as they change. Increase Lives hides at 99 and Decrease Lives at 1. The other screens are still text menus.

The Options screen's Track series (`d%`, runimage line 15430) picks Tracks-S1 or Tracks-S2. Each driver has a season in each series (`a%(player, 30 + series)` to `70 + series`: league, track, grid place, qualified and best lap); the port keeps the chosen series' in the driver's fields and the other's beside them, and swaps them when the series changes. The series goes into a video's header (`!ed%`, `&7BD10`), and loading a video loads its series' track, so the original's own Recorder videos, among them the series 2 `First`, play to their recorded length.

Its Detail (`na%`, line 15640) and Car detail (`oa%`, line 15660) set two words before each race. PROCL (line 16120) puts 31, 30, 2 or 1 (V.High, High, Medium, Low) in `!Ba%` (`&230DC`): the scene code takes a model's radius less the radius shifted right by it before the culling test, and at 31 halves the models' distance. PROCq puts (1 - `oa%`) * 10 in `!rk%` (`&6E9F4`), which the race start adds to each car's model, so Amiga picks models 10 to 12. The track's load leaves `&230DC` as the Code file has it (`&256873`), so the port writes both in `start`; the defaults are the original's auto configuration on an ARM3 (PROCub, line 15970), V.High and High.

Before a race FNk (line 13140, called at line 4430) shows the entrants from a camera over the grid. PROCq sets the race up with `!Qk%` (`&6FC5C`) = 1, so `od%` stops once the cars are on the grid, and with `!rk%` = 0. The camera is the seventh car (`Qf%!24`); `+&38` is its angle round the car looked at (130 × 16 to start, a word table's offset, so a multiple of 4), `+&3C` its distance (120), `+&64` and `+&68` the point looked at and `+&F0` its height (3, as for every car). `pn%` (`&6EEC8`, `race_view`) sets `+&18` = 2, updates the six cars without moving them and then the camera, and draws the scene with `&5B120`; with `+&18` = 2 the dashboard is skipped, and the radar flag, left over from the car code in R3, is not 1. Previous and Next fly to the neighbouring car along FNk's path of 24 frames (`Ac%`, played by `vn%` at `&6EE54`): a straight line on the ground, the camera turning 240 units a frame, coming in to ((700 − M) >> 3) << 2 and rising to 13 − |…| at the middle. The text gives the entrant's name (`FNe` 6: the driver, or `FNR` for the computer's), the position and the rating (`FNS`: engine, grip, nitro and turbo × 100 from the car tables, (5 − place) × 20 and the track's number × 13.888888, at most 1000) with its word (`FNfa`, line 14390). Its buttons (lines 13350-13370) are Previous and Next Driver, Information, Advice for Racers, Performance and Play, the chosen one's label in the panel above them; the pointer chooses one, the arrows moving it as on the menus, and Return presses it, and I, A and P still open the pages. Previous hides at the first car and Next at the last. Play runs PROCq again and the race; Escape returns to the menu. The original's screen base is left by an earlier race; the port sets `&5ACBC` as `race_setup` does.

The Options screen's Volume (`cb%`, PROCB at line 1820) runs 0 to 4 and wraps; it sets `*VOLUME` to 1 for Sound Off, else 95 + `cb%` × 8, and the port takes 2 × (127 − v) log steps off the mix, so each level below Full halves the output. Sound FX (`la%`) works through FNZ (line 10600) at the start of a race: the menus play with `VOICES 4`, and the race keeps 4 voices unless there is driving music and Sound FX, which gives 8. With driving music the car sounds are on channels 5 to 8, so without Sound FX they go unheard; with neither, FNZ sets `*VOLUME 1`. `!Mk%` (`&6FC40`, `cb%` ≠ 0) only lets the race code call `Sound_Enable` 2. The menu sounds (PROCx, line 15120) play on channel 1 only with no menu music and Sound FX on: "Start" (amplitude −13, pitch 16640) for each choice FNm takes (line 1120) and "Finished" (−15, 5376) when the main menu first shows (`tb%`, line 820). PROCa's "Start" clicks follow a typed title once it is drawn (one letter in 2, with a vsync's wait one in 8); the port draws the text whole. FNk(TRUE)'s "Zoom" plays at 3328, the pitch for a fast machine (FNH's `qb%` = 3).

View Track (PROCLa, line 10670) on the practice menu loads the track (FNi) and draws a plan of it with `gl%` (`&25B74`, Code vector 56, `world_map`) in a window of 257 × 160 set by `&C480` at row 78, byte 16, on colour 14. `gl%` takes R1 = the zoom `Vk%` (a right shift, 7 to 11, shown as `Vk%` − 6, 8 to start) and R2, R3 = the offsets `Tk%` and `Uk%`. For each track object it moves the model's points by the object's position and the model's offset at +&28 and +&2C, less the offsets. Each becomes x = NOT(x >> zoom) + (z >> zoom) / 8 and y = (y >> zoom) + (z >> zoom) / 8, at `&4AFF8`. The faces whose fourth word is above &1000 are filled through `&25FDC` with up to 8 points, indices 1 to &E6 from two words, a 0 or a larger one ending the list. A second index of &FF marks a point, drawn as a small triangle only when R6 (`G%`) is 1. R5 (`F%`, 0 here) would plot each object's origin with `&C5EC`. The arrows move the plan by 2048 + 1024 × (`Vk%` − 6) within the extent from the track's header words at `&56C40`, `&56C44` and `&59438` to `&59444`. After each key `jl%`, `kl%` and `ll%` move the animated parts one frame. The two numbers are |`Tk%`| and |`Uk%`| / 81731. Behind it FNk(FALSE) (line 10680) draws one frame of the track view from car 0, with no zoom and no sounds, and PROCfb's colours; the panels and the row of seven buttons (PROCe(40, 0), line 10720: FNm(8)'s items) go over it. The arrows, + and − also move and zoom the plan.

Track information (PROCMa(TRUE), line 3120) shows its text over FNk(TRUE)'s view of the track (lines 13170 to 13260): PROCq's grid is set up with `!Qk%` = 1, car 0 becomes the camera, turned to 180 × 16, and it zooms in over 17 frames, `w%!240` from 3 + 16 × 16 down to 3 and `w%!60` from 200 + 256 down to 200, with the "Zoom" sound before and "Finished" after (PROCx's rules). PROCa outlines the text in colour 9, which the port does round every text pixel. PROCa types its titles a letter at a time (line 14130), with a "Start" click one time in 2 and a vsync's wait one time in 8. The port types every glyph of the screen in the order front_draw puts them, a letter each 7 ms, and a key shows the rest at once. Fast Menu on the Options screen (`ma%`, line 15570, off to start) leaves the zoom at its last frame, with no sounds; the original also skips PROCia's palette fades and PROCa's letter-by-letter titles with it, and so does the port. PROCT (line 5960) gives the results the same view (PROCXa, line 6630) when it has no picture for them: practice, Killer or Pictures off. PROCGa (line 15090) calls PROCgb (line 12500) when a win leaves the driver in league 5, the final. After the zoom the driver's name shows over the view and a Messages entry scrolls up over it, one row each 3 vsyncs: entry 5 (the final reached, 512 rows, with the Finale and $10,000 credited) and then the results; or after 3 s entry 7 (the final won, 656 rows) or 6 (second or third, 696 rows), a key, and for the winner the Finale and Pic8. Show Keys (PROCua, line 1890) is a row of the Controls screen: FNk(TRUE)'s zoom of the track loaded, then Messages entry 1 (one player) or 2 (two) scrolls up over it one row a vsync for 42 × 8 rows (`CALL Zb%`), and then PROCh. The text gives the original's keys, not the port's bindings. A renamed track file brings on PROCab's notice (line 16750) the same way as line 7330's, with `*Rename` in colour 12: FNi (line 7180) checks the track file's own series, league and track (bytes 16 to 18 of its trailer, `?Wa%`, `?Xa%` and `?Ya%`) and FNj(FALSE) (line 6980) the Rec file's (`!ed%`, `!fd%` and `!gd%`), and `load_race` gives -2 for either.

The entrant browser's Information button (PROCib, line 13840) shows a table of the six entrants in a panel under the view: place (FNr's glyphs), rating (FNS), engine / 3, tyres / 2 and nitro (FNe 1 to 3) in PROCf's digits and the name, each from the driver or from PROCq's car tables (`game_stats`), with the column titles above joined to their columns by lines. The best engine and tyres are drawn in colour 2, as is the nitro of a car with a turbo boost. The player's car is marked in the view with the sprite PERSPEX1 or PERSPEX2 (the driver's number, FNe 7) at its grid slot's place in `l%()` (line 14410). The port opens it with I, and the Advice button (line 13460, PROCMa(FALSE): the track's advice and information) with A. Advice draws into bank 2 without a copy of its own, so it lies over what line 13370's `A%=3 B%=2` (&74B3C: B% = 1 copies bank 2 to bank 1, 2 the other way) copied there: the view with the browser's panel and buttons, all framed in 9, before the entrant's text, the chosen button's frame and its label. Performance (PROCjb, line 14030) with P moves the browser's screen up (RECTANGLE 0,302,1280,512 TO 0,512) and draws FNq's graph (origin 164, 68) of the entrant's gears (FNe 8 to 11, the tables at `&6FBB4` / 628.7) in a panel below, with the engine, wheels, nitro, boost and rating icons and PROCf's engine / 3 % (15), tyres / 2 % (8), nitro (5), turbo boost (12) and rating (5) beside them. The browser opens with Information (line 13280). PROCib saves the camera (PROChb), wipes the screen away (`Vb%` `A%`=1, line 13880), points the camera from angle 0 and distance 120 at z = 0 and x = −256000 × 15 when the trailer's byte at +15 (`?Va%`, `&5A85B`) is 0, 256000 × 15 when it is 2 and 0 otherwise, and wipes that view back (`Vb%` `A%`=2) under the table. Leaving the table wipes it away, puts the camera back (PROCkb) and wipes the car's view back (line 14020).

The main menu's Statistics is PROCla: the Race Series Table, nine rows of the 17 tracks (`i%()`, line 14440), one for each series, coloured by league and brighter for the series driven, each box shadowed in 9. The tracks reached are marked in 9, the one reached carries QPOINT (RPOINT once qualified) and the grid place shows at 1080 in FNr(n, TRUE)'s words; BSPR marks bought sabotage. The port keeps only series 1 and 2, so rows 3 to 9 show league 1, track 1. The driver statistics follow. PROCS adds to them after every session: the driving time (`[&75058]`), the distance (`!Lf%` = `&708B8` for player 1, `!Mf%` = `&708BC` for player 2; distance units times 130 / 81731 is miles per frame-hour, so a frame count of 36000 is an hour at 10 Hz), the highest average speed and a crash if the player's car was wrecked. Killer counts the games played and won (line 3580). The original's table has rows for nine series; the port draws the two that exist.

## Instant Replay

After any session the front end offers its replay (PROCQ(FALSE), `game_replay`). While `kb%` holds the recording, the main menu shows Save Recording and Instant Replay (lines 670-680), practice and Killer show Instant Replay (lines 3050 and 3330) and the results screen takes R. A replay from practice or Killer returns to that menu. PROCq runs with `_%` = −1, which keeps the players, and state 3. It clears the scanners and sets `!Ck%` (`[&75040]`) = 0, so no input player drives. Every car that took part (the `dh%` bytes at `&7BCCC`) follows its recording, so the players' cars replay the bits they recorded.

During a live race the input driver's tail (`&7557C`) records each player's bits into the player's stream slot (`[&75068]`, `[&7506C]`). The buffer for slot s is the `&1000` bytes from `[&75090]` + s·`&1000`, with `[&750C0 + s·4]` the current step. A step is a (bits, frames) byte pair and `&FF &FF` follows the last one. Each frame raises the current step's count to `now − [&750A8 + s·4] + 1`. A change of bits, or a count reaching 255, starts a new step (`&75674`). A full buffer notes its slot in `[&7505C]`. When the race ends (`&70AC4`) a live race stores its last frame in `[&7BDF0]`.

The replay plays the same streams through `&753F0`. Keys 1 to 7 pick the camera (`&70938`: a car that took part, or 7 for the split view in a two-player replay). Space pauses. While paused, left Alt rewinds to the start (`&71340`: `race_setup(0)`, paused, one frame), right Alt steps 3 frames and Shift with right Alt steps 20. The HUD (`&70234`–`&702DC`) shows the camera or step as a big-font glyph at `[&6FC61]` and "R" while the state is below 10. At the end of the recording, states 3 and 4 draw message 4 of the Messages file ("END OF RECORDING") with the small-font message routine `&717D8`. The original draws it once into bank 0; the port draws it each frame. The in-race action replay (`!tk%`, `&70070`–`&70200`) is dead code, as BASIC always sets `!tk%` = 0.

`tests/test_replay.c` (run by `make difftest`, as it needs the game files) races with scripted controls, then checks that the replay and the rewound replay match the live cars word for word on each frame.

Practice is of a league and track chosen on the practice menu (PROCna, PROCKa and PROCJa, lines 2970 and 3620: `O%` and `` `a% ``): any track 1 to 4 of a league from 1 to the driver's, at most 4, and in a two-player session the lower of the two drivers' leagues. The choice lasts the session; when the driver's league is below it the practice menu goes back to that league's track 1. Its Track information (PROCMa, line 10860) loads the chosen track and its Rec file and shows the track's trailer (`Ia%` = `&5A84C`): the name at +24, five lines of advice of 48 bytes at +96 (with `#nn` colour codes), the type at +4 (a name of 16 bytes at `Yp%` = `&6E05C`: Country, Arctic, Desert, Lunar), the laps at +13 and the rating at +14 (Novice to Stunt Racer), with the prizes at `&5A7BC`. From the Rec file come the slowest qualifying lap (`de%`, `&7BCD8`), the mean race time (`ge%`, `&7BCF0`) and FNG's mean race distance (`fe%`, `&7BE1C`, in 1/100 mile), so the track length is that over the laps and the mean speed that over the mean time; FNf cuts both to two decimals. The screen is three of PROCd's panels (lines 10900-10950), each line padded by FNd: the name in style 3 at 640, 900, the advice in style 1 at 640, 660 and the information in style 4 at 640, 276, with `\x89` arrows and the awards' SRText place glyphs (`\xA8\x8D` to `\xAA\x8F`) before their `£` amounts. PROCd's colour code (`Wi%`) lasts from one line into the next. The practice menu's Demonstration (PROCNa, `game_demo`) plays the chosen track's recording file, `Tracks-S1.Rec<league><track>`, which `load_race` already loads to `&75CCC`. The file is a whole video: six `&1000`-byte streams, then the header at `&7BCCC` (the `dh%` bytes, the track, the car tables PROCIa copies to `&6FB54`, the players `!hd%`, `!jd%` and `!kd%`, the length `[&7BDF0]` and the recorder's name). PROCq runs with the header's players and state 3, `!Ik%` (`&715D4`) = 5, `!Fd%` (`&6ED0C`) = 1 so no car counts as a player's, a random camera and the drivers named "Demo Driver 1" to 6. Every track's demonstration runs to its recorded length without a wreck.

The gears screen (PROCTa, line 5360) tests the gears with `ki%` (`&5DE00`, `game_gear_test`): FNq (line 7730) fills the block `N%` (`&5DDB0`) with the engine power (engine * 65536 / 100), the nitro (full, or a boost each fourth step for the screen's "1/3") and the change speeds (gear * 628.7), and the routine runs 397 steps from a standing start, writing the speed curve to `&60098` and the step that reaches each of four speeds. The top speed is 130 * `!N%` / 81731 mph. Its four 50cr buttons (PROCVa, line 5450, `game_optimise`) search at random: each try moves each gear by RND(40 + `uf%`) - 20 above a lowest first gear `tf%` (35, 10, 20 and 30 for top speed, acceleration, mid range and top range), each 20 above the last and at most 220, starts again from random gears after five failures, and keeps gears that beat the best so far with fewer than three flat spots (FNN). The original searches for 7.5 s; the port makes 600 tries at once, about an A5000's worth (a try is two `ki%` runs and a redraw of the graph).

Videos (PROCma and PROCQ(TRUE)) save and load that same block, `&75CCC` to `&7BE34` (`ih%` to `uh%`), so the port's files are the original's Recorder files. The results screen's S saves the last session as `Recorder.<name>` in the preference directory; the main menu's Play Recording plays one. FNy's panels (lines 9170-9460) go over the screen the file was chosen from. To save, a panel of style 4 at 640, 256 lists the files four a row under "#12n Videos On Disc" (or "No Files On Disc"), and the top panel holds PROCFa's "Save >" (line 9470) for the name. To load, a panel of 800 by 320 at 640, 512 shows five of them, "Load >" by the chosen one in the middle in 15 and the others in 8; up and down move it and Return loads it ("No Files Available" abandons). The files are the player's own and the game's `Recorder` directory (`<name>,ffd`); a name is matched in any case, the player's own first. Leaving a race (`&709C4`) copies the cars' settings (`&6FB54`–`&6FC10`) to the header so a saved video keeps them. Loading reads the header's series, league and track, loads the track (which loads the track's own recording first), puts the video back over it and runs PROCIa (`load_cars`). PROCq then runs with state 4 and PROCA(-1) names the players from `$qd%` (`&7BDF4`) and `$rd%` (`&7BE04`) and the computer cars from the league. For state 4 the race start returns after the first frame (`&6FE28`) so BASIC can show the video's details; `ud%` (`&6FE30`, `race_resume`) carries on. The details panel (line 2920) shows over that frame for five seconds or until a key: the type (FNK: the name at `ap%` = `&715D8` + 16 × `!pd%`), the file's date, the players, the series and the length. `tests/test_replay.c` also saves its race as a video, loads it back and checks it against the live race.

After 30 seconds in any of FNm's menus (`TIME > 3000`, line 990), the entrant browser's rating screen (FNm(7), line 13390) among them, PROCja picks one of three attract modes at random. PROCmb, on the main menu only (`qo%` = 1): if a session was recorded (`kb%`) and its recording is at least 300 frames long, its replay runs with state 11 (`!Lk%`), the view on player 1 unless two players shared the screen. Every 32 frames the next camera (0, 2, 3 in the car record's `+&18`) goes to player 1, or in a two-player replay alternately to player 2. At the end of the recording it starts again. A key, or 2000 frames, ends it. PROCnb scrolls the first entry of the Messages file (the World Federation title and the STUNT RACER 2000 logo, drawn in the small font's block glyphs) up over the menu one row each 1/50 s for 480 rows, with `&717D8` given a scroll (`C%`) and the other screen bank as background (`D%` = 40960), keeping glyphs out of the top 8 rows; a key or a move of the mouse ends it. This idle-scroll entry has identical glyph codes in the 1994 RPC and 1998 builds; the 1994 code-point shift applies only to entries 4–7. PROClb copies the screen to the other bank (`h%`, `&749F8`, with `A%`=3), wipes it away with `Vb%` (`&7460C`, `A%`=1), turns the other bank upside down (`h%` `A%`=7) and brings that back (`Vb%` `A%`=2), then does the same again to finish the right way up. Each `Vb%` is 32 steps, one each vsync, drawn by `&746E4` from the table at `&74550`: a step fills the top n rows and the n rows from row f with colour 9, then copies the source rows whose bit is set in its 256-bit mask to the rows from d down, so the picture squeezes to its middle two rows. Keys wait for it. The Options screen's "Do not press" (PROCtb, line 15710) changes to "Do not press again" (`fb%` = 1, line 15340); pressed again it runs PROClb's wipes five times and changes back. As in the original, when the choice is PROCmb and there is no recording, nothing happens until the next 30 seconds.

## Music

`src/music.c` translates ExSound's player: the 100 Hz sequencer (`&13D8`),
the event decoder (`&161C`), the note start (`&72C`), re-pitch (`&800`) and
rest (`&988`) and the `ExtensionMod` fill (`&558`), which writes VIDC log
samples. `sound.c` converts those to linear and mixes them on channels 1–4
and runs the sequencer every 10 ms of output. `difftest.py GAMEDIR music`
runs the module in Unicorn (the NV words and the TEQP mode switches patched
to no-ops, the log scale table at full volume the identity) and compares
every buffer of each tune with the C.

The front end's Music screen holds runimage's `M%` (menu music, on), `W%`
(driving music, off) and `ib%` (the tune). The glue in `runimage.c` follows
`PROCJ`, `FNZ` and `PROCp`: the tune starts from the top in the menus, stops
or carries on into a race and restarts after it. With driving music the car
sounds move to channels 5–8: `[&70D8C]` and `[&5ACDC]` become 4 (line
10510).

## Intro

`Intro.Intro` is BASIC around an assembler routine, `fuzzy%`, that fills
the second MODE 8 screen bank with static from a two-word generator (`EOR
R0,R0,R1,ROR R1`, `ADD R1,R1,R0`). With `!merge%` set it ORs the static
onto the picture in the first bank (`Intro/PromoPic`), adding `R1` when bit
2 is set, sliding the source by `R1 >> 31` bytes (an unaligned `LDR`, which
the ARM2 rotates) and inverting it with bit 3. The BASIC runs 1.5 s of
static, then 2.5 s with a random `merge` and the display start jumping (OS_Word
22), the `Fuzz` voice's volume flickering (with `VOICES 1`, so the one
channel has all of VIDC's output: the port's mix divides by the channels
configured, `snd_voices`), then shows the clean bank and
starts `Intro/Start` on ExSound. `src/intro.c` translates `fuzzy%`;
`difftest.py GAMEDIR fuzz` assembles it by hand and runs it in Unicorn
with the rotated loads done in a hook.

## OS calls used

| SWI                                   | Where                      | Use                                  |
| ------------------------------------- | -------------------------- | ------------------------------------ |
| OS_Byte &B0                           | race loop                  | Vsync countdown frame limiter.       |
| OS_Byte &70/&71                       | EventV handler, race setup | Screen bank swap (double buffering). |
| OS_Byte &13                           | setup, pauses              | Wait for vsync.                      |
| OS_Byte &81                           | `Car_code`, `Control`      | Keyboard scan (negative INKEY).      |
| OS_Byte &15                           | setup                      | Flush buffers.                       |
| OS_Word &0B/&0C                       | EventV handler             | Read and write palette (fades).      |
| OS_ReadVduVariables &94/&95           | `Control`                  | Screen start and display start.      |
| OS_Claim/Release EventV               | race loop                  | Flip on vsync.                       |
| Sound_Control, Sound_AttachNamedVoice | `Car_code`, `Control`      | Sound effects.                       |

## Ghidra

`orig/re/ghidra` holds the project (`SR2000`) for `orig/re/game.bin` (dump `&8000`–`&7C254`). The code is hand-written assembler with few `BL` calls. Control flow mostly goes through `LDR PC, [PC, #n]` and `MOV PC, Rn` with literal pools, so automatic function discovery finds little and the decompiled output (`orig/re/decomp.c`) is of limited use. `tools/armdis.py` on `game.bin` resolves the literal-pool values inline and is the main reading tool.

Rerun:

```
export JAVA_HOME=/opt/homebrew/opt/openjdk@25/libexec/openjdk.jdk/Contents/Home
G=$(ls -d /opt/homebrew/Cellar/ghidra/*/libexec)
$G/support/analyzeHeadless orig/re/ghidra SR2000 -overwrite -import orig/re/game.bin \
  -loader BinaryLoader -loader-baseAddr 0x8000 -processor ARM:LE:32:v4 -scriptPath tools/ghidra \
  -preScript SeedFunctions.java $PWD/orig/re/seeds.txt -postScript ExportAll.java $PWD/orig/re
```
