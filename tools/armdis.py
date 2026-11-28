#!/usr/bin/env python3
"""Disassemble a raw ARM (26-bit, little-endian) binary.

Usage: armdis.py FILE [LOAD_ADDR_HEX] [START_OFF_HEX] [COUNT]
"""
import sys
import capstone


def main():
    path = sys.argv[1]
    base = int(sys.argv[2], 16) if len(sys.argv) > 2 else 0x8000
    start = int(sys.argv[3], 16) if len(sys.argv) > 3 else 0
    count = int(sys.argv[4]) if len(sys.argv) > 4 else 1 << 30
    data = open(path, "rb").read()
    md = capstone.Cs(capstone.CS_ARCH_ARM, capstone.CS_MODE_ARM)
    md.skipdata = True
    off = start
    n = 0
    while off < len(data) and n < count:
        word = data[off:off + 4]
        ins = next(md.disasm(word, base + off), None)
        text = f"{ins.mnemonic} {ins.op_str}" if ins else ".word"
        w = int.from_bytes(word.ljust(4, b"\0"), "little")
        asc = "".join(chr(b) if 32 <= b < 127 else "." for b in word)
        if ins and "[pc, #" in ins.op_str:
            lit = base + off + 8 + int(ins.op_str.split("#")[1].rstrip("]!"), 0)
            if 0 <= lit - base <= len(data) - 4:
                text += "  ; [%X]=%X" % (lit, int.from_bytes(data[lit - base:lit - base + 4], "little"))
        print(f"{base + off:08X}: {w:08X}  {asc}  {text}")
        off += 4
        n += 1


if __name__ == "__main__":
    main()
