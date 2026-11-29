#!/usr/bin/env python3
"""Call a routine in a RISC OS memory dump under Unicorn (reference runs for the C port).

26-bit code keeps PSR flags in the top 6 bits of the PC (`LDR PC, =&8006F54C`).
The low 32 MB are mapped once and aliased at every flag combination, so such
jumps land in the same memory. Runs in SVC32 mode so that `MOVS PC, LR` works.

Usage as a tool: armcall.py DUMP ADDR_HEX [R0 R1 ...]   (hex register values)
As a module:     m = Machine(dump); m.call(addr, r0, r1, ...); m.read(addr, n)
"""
import ctypes
import sys
from unicorn import Uc, UC_ARCH_ARM, UC_MODE_ARM, UC_HOOK_CODE, UC_HOOK_INTR, UC_PROT_ALL
from unicorn.arm_const import UC_ARM_REG_R0, UC_ARM_REG_SP, UC_ARM_REG_LR, UC_ARM_REG_PC, UC_ARM_REG_CPSR, UC_ARM_REG_SPSR

LOW = 0x2000000          # logical memory mapped (dump + screen area)
STACK = 0x3F0000
SENTINEL = 0x3FFFF0
# Routines that return with MOVS PC, LR. In 26-bit mode that restores the flags
# the caller had at the BL (they ride in LR); here SPSR stands in for them.
PSR_RETURN = (0x24FD0,)
REGS = [UC_ARM_REG_R0 + i for i in range(13)] + [UC_ARM_REG_SP, UC_ARM_REG_LR, UC_ARM_REG_PC]


class Machine:
    def __init__(self, dump_path, keys=()):
        self.buf = ctypes.create_string_buffer(LOW)
        data = dump_path if isinstance(dump_path, bytes) else open(dump_path, "rb").read()
        ctypes.memmove(self.buf, data, min(len(data), LOW))
        self.uc = Uc(UC_ARCH_ARM, UC_MODE_ARM)
        for flags in range(64):
            self.uc.mem_map_ptr(flags << 26, LOW, UC_PROT_ALL, self.buf)
        self.keys = set(keys)      # internal key numbers reported as pressed by OS_Byte &81
        self.swis = []
        self.sounds = []           # Sound_Control and Sound_AttachNamedVoice calls
        self.vsync = 0
        self.uc.hook_add(UC_HOOK_INTR, self._swi)
        for a in PSR_RETURN:
            self.uc.hook_add(UC_HOOK_CODE, self._keep_psr, begin=a, end=a)

    def _keep_psr(self, uc, addr, size, user):
        uc.reg_write(UC_ARM_REG_SPSR, uc.reg_read(UC_ARM_REG_CPSR))

    def _swi(self, uc, intno, user):
        pc = uc.reg_read(UC_ARM_REG_PC)
        num = int.from_bytes(uc.mem_read(pc - 4, 4), "little") & 0xFFFFFF
        r = [uc.reg_read(UC_ARM_REG_R0 + i) for i in range(4)]
        self.swis.append((pc - 4, num, r[0]))
        s = [v - (1 << 32) if v & 0x80000000 else v for v in r]
        if num & ~0x20000 == 0x4018A:
            self.sounds.append((num & ~0x20000, s[0], bytes(uc.mem_read(r[1], 16)).split(b"\0")[0].decode()))
        elif num & ~0x20000 == 0x40189:
            self.sounds.append((num & ~0x20000, *s))
        elif num & ~0x20000 == 0x40142:
            self.sounds.append((0x40142, s[0], s[1], 0, 0))
        if num & ~0x20000 == 6 and r[0] == 0x81:            # OS_Byte 129: INKEY
            key = (r[1] & 0xFF) ^ 0xFF if r[2] == 0xFF else None
            hit = 0xFF if key in self.keys else 0
            uc.reg_write(UC_ARM_REG_R0 + 1, hit)
            uc.reg_write(UC_ARM_REG_R0 + 2, hit)
        elif num & ~0x20000 == 6 and r[0] == 0xB0:          # OS_Byte 176: vsync countdown
            old = self.vsync
            self.vsync = (old & r[2]) ^ r[1]
            uc.reg_write(UC_ARM_REG_R0 + 1, 0)              # always "expired"
        # Every other SWI (sound, VDU) is a no-op returning its inputs.

    def call(self, addr, *args, regs=None, count=50_000_000):
        """Run from addr until it returns. args go to R0.., regs maps register number to value."""
        uc = self.uc
        for i, v in enumerate(args):
            uc.reg_write(REGS[i], v & 0xFFFFFFFF)
        for i, v in (regs or {}).items():
            uc.reg_write(REGS[i], v & 0xFFFFFFFF)
        uc.reg_write(UC_ARM_REG_CPSR, 0xD3)
        uc.reg_write(UC_ARM_REG_SPSR, 0xD3)    # MOVS PC, LR returns stay in SVC32
        uc.reg_write(UC_ARM_REG_SP, STACK)
        uc.reg_write(UC_ARM_REG_LR, SENTINEL)
        uc.emu_start(addr, SENTINEL, count=count)
        return [uc.reg_read(r) for r in REGS]

    def read(self, addr, n):
        return bytes(self.buf[addr:addr + n])

    def word(self, addr):
        return int.from_bytes(self.read(addr, 4), "little", signed=True)


def main():
    m = Machine(sys.argv[1])
    regs = m.call(int(sys.argv[2], 16), *(int(a, 16) for a in sys.argv[3:]))
    print(" ".join("%08X" % r for r in regs))
    for pc, num, r0 in m.swis:
        print("SWI &%X r0=&%X at %08X" % (num, r0, pc))


if __name__ == "__main__":
    main()
