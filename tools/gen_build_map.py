#!/usr/bin/env python3
"""Generate src/build_map.inc from the original 1994 and 1998 game assets."""

from difflib import SequenceMatcher
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
from decomp import unpack


ROOT = Path(__file__).resolve().parent.parent
MODULES = (
    ("Control", 0x6DE54),
    ("Code", 0x23028),
    ("Car_code", 0x5AC9C),
    ("Poly_Code", 0x8F00),
)
OVERRIDES = (
    (0x08F20, 0x08F20, 0x100),  # special big-font glyph bitmap
    (0x092E0, 0x092E0, 0x100),  # special big-font glyph bitmap
    (0x096A0, 0x096A0, 0x100),  # special big-font glyph bitmap
    (0x09920, 0x09920, 0x100),  # special big-font glyph bitmap
    (0x09B00, 0x09B00, 0x100),  # glyph 208 uses the same physical bitmap address
    (0x09CE0, 0x09CE0, 0x380),  # four special glyphs with shared bitmap ranges
    (0x5444C, 0x5444C, 0x6550),  # Track file overlays the end of Code
    (0x6ECF0, 0x6ECF4, 0x18),  # six-entry R_CARS pointer table
    (0x710E4, 0x7113C, 4),    # animation-speed flag
    (0x701A8, 0x701D8, 0x18),  # player/race settings immediately before code
    (0x73AB4, 0x73B0C, 0x800),  # 256 big-font glyph pointers and advances
)


def module_bytes(build, name):
    path = next((ROOT / "orig" / f"SR2000-{build}" / "Code").glob(name + ",*"))
    return unpack(path.read_bytes())[0]


def main():
    entries = []
    for name, base in MODULES:
        old = module_bytes("1994", name)
        new = module_bytes("1998", name)
        old_words = [old[i:i + 4] for i in range(0, len(old) - 3, 4)]
        new_words = [new[i:i + 4] for i in range(0, len(new) - 3, 4)]
        matcher = SequenceMatcher(None, new_words, old_words, autojunk=True)
        blocks = [block for block in matcher.get_matching_blocks() if block[2] >= 2]
        for new_at, old_at, words in blocks:
            entries.append((base + new_at * 4, base + old_at * 4, words * 4))

        for current, following in zip(blocks, blocks[1:]):
            new_at, old_at, words = current
            next_new, next_old, _ = following
            logical_end = base + (new_at + words) * 4
            physical_end = base + (old_at + words) * 4
            next_logical = base + next_new * 4
            next_physical = base + next_old * 4
            if logical_end < next_logical and physical_end - logical_end == next_physical - next_logical:
                entries.append((logical_end, physical_end, next_logical - logical_end))

    mapped = []
    for logical, physical, size in entries:
        pieces = [(logical, physical, logical + size)]
        for override, override_physical, override_size in OVERRIDES:
            logical_limit = override + override_size
            physical_limit = override_physical + override_size
            split = []
            for start, target, stop in pieces:
                cuts = []
                if start < logical_limit and stop > override:
                    cuts.append((max(start, override), min(stop, logical_limit)))
                target_stop = target + stop - start
                if target < physical_limit and target_stop > override_physical:
                    cuts.append((start + max(0, override_physical - target),
                                 start + min(stop - start, physical_limit - target)))
                cuts.sort()
                cursor = start
                for cut_start, cut_end in cuts:
                    if cut_start > cursor:
                        split.append((cursor, target + cursor - start, cut_start))
                    cursor = max(cursor, cut_end)
                if cursor < stop:
                    split.append((cursor, target + cursor - start, stop))
            pieces = split
        mapped.extend((start, target, stop - start) for start, target, stop in pieces)

    mapped.extend(OVERRIDES)
    mapped.sort()
    lines = [
        "/* Generated from the 1994 and 1998 Code modules by tools/gen_build_map.py. */",
        "static const struct build_map_entry build_map[] = {",
    ]
    lines.extend(
        f"  {{ 0x{logical:05X}u, 0x{physical:05X}u, 0x{size:X}u }},"
        for logical, physical, size in mapped
    )
    lines.extend(("};", ""))
    output = ROOT / "src" / "build_map.inc"
    output.write_text("\n".join(lines), encoding="ascii", newline="\n")
    print(f"wrote {len(mapped)} mapping spans to {output}")


if __name__ == "__main__":
    main()
