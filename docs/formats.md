# Stunt Racer 2000 file formats

Paths are relative to `!SR2000`. A suffix `,xxx` is the RISC OS file type.

## Boot chain

`!Run` runs `!Run2`, a utility that probably sets `StuntRun` and handles the 2 MB RAM-disc question; this is unconfirmed. If `StuntRun` is TRUE, `!Run` then runs `!Run3`, which:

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

| File | Size | Notes |
|---|---|---|
| `Code/Code` | 228468 | Starts with a table of word offsets (`&24A18`, …). Data, not code. Not in dump 00 as a single block. |
| `Code/Poly_Code` | 106780 | Loaded at `&8F00` (dump 00 matches 106374/106780). Starts with an offset table. |
| `Code/Control` | 31992 (1998: 32312) | Strings include "Arctic", "Lunar", "Transport". |
| `Code/Car_code` | 25000 | ARM code. Starts with a branch table (`B` …). |
| `Code/DashBd1` | 31716 | Dashboard graphics, at `&61058` in dump 00. |
| `Code/DashBd2` | 13832 | Dashboard graphics, at `&68C44` in dump 00. |
| `Code/Messages` | 6637 | Text in a custom character encoding. Capitals appear shifted (`&EDERATION`). |
| `Code/Names` | 1632 | Driver names and HUD labels ("Walter WingNut", …). |
| `Tracks-S1/TrackNN` | 25936 each | 17 tracks (11–44, 51) plus 97 and 98. At `&5444C` in dump 00 (track 11). |
| `Tracks-S1/RecNN` | 24936 each | One per track. At `&75CCC` in dump 00. Probably AI or demo driving data. |
| `Pictures/PicN`, `Intro/Pic1` | 81920 | 320×256 at 8 bpp: MODE 13 screen images. |
| `Intro/PromoPic` | 40960 | 320×256 at 4 bpp (MODE 9?). |

## Screen

The pictures imply 320×256 with 256 colours (MODE 13). This still needs confirming from the VIDC state.

## Memory dumps

`orig/dumps/dump00_*`: taken from the 1998 build (see `docs/code.md`), in a race on track 11, with `SIGUSR1` sent to the Arculator patched by `tools/arculator-dump.patch`.

- `log`: logical `&0`–`&3FFFFF`
- `rma`: `&1800000`, 1 MB
- `phys`: `&2000000`, 2 MB
- `regs`: R0–R15

## `TrackNN` (25936 bytes, loaded at `&5444C`)

Offsets are from the start of the unpacked file. Units: 1 tile = `&800`? (unconfirmed). Coordinates are signed 32-bit.

| Offset | Content |
|---|---|
| `&0000` | Object list: `[&6400]` records of 5 words: X, Z, Y (0 so far), type (index into the model table at `&2B8CC`), 0. |
| `&27EC` | Grid A header: columns, rows, origin X, origin Z, count. Followed by one word per cell: `offset << 8 \| count`. |
| `&4FEC` | Grid B header, same layout (coarser grid). |
| `&618C` | Path: count, then count × (X, Y, Z). Used by `Car_code` at `&5DDA0`, probably for AI. |
| `&6374` | Three record times (`&1388`, `&125C`, `&10CC` for track 11). |
| `&6400` | Header: object count, …; then text: track name (`Scalextric City`) and the welcome messages, each `&0D` terminated in 32-byte slots. |

## Models (in `Code`, table of 256 pointers at `&2B8CC`)

Header of &30 bytes. Word 2 is the vertex count minus 1. Words `&28` and `&2C` are X and Z offsets. Vertices of 3 words follow at `+&30`, then faces. A face word packs up to four vertex indices as bytes (`&FF` ends the list); the next word, if above `&1000`, marks the end. Read by the front-end track map routine `gl%` at `&25B74`. Details still unconfirmed.
