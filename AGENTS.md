# AGENTS.md

This file provides guidance to coding agents (Claude Code, Codex, etc.) when working with code in this repository.

## Overview

Engine reimplementation of the Acorn Archimedes game Stunt Racer 2000 in C99, with a one-file SDL3 host (`src/sdl.c`) that runs the game through the callbacks in `src/sr2000.h`. The repository ships no original assets: game data is loaded at runtime from the user's copy of the game in `orig/` (gitignored). Notes on the file formats and the original code are in `docs/formats.md` and `docs/code.md`. The BASIC front end (`orig/re/runimage.bas`) was crunched before release, so its procedure, function and variable names (`PROCja`, `FNk`, `zg%`) are meaningless generated ones; the original names are lost.

## Build and test

- `cmake -B build && cmake --build build` builds `build/sr2000`; `ctest --test-dir build` runs the unit tests.
- `cmake --build build --target difftest` compares the C against the original code (needs `orig/` and the `.venv`).

## Code style

The style follows DPTLib (`../DPTLib`).

- C99, `-Wall -Wextra -pedantic`. Allman brace style, 2-space indentation, tabs converted to spaces (see `.astylerc`/`.editorconfig` — astyle is the formatter of record, but the user runs it; never run astyle yourself — hand-format edits).
- Declare variables at the top of each scope (pre-C99 style, even though the standard is C99), ordered by first use.
- File header comment format: `/* filename.c -- one-line description */`.
- Section breaks within files use `/* ----- ... ----- */` rule comments.
- Translated routines keep the original fixed-point arithmetic and carry a comment with the original ARM address.
- Edit `.c`/`.h` files with the Edit tool, never `sed -i` line-range splices — they corrupt the Allman/2-space layout and can't be verified without re-reading.
- After editing any `.c`/`.h` function prototype or definition, run `python3 ../DPTLib/tools/fmt/wrap_protos.py <file>`.
- Before committing any `.c`/`.h` changes, run `python3 ../DPTLib/tools/fmt/realign_decls.py <file>` (declaration-block alignment) and `python3 ../DPTLib/tools/fmt/balance_braces.py <file>` (if one branch of an `if`/`else` chain is braced, brace them all) alongside `wrap_protos.py` on the same files.

## Commit messages

Use [Conventional Commits](https://www.conventionalcommits.org/): `<type>[optional scope]: <description>`, e.g. `fix(car): clamp the steering angle`. Common types: `feat`, `fix`, `docs`, `refactor`, `test`, `chore`, `ci`, `build`. Add a `!` before the colon (or a `BREAKING CHANGE:` footer) for breaking changes.

When the user says "commit": stage the relevant files and `git commit` with the message passed via repeated `-m` flags (subject, then body). Do **not** write a `COMMIT_MSG` / `COMMIT_MSG_TMP` file. Never `git push` unless explicitly asked — pushing prompts for an SSH key passphrase and will hang.
