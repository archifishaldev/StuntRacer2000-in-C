#!/usr/bin/env python3
"""Run a RISC OS absolute (,ff8/,ffc utility) under Unicorn until the first SWI.

Peels self-decrypting loader layers without a full emulator.
Usage: runarm.py FILE LOAD_HEX OUT [MAX_INSNS]
Writes OUT (memory from LOAD to LOAD+len) and prints SWI number and registers.
"""
import sys
from unicorn import Uc, UC_ARCH_ARM, UC_MODE_ARM, UC_HOOK_INTR, UcError
from unicorn.arm_const import (UC_ARM_REG_R0, UC_ARM_REG_R13, UC_ARM_REG_R14,
                               UC_ARM_REG_PC)

REGS = [UC_ARM_REG_R0 + i for i in range(13)] + [UC_ARM_REG_R13, UC_ARM_REG_R14, UC_ARM_REG_PC]


def main():
    path, load, out = sys.argv[1], int(sys.argv[2], 16), sys.argv[3]
    limit = int(sys.argv[4]) if len(sys.argv) > 4 else 50_000_000
    data = open(path, "rb").read()
    uc = Uc(UC_ARCH_ARM, UC_MODE_ARM)
    uc.mem_map(0, 0x400000)
    uc.mem_write(load, data)
    uc.reg_write(UC_ARM_REG_R13, 0x3F0000)
    uc.reg_write(UC_ARM_REG_R14, 0x3FFFFC)
    hit = {}

    def on_intr(uc, intno, user):
        pc = uc.reg_read(UC_ARM_REG_PC)
        insn = int.from_bytes(uc.mem_read(pc - 4, 4), "little")
        hit["swi"] = (pc - 4, insn & 0xFFFFFF)
        uc.emu_stop()

    uc.hook_add(UC_HOOK_INTR, on_intr)
    try:
        uc.emu_start(load, 0x3FFFFC, count=limit)
    except UcError as e:
        print("stopped:", e, "pc=%08X" % uc.reg_read(UC_ARM_REG_PC))
    if "swi" in hit:
        print("SWI &%06X at %08X" % (hit["swi"][1], hit["swi"][0]))
    print(" ".join("%08X" % uc.reg_read(r) for r in REGS))
    open(out, "wb").write(bytes(uc.mem_read(load, len(data))))


if __name__ == "__main__":
    main()
