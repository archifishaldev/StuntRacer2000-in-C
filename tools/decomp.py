#!/usr/bin/env python3
"""Unpack Stunt Racer 2000 ,154 files (algorithm from the DeComp module, RMA dump).

Format: u32 LE unpacked length, then an LSB-first bit stream:
  flag 0: literal, 8 bits
  flag 1: offset 9 bits; length 8 bits if offset >= 256 else 9 bits;
          copy from out_pos - 512 + offset (bytes before output start read as 0).
Usage: decomp.py IN OUT
"""
import sys


def unpack(data):
    size = int.from_bytes(data[:4], "little")
    out = bytearray()
    pos = 32  # bit position, after the header
    end = len(data) * 8

    def bits(n):
        nonlocal pos
        v = 0
        for i in range(n):
            if pos >= end:
                raise EOFError
            v |= ((data[pos >> 3] >> (pos & 7)) & 1) << i
            pos += 1
        return v

    try:
        while len(out) < size:
            if bits(1) == 0:
                out.append(bits(8))
                continue
            off = bits(9)
            n = bits(8) if off >= 256 else bits(9)
            src = len(out) - 512 + off
            for i in range(n):
                out.append(out[src + i] if src + i >= 0 else 0)
    except EOFError:
        pass
    return bytes(out[:size]), size


if __name__ == "__main__":
    raw = open(sys.argv[1], "rb").read()
    out, size = unpack(raw)
    open(sys.argv[2], "wb").write(out)
    print(f"{sys.argv[1]}: {len(raw)} -> {len(out)} (header says {size})")
