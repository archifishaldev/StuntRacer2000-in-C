# Stunt Racer 2000

A reimplementation of the engine of _Stunt Racer 2000_ (Fourth Dimension, 1993), the Acorn Archimedes racing game, in portable C99. A small SDL3 host runs it on modern machines.

The race code is translated routine by routine from the original ARM code and keeps its fixed-point arithmetic, so races behave as they did on the Archimedes. The BASIC front end (the menus, garage, gear ratios, entrant browser, options, videos and the season) is rewritten in C to match the original's screens.

**No game data is included.** You need your own copy of the game. The port loads the original's files at runtime.

## The game files

The port supports the 1998 release and the 1994 RPC-compatible release. It detects the release from `Code/Control` when it starts. Copy the game's application directory somewhere on disc. The port needs the directory that holds `Code`, `Intro`, `Pictures` and `Tracks-S1` (and `Tracks-S2` for the second series). RISC OS file type suffixes such as `,ffd`, `,154` and `,ff9` on the file names are fine.

`python3 -I tools/fetch.py` downloads the 1998 release from the Archimedes software archive at arcarc.nl and unpacks it into `orig/SR2000-1998`, with the file type suffixes the tools expect. It needs `curl` and either `unzip` or 7-Zip (`7z`) on `PATH`.

The 1994 ADFS extractor needs [`riscos-conv`](https://pypi.org/project/riscos-conv/) installed in the same Python interpreter used to run `fetch.py`:

```sh
python3 -m pip install riscos-conv
python3 -I tools/fetch.py --1994
```

This downloads the 1994 RPC-compatible 1600K ADFS image and unpacks the `!SR2000` application directly into `orig/SR2000-1994`. It also adds `Tracks-S2` from the disc's `Extras1` directory. The extractor subprocess intentionally does not use `-I`, so it can see packages installed for that interpreter.

To check which release you have, run `cksum` on these files (the type suffix does not matter):

```sh
cd path/to/SR2000 && cksum Code/Code* Code/Car_code* Code/Control* Code/Icons*
```

| File            | 1998 release     | 1994 release     |
| --------------- | ---------------- | ---------------- |
| `Code/Code`     | 3456400331 84047 | 1802062583 83168 |
| `Code/Car_code` | 2901346357 16994 | 2222089404 17008 |
| `Code/Control`  | 4260441003 17841 | 94816181 17631   |
| `Code/Icons`    | 3194186117 32256 | 692129163 31868  |

These checksums distinguish the two supported asset sets.

## Building

You need a C99 compiler, CMake 3.20 or later and SDL3.

```sh
cmake -B build
cmake --build build
ctest --test-dir build
```

If SDL3 is installed in a non-standard location, pass the directory containing
`SDL3Config.cmake` when configuring. For example, with the SDL3 Windows
development package unpacked to `C:/checkouts/SDL3-3.4.20`:

```sh
cmake -B build -DSDL3_DIR="C:/checkouts/SDL3-3.4.20/cmake"
```

This builds the `sr2000` host and runs the unit tests. Multi-config generators
such as Visual Studio place the executable under `build/<Config>`.

## Running

```sh
./build/sr2000 path/to/SR2000
```

With Visual Studio, build and run it from Command Prompt using the selected
configuration directory (here, `Debug`):

```cmd
cmake --build build --config Debug
build\Debug\sr2000.exe "path\to\SR2000"
```

This starts with the intro, then the front end. Drivers, options and key bindings are kept in SDL's preference directory for `StuntRacer2000`.

To jump straight into a practice on one track of series 1:

```sh
./build/sr2000 path/to/SR2000 LEAGUE TRACK
```

The equivalent Windows command is:

```cmd
build\Debug\sr2000.exe "path\to\SR2000" LEAGUE TRACK
```

### Menus

| Key    | Action                                                                  |
| ------ | ----------------------------------------------------------------------- |
| Arrows | Move the pointer (so do ', /, Z and X)                                  |
| Return | Choose, stepping a setting up; buys in the garage (the original's Menu) |
| Space  | Choose, stepping a setting down; sells in the garage (Select)           |
| Shift  | Choose without stepping; buys as much as the money allows (Adjust)      |
| Escape | Back                                                                    |

A game controller's D-pad, south and east buttons work too (south as
Return). So does the mouse: the left, middle and right buttons are the
original's Select, Menu and Adjust, as Space, Return and Shift.

### Driving

|             | Player 1 | Player 2   |
| ----------- | -------- | ---------- |
| Steer left  | Z        | N          |
| Steer right | X        | M          |
| Accelerate  | '        | A          |
| Brake       | /        | Q          |
| Nitro       | Return   | Tab        |
| Turbo boost | Space    | Left Shift |

Each driver's control method button on the main menu steps through
Keyboard, Mouse and Joystick (a game controller), as in the original.
With the mouse, moving it left or right steers, the middle button
accelerates, the left brakes and the right burns nitro; the turbo boost
stays on its key. Adjust (Shift or the right button) on Mouse changes
its speed, 1 to 3. Only one driver may have the mouse. Adjust on
Keyboard or Joystick opens a screen to redefine the keys and the
controller's buttons.

## Layout

| Path     | Contents                                                                                                                                                                                                   |
| -------- | ---------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `src/`   | The engine: race, cars, world, polygons, models, HUD, sound and music, the season (`game.c`) and the front end (`front.c`, `runimage.c`). `sr2000.h` is the interface to a host and `sdl.c` the SDL3 host. |
| `tests/` | Unit tests and a replay test.                                                                                                                                                                              |
| `tools/` | Reverse-engineering tools: an ARM disassembler, a BBC BASIC detokeniser and the difference tester.                                                                                                         |
| `docs/`  | `formats.md` covers the game's file formats, `code.md` the original code and how the port maps onto it.                                                                                                    |

## Testing against the original

`cmake --build build --target difftest` runs translated routines side by side with the original ARM code under emulation and compares their results. This target is Unix-only: it uses a Unix Python path and the shared library built for `ctypes`. It needs the game files and a memory dump under `orig/`, and a Python virtual environment in `.venv` with `unicorn` and `capstone`. On Windows, run the unit tests with `ctest --test-dir build -C Debug` (or the configuration you built).

## Status

The game is playable: practice, qualifying, races, the two series, Killer, two players, videos and the garage. `docs/code.md` marks each deliberate simplification with `ponytail:`.
