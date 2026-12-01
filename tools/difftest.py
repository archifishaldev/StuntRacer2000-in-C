#!/usr/bin/env python3
"""Differential test: run the C translation and the original ARM code side by side.

Both start from the same memory image (a race dump). Each test calls one routine
in Unicorn (tools/armcall.py) and its C version (build/libsr.so, loaded with
ctypes), then compares the results and the whole memory image &0-&80000.

Usage: difftest.py DUMP [TEST ...]     (cmake --build build --target difftest)
       difftest.py GAMEDIR start tracks music fuzz   (from the game files)
"""
import ctypes
import os
import random
import struct
import sys

from unicorn import UC_HOOK_CODE
from unicorn.arm_const import (UC_ARM_REG_R0, UC_ARM_REG_R3, UC_ARM_REG_R4, UC_ARM_REG_R9, UC_ARM_REG_R10, UC_ARM_REG_LR, UC_ARM_REG_SP, UC_ARM_REG_PC,
                                UC_ARM_REG_CPSR, UC_ARM_REG_SPSR)

sys.path.insert(0, __file__.rsplit("/", 1)[0])
from armcall import Machine, REGS, STACK, SENTINEL  # noqa: E402

SIZE = 0x80000
GEAR_WORDS, GEAR_STEPS = 20, 397
SCREEN, SCREEN_SIZE = 0x1FEC000, 0x14000
SP_SAVES = (0xC4C0, 0xCF24,    # Poly_Code saves SP in its literal pool
            0x255E8, 0x255FC, 0x2604C,  # and the model code saves LR
            0x249A0, 0x249BC, 0x25E2C,  # and the scene loop LR and SP
            # and the dashboard sprites R2-R14 (caller scratch)
            *range(0x61064, 0x61098, 4), *range(0x68C50, 0x68C84, 4),
            0x6F044, 0x6F724, 0x70C50, 0x751E8, 0x7553C,  # and the race control LRs
            0x73B5C,  # and the big font SP
            0x6FB1C, 0x710B0, 0x712F8, 0x7137C, 0x74988, 0x7498C)  # and the race start LRs


def new_state(lib):
    """A fresh game state (struct sr) from sr_new, to pass as each call's g."""
    lib.sr_new.restype = ctypes.c_void_p
    return ctypes.c_void_p(lib.sr_new())


def state_array(lib, name, g, ctype):
    """A ctypes array over the part of the state that accessor `name` returns."""
    f = getattr(lib, name)
    f.restype = ctypes.c_void_p
    f.argtypes = [ctypes.c_void_p]
    return ctype.from_address(f(g))


class C:
    def __init__(self, dump):
        self.lib = ctypes.CDLL("build/libsr.so")
        self.g = new_state(self.lib)
        self.mem = state_array(self.lib, "sr_mem", self.g, ctypes.c_uint8 * SIZE)
        data = dump if isinstance(dump, bytes) else open(dump, "rb").read()
        ctypes.memmove(self.mem, data, min(len(data), SIZE))
        self.screen = state_array(self.lib, "sr_screen", self.g, ctypes.c_uint8 * SCREEN_SIZE)
        scr = data[SCREEN:SCREEN + SCREEN_SIZE].ljust(SCREEN_SIZE, b"\0")
        ctypes.memmove(self.screen, scr, SCREEN_SIZE)
        self.keys = state_array(self.lib, "sr_keys", self.g, ctypes.c_uint8 * 256)
        nlog = ctypes.c_void_p()
        names = ctypes.c_void_p()
        self.lib.sr_snd_log.restype = ctypes.c_void_p
        self.lib.sr_snd_log.argtypes = [ctypes.c_void_p, ctypes.POINTER(ctypes.c_void_p), ctypes.POINTER(ctypes.c_void_p)]
        log = self.lib.sr_snd_log(self.g, ctypes.byref(nlog), ctypes.byref(names))
        self.snd_log = (ctypes.c_int32 * 5 * 64).from_address(log)
        self.snd_nlog = ctypes.c_int32.from_address(nlog.value)
        self.snd_log_name = (ctypes.c_char * 16 * 64).from_address(names.value)

    def fn(self, name, nargs, state=True):
        """The library's `name`, taking `nargs` int32s after g (or none if not `state`)."""
        f = getattr(self.lib, name)
        f.argtypes = [ctypes.c_void_p] * state + [ctypes.c_int32] * nargs
        f.restype = ctypes.c_int32
        return (lambda *a: f(self.g, *a)) if state else f

    def word(self, a):
        return int.from_bytes(bytes(self.mem[a:a + 4]), "little")


def s32(v):
    v &= 0xFFFFFFFF
    return v - (1 << 32) if v & 0x80000000 else v


def diff_mem(arm, c, label):
    a = arm.read(0, SIZE)
    b = bytes(c.mem)
    # whole 4 KB blocks compare at C speed; only a block that differs is searched word by word
    bad = [o for k in range(0, SIZE, 0x1000) if a[k:k + 0x1000] != b[k:k + 0x1000]
           for o in range(k, k + 0x1000, 4) if a[o:o + 4] != b[o:o + 4] and o not in SP_SAVES]
    for o in bad[:20]:
        print("%s: &%05X arm=%08X c=%08X" % (label, o, int.from_bytes(a[o:o + 4], "little"),
                                             int.from_bytes(b[o:o + 4], "little")))
    a = arm.read(SCREEN, SCREEN_SIZE)
    b = bytes(c.screen)
    sbad = [] if a == b else [o for o in range(SCREEN_SIZE) if a[o] != b[o]]
    for o in sbad[:10]:
        print("%s: screen &%X (row %d byte %d) arm=%02X c=%02X" % (label, SCREEN + o, o // 160, o % 160, a[o], b[o]))
    return diff_sound(arm, c, label) and not bad and not sbad


def diff_sound(arm, c, label):
    """The sound SWIs since the last check, then forget them."""
    n = c.snd_nlog
    log = c.snd_log
    names = c.snd_log_name
    got = [(e[0], e[1], names[i].value.decode()) if e[0] == 0x4018A else tuple(e)
           for i, e in enumerate(log[:min(n.value, 64)])]
    want = arm.sounds[:64]
    ok = got == want and n.value == len(arm.sounds)
    if not ok:
        print("%s: sound arm=%s c=%s (%d, %d calls)" % (label, want[:6], got[:6], len(arm.sounds), n.value))
    n.value = 0
    arm.sounds.clear()
    return ok


def test_div(dump):
    arm, c = Machine(dump), C(dump)
    f = c.fn("arc_div", 2, state=False)
    rnd = random.Random(1)
    vals = [0, 1, -1, 2, 3, 0x7FFFFFFF, -0x80000000, 0x438000, -0x2800]
    pairs = [(n, d) for n in vals for d in vals]
    pairs += [(s32(rnd.getrandbits(32)) >> rnd.randrange(32), s32(rnd.getrandbits(32)) >> rnd.randrange(32))
              for _ in range(2000)]
    for n, d in pairs:
        r = arm.call(0x26350, regs={1: d, 8: n})
        want, got = s32(r[3]), f(n, d)
        if want != got:
            print("div %d/%d: arm=%d c=%d" % (n, d, want, got))
            return False
    return True


CARS = [0x6E0BC + i * 0x124 for i in range(7)]


def car_points(arm, rnd, n):
    """Points (x, y, z) in probe units near the cars, plus anywhere on the map."""
    pts = []
    for car in CARS:
        x, y, z = (arm.word(car + 0x64 + 4 * i) >> 10 for i in range(3))
        pts.append((x, y, z))
        for _ in range(n):
            pts.append((x + rnd.randrange(-0x4000, 0x4000), y + rnd.randrange(-0x4000, 0x4000),
                        z + rnd.randrange(-0x800, 0x800)))
    for _ in range(n):
        pts.append((rnd.randrange(-0x40000, 0x40000), rnd.randrange(-0x40000, 0x40000), rnd.randrange(-0x1000, 0x100)))
    return pts


def test_probe(dump):
    arm, c = Machine(dump), C(dump)
    f = c.fn("world_probe", 3)
    rnd = random.Random(2)
    hits = 0
    for x, y, z in car_points(arm, rnd, 300):
        arm.call(0x23CB4, x, y, z)
        f(x, y, z)
        if not diff_mem(arm, c, "probe %X,%X,%X" % (x, y, z)):
            return False
        hits += arm.word(0x23CA4) != 1
    print("probe: %d hits" % hits)
    return True


def test_insert(dump):
    arm, c = Machine(dump), C(dump)
    f = c.fn("world_insert", 11)
    rnd = random.Random(3)
    for i, (x, y, z) in enumerate(car_points(arm, rnd, 10)):
        a = [rnd.randrange(0, 0x1680) & ~3 for _ in range(3)]
        typ = arm.word(CARS[i % 7] + 0x34) if i % 3 else rnd.randrange(0, 12)
        z = -abs(z) if i % 2 else abs(z)
        arm.call(0x244E4, *a, x, y, z, regs={7: 0, 8: 0, 9: 0, 12: typ})
        f(*a, x, y, z, 0, 0, 0, typ, 0x3FFFF0)
        if not diff_mem(arm, c, "insert %d type %d" % (i, typ)):
            return False
    print("insert: %d objects" % arm.word(0x249AC))
    return True


def poke(arm, c, addr, v):
    for m in (arm.buf, c.mem):
        ctypes.memmove(ctypes.addressof(m) + addr, (v & 0xFFFFFFFF).to_bytes(4, "little"), 4)


def shake(arm, c, car, rnd):
    """Throw a car into a random state so that rarer paths (jumps, walls, wrecks) run."""
    w = arm.word
    poke(arm, c, car + 0x64, w(car + 0x64) + rnd.randrange(-0x1000000, 0x1000000))
    poke(arm, c, car + 0x68, w(car + 0x68) + rnd.randrange(-0x1000000, 0x1000000))
    poke(arm, c, car + 0x58, rnd.randrange(0, 0x5A0000) & ~0x3FF)
    poke(arm, c, car + 0x74, rnd.randrange(-0x20000, 0x80000))
    poke(arm, c, car + 0x84, rnd.randrange(-0x80000, 0x80000))
    if rnd.random() < 0.3:
        poke(arm, c, car + 0x88, 1)
        poke(arm, c, car + 0x6C, w(car + 0x6C) - rnd.randrange(0, 0x400000))
    if rnd.random() < 0.1:
        poke(arm, c, car + 0xFC, rnd.choice([1, 2, 0x13]))
    poke(arm, c, car + 0xC0, rnd.random() < 0.5)
    poke(arm, c, 0x5ACE0, rnd.random() < 0.2)
    if rnd.random() < 0.4:      # next to another car, to make them collide
        other = rnd.choice(CARS)
        for k in range(3):
            poke(arm, c, car + 0x64 + 4 * k, w(other + 0x64 + 4 * k) + rnd.randrange(-0x30000, 0x30000))


def test_car(dump):
    """Physics steps for every car with random controls; cars 4 and 3 take player 1 and 2 keys."""
    arm, c = Machine(dump), C(dump)
    # &5DD34 ADD ip,ip,#&46 feeds an STM: ARM2 ignores the low address bits, Unicorn
    # does not. Make the reference store at +&44 as the real machine does.
    for m in (arm.buf, c.mem):
        ctypes.memmove(ctypes.addressof(m) + 0x5DD34, (0xE28CC044).to_bytes(4, "little"), 4)
    f = c.fn("car_update", 3)
    collide = c.fn("car_collide", 0)
    keys = c.keys
    rnd = random.Random(4)
    pool = [0x71, 0x73, 0x72, 0x14, 0x79, 0x19, 0x29, 0x39, 0x6A, 0x77, 0x1C, 0x1E, 0x1D, 0x56, 0x45, 0x46, 0x25]
    for frame in range(400):
        for m in (arm.buf, c.mem):     # as the frame routine does: restart the car list at &5D808
            ctypes.memmove(ctypes.addressof(m) + 0x5ACAC, bytes(4), 4)
        for i, car in enumerate(CARS):
            if frame % 40 == 39:
                shake(arm, c, car, rnd)
            bits = rnd.choice([0, 4, 4 | 1, 4 | 2, 8, 8 | 1, 0x14, 0x14 | 2, 0x18, 0x20, 0x40 * (rnd.random() < 0.01)])
            for m in (arm.buf, c.mem):
                ctypes.memmove(ctypes.addressof(m) + car + 0x54, bits.to_bytes(4, "little"), 4)
            ai, player = (0, 1) if i == 4 else (0, 2) if i == 3 else (1, 0)
            if ai == 0:
                down = {k for k in pool if rnd.random() < 0.3}
                arm.keys = down
                for k in range(256):
                    keys[k] = k in down
            arm.call(0x5BA5C, car, ai, player)
            f(car, ai, player)
            if not diff_mem(arm, c, "car %d frame %d bits %X" % (i, frame, bits)):
                return False
        if frame % 40 == 39:        # head-on hits: big velocity differences
            for car in CARS:
                for o in (0x7C, 0x80, 0xE0, 0xE4):
                    poke(arm, c, car + o, rnd.randrange(-0x120000, 0x120000))
        arm.call(0x5ACC0)
        collide()
        if not diff_mem(arm, c, "collide frame %d" % frame):
            return False
    return True


def test_poly(dump):
    """Random polygons and lines, mostly inside the window, some clipped."""
    arm, c = Machine(dump), C(dump)
    draw = c.fn("poly_draw", 3)
    plot = c.fn("poly_plot", 3)
    rnd = random.Random(5)
    pts = 0x4A764                       # the display list's point buffer
    for i in range(3000):
        n = rnd.choice([2, 2, 3, 3, 4, 4, 5, 6, 7, 8])
        r = rnd.choice([20, 80, 160, 300, 0x40000])
        cx, cy = rnd.randint(-200, 200), rnd.randint(-150, 150)
        if rnd.random() < 0.7:          # convex, either winding
            import math
            ang = sorted(rnd.uniform(0, 6.283) for _ in range(n))
            if rnd.random() < 0.5:
                ang.reverse()
            rad = rnd.uniform(0, r)
            p = [(cx + int(rad * math.cos(t)), cy + int(rad * math.sin(t))) for t in ang]
        else:
            p = [(cx + rnd.randint(-r, r), cy + rnd.randint(-r, r)) for _ in range(n)]
        words = [v for xy in p for v in xy]
        words += [rnd.randint(-5, 5) for _ in range(18 - len(words))]
        for k, v in enumerate(words):
            poke(arm, c, pts + 4 * k, v)
        col = rnd.randrange(256)
        if i % 10 == 9:
            x, y = rnd.randint(-170, 170), rnd.randint(-130, 130)
            arm.call(0xC5EC, x, y, col)
            plot(x, y, col)
        else:
            arm.call(0xC6B0, pts, col, n)
            draw(pts, col, n)
        if not diff_mem(arm, c, "poly %d n=%d %s" % (i, n, p)):
            return False
    return True


def test_model(dump):
    """Every display-list entry at random view angles, the camera often close by."""
    arm, c = Machine(dump), C(dump)
    matrix = c.fn("model_matrix", 0)
    horizon = c.fn("model_horizon", 0)
    draw = c.fn("model_draw", 1)
    rnd = random.Random(7)
    n = arm.word(0x249AC) + 1
    cam = arm.word(0x255F8)
    # No model in this dump has dots or &F6 ellipses: make some.
    for t, b, v in ((129, 2, 1), (4, 3, 0xF6), (5, 3, 0xF6)):
        f = arm.word(arm.word(0x2B8CC + 4 * t) + 0x20) + b
        arm.buf[f] = c.mem[f] = v
    for i in range(1500):
        e = 0x5444C + 0x14 * (i % n)
        if rnd.random() < 0.4:          # models with balls, lines and 5+ point faces
            poke(arm, c, e + 12, rnd.choice([4, 5, 104, 104, 129, 176, 177, 179, 180, 216, 239, 282, 297, 317]))
        for k in range(3):
            poke(arm, c, 0x255C4 + 4 * k, rnd.randrange(0x5A0) * 4)
        near = rnd.choice([0x80, 0x400, 0x3000])
        if rnd.random() < 0.6:
            for k in range(3):
                poke(arm, c, cam + 4 * k, arm.word(e + 4 * k) + rnd.randint(-near, near))
        poke(arm, c, e + 0x10, rnd.choice([arm.word(e + 0x10), rnd.randint(0, 0x8000), rnd.randint(0, 0x300)]))
        arm.call(0x25530)
        matrix()
        if i % 8 == 0:
            arm.call(0x26054)
            horizon()
        arm.call(0x24FD0, regs={11: e})
        draw(e)
        if not diff_mem(arm, c, "model %d entry %X type %d" % (i, e, arm.word(e + 12))):
            return False
    return True


def keep_r10(arm):
    """The C keeps R10 across a directly drawn model (see model_scene); make
    the ARM do the same so the known divergence does not hide others."""
    saved = []
    arm.uc.hook_add(UC_HOOK_CODE, lambda uc, a, sz, u: saved.append(uc.reg_read(UC_ARM_REG_R10)),
                    begin=0x24D10, end=0x24D10)
    arm.uc.hook_add(UC_HOOK_CODE, lambda uc, a, sz, u: saved and uc.reg_write(UC_ARM_REG_R10, saved.pop()),
                    begin=0x24D14, end=0x24D14)


def test_scene(dump):
    """The whole scene from random angles, the camera on and around the track."""
    arm, c = Machine(dump), C(dump)
    scene = c.fn("model_scene", 10)
    reset = c.fn("model_sort_reset", 0)
    rnd = random.Random(11)
    n = arm.word(0x249AC) + 1
    keep_r10(arm)
    for i in range(300):
        e = 0x5444C + 0x14 * rnd.randrange(n)
        pos = [s32(arm.word(e + 4 * k)) + rnd.randint(-0x2000, 0x2000) for k in range(2)]
        pos.append(rnd.choice([rnd.randint(-0x600, 0), rnd.randint(-0x3000, 0x800)]))
        angles = [rnd.randrange(0x5A0) * 4 for k in range(3)]
        if rnd.random() < 0.3:
            angles[1] = 0x1100 + rnd.randint(-0x300, 0x300) & ~3
        poke(arm, c, 0x2499C, rnd.random() < 0.2)
        args = [0x1FEC000 + 0xA000 * (i & 1)] + angles + pos
        arm.call(0x2313C)
        reset()
        arm.call(0x24A18, *args, regs={10: 0x5D030, 11: 0x13F, 12: 0xE6})
        scene(*args, 0x5D030, 0x13F, 0xE6)
        if not diff_mem(arm, c, "scene %d %s" % (i, " ".join("%X" % (a & 0xFFFFFFFF) for a in args))):
            return False
    return True


def test_killer(dump):
    """Car_code &5AD88 (Da%): the Killer menu's two cars, as PROCOa draws them."""
    arm, c = Machine(dump), C(dump)
    draw = c.fn("race_model", 4)
    for screen, model, angle in ((0x1FF6000 + 88 + 160 * 97, 2, 2688), (0x1FF6000 - 8 + 160 * 97, 0, 192)):
        arm.call(0x5AD88, screen, model, angle, 1, regs={10: 0})
        draw(screen, model, angle, 1)
        if not diff_mem(arm, c, "killer %d" % model):
            return False
    return True


def test_dash(dump):
    """The compiled dashboard sprites, run by the C ARM interpreter."""
    arm, c = Machine(dump), C(dump)
    run = c.fn("armlet_call", 4)
    for base in (0x61058, 0x68C44):
        for r1 in range(7):
            for screen in (0x1FEC000, 0x1FF6000):
                arm.call(base, screen, r1)
                if run(base, screen, r1, 0) != 0:
                    print("dash %X %d: unhandled instruction" % (base, r1))
                    return False
                if not diff_mem(arm, c, "dash %X %d %X" % (base, r1, screen)):
                    return False
    return True


def test_view(dump):
    """The player view: split modes, both dashboards, radar, random dials."""
    arm, c = Machine(dump), C(dump)
    view = c.fn("view_draw", 6)
    reset = c.fn("model_sort_reset", 0)
    rnd = random.Random(13)
    car = 0x6E54C
    keep_r10(arm)
    for i in range(60):
        for k in range(3):
            poke(arm, c, car + 4 * k, rnd.randrange(0x5A0) * 4)
        poke(arm, c, car + 0x18, rnd.random() < 0.2)
        poke(arm, c, car + 0x58, rnd.randrange(0x5A0 << 10))
        for off, lim in ((0x70, 0x8000), (0x74, 0x10000), (0x8C, 0x1800), (0xEC, 0x10000)):
            poke(arm, c, car + off, rnd.randint(-lim, lim))
        poke(arm, c, 0x5BA4C, rnd.random() < 0.2)
        args = [car, rnd.choice([0, 0, 1, 2]), rnd.choice([0x61058, 0x68C44]), rnd.choice([0, 1]),
                rnd.randrange(8), rnd.randrange(8)]
        if args[1] == 2:                # the bottom half follows the top half
            poke(arm, c, 0x5ACE4, 0x1FEC000 + 0xA000 * arm.word(0x5AD78))
        arm.call(0x2313C)
        reset()
        arm.call(0x5B120, *args)
        view(*args)
        if not diff_mem(arm, c, "view %d %s" % (i, " ".join("%X" % a for a in args))):
            return False
    return True


def test_frame(dump):
    """Whole race frames from the dump state: every car moves, then the view."""
    arm, c = Machine(dump), C(dump)
    frame = c.fn("race_frame", 0)
    keep_r10(arm)
    uc = arm.uc
    for i in range(30):
        uc.reg_write(UC_ARM_REG_SP, 0x3F0000)
        uc.emu_start(0x6F77C, 0x6F8D0, count=50_000_000)
        frame()
        if not diff_mem(arm, c, "frame %d" % i):
            return False
    return True


def no_input(arm):
    """The input driver (&7555C) reads no device; C gets race_input = 0.
    Its common tail (&7557C: the finished bit and the recording) runs."""
    def hook(uc, a, sz, u):
        uc.mem_write(0x7553C, struct.pack("<I", uc.reg_read(UC_ARM_REG_LR)))
        uc.reg_write(UC_ARM_REG_R3, 0)
        uc.reg_write(UC_ARM_REG_PC, 0x7557C)
    arm.uc.hook_add(UC_HOOK_CODE, hook, begin=0x7555C, end=0x7555C)


def test_loop(dump, frames=30, setup=None, c=None):
    """The top-level race loop (&6FFC0-&709B4) with the overlay. DUMP may be
    a Machine already running, with its C twin c."""
    arm, c = (dump, c) if c else (Machine(dump), C(dump))
    loop = c.fn("race_loop", 0)
    if setup:
        setup(arm, c)
    keep_r10(arm)
    no_input(arm)
    for i in range(frames):
        poke(arm, c, 0x6ED10, 1)
        arm.uc.reg_write(UC_ARM_REG_SP, 0x3F0000)
        arm.uc.emu_start(0x6FFC0, 0x709B4, count=50_000_000)
        if not loop():
            # leaving the race: the cars' settings go with the recording
            # (&709C4) and a race, not a replay, notes its length (&70AB4)
            arm.uc.emu_start(0x709C4, 0x70A60, count=1000)
            arm.uc.emu_start(0x70AB4, 0x70AD4, count=100)
        if not diff_mem(arm, c, "loop %d" % i):
            return False
    return True


def test_finish(dump):
    """The last lap: player 1 on the line with every checkpoint passed, then
    the end-of-race countdown until the loop stops."""
    def setup(arm, c):
        car = arm.word(0x6ECF0 + 4 * arm.word(0x6FB0C))
        poke(arm, c, 0x71084, 0xFFFFFFFF)
        poke(arm, c, 0x71088, 0xFF)
        poke(arm, c, 0x6FC30, 2)
        for o in (0x64, 0xC4):  # x on the line (track 11)
            poke(arm, c, car + o, 0x1100000)
    return test_loop(dump, 70, setup)


def test_start(game):
    """Race start (&6FCD0-&6FFBC) from the game files in the directory GAME,
    loaded by load_race, then 30 frames of the race loop."""
    c = C(b"")
    c.lib.load_race.argtypes = [ctypes.c_void_p, ctypes.c_char_p] + [ctypes.c_int] * 3
    if c.lib.load_race(c.g, game.encode(), 1, 1, 1) != 0:
        return False
    arm = Machine(bytes(c.mem))
    c.fn("race_start", 0)()
    # the start sign's countdown, which the C runs in race_loop
    loop = c.fn("race_loop", 0)
    while c.word(0x6FCC8) != 0 and s32(c.word(0x70410)) >= 0:
        loop()
    # the screen wipes between banks (&7460C, &749F8) and the start sign's
    # VDU text (&71388) are the platform's
    for a in (0x7460C, 0x749F8, 0x71388):
        arm.uc.hook_add(UC_HOOK_CODE, lambda uc, a, sz, u: uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR)),
                        begin=a, end=a)
    arm.uc.reg_write(UC_ARM_REG_SP, 0x3F0000)
    arm.uc.emu_start(0x6FCD0, 0x6FFC0, count=200_000_000)
    if not diff_mem(arm, c, "start"):
        return False
    return test_loop(arm, 30, None, c)


def test_map(game):
    """View Track's plan (&25B74, gl%) of each track of league 1, in the
    window View Track sets with &C480, at every zoom and random offsets, with
    and without the origin markers and small triangles (F%, G%)."""
    rnd = random.Random(7)
    for track in range(1, 5):
        c = C(b"")
        c.lib.load_race.argtypes = [ctypes.c_void_p, ctypes.c_char_p] + [ctypes.c_int] * 3
        if c.lib.load_race(c.g, game.encode(), 1, 1, track) != 0:
            return False
        arm = Machine(bytes(c.mem))
        win = SCREEN + 160 * 78 + 16
        arm.call(0xC480, win, 256, 159)
        c.fn("poly_window", 3)(win, 256, 159)
        plan = c.fn("world_map", 6)
        for i in range(12):
            zoom = 7 + i % 5
            x = rnd.randrange(-0x40000, 0x40000) if i else 0
            y = rnd.randrange(-0x40000, 0x40000) if i else 0
            marker, small = i % 3 == 2, rnd.choice((1, 3))
            arm.call(0x25B74, 0, zoom, x, y, regs={5: marker, 6: small})
            plan(0, zoom, x, y, marker, small)
            poke(arm, c, 0x25B50, arm.word(0x25B50))   # the return address
            if not diff_mem(arm, c, "map %d/%d" % (track, i)):
                return False
    return True


def test_browse(game):
    """FNk's entrant browser: race start with !Qk% (&6FC5C) = 1, which stops
    after the grid, then pn% (&6EEC8) from the camera car at random angles,
    distances and cars (w%!56, !60, !100, !104 and !240)."""
    c = C(b"")
    c.lib.load_race.argtypes = [ctypes.c_void_p, ctypes.c_char_p] + [ctypes.c_int] * 3
    if c.lib.load_race(c.g, game.encode(), 1, 1, 1) != 0:
        return False
    arm = Machine(bytes(c.mem))
    view = c.fn("race_view", 1)
    poke(arm, c, 0x230DC, 31)          # PROCL's !Ba%: V.High
    poke(arm, c, 0x5ACBC, arm.word(arm.word(0x703EC)))  # the screen, as an earlier race leaves it
    poke(arm, c, 0x6FC5C, 1)
    c.fn("race_start", 0)()
    arm.uc.reg_write(UC_ARM_REG_SP, 0x3F0000)
    arm.call(0x6FCD0)
    poke(arm, c, 0x6FC5C, 0)
    if not diff_mem(arm, c, "browse start"):
        return False
    rnd = random.Random(17)
    cam = arm.word(0x6ECF0 + 24)
    keep_r10(arm)
    for i in range(40):
        # FNk's flight goes in a line from one car to another (line 13290)
        car, to = (arm.word(0x6ECF0 + 4 * rnd.randrange(6)) for k in range(2))
        f = rnd.random()
        poke(arm, c, cam + 0x38, rnd.randrange(1440) * 4)    # a word table's offset
        poke(arm, c, cam + 0x3C, rnd.choice([120, 200, 200 + rnd.randrange(17) * 16]))
        for o in (0x64, 0x68):
            poke(arm, c, cam + o, int(s32(arm.word(car + o)) * (1 - f) + s32(arm.word(to + o)) * f))
        poke(arm, c, cam + 0xF0, rnd.choice([3, 3 + 16 * rnd.randrange(17)]))
        arm.call(0x6EEC8, cam, 0, 0)
        view(cam)
        # pn%'s saved registers, and r2-r4 the car code leaves for &5B120
        # (the dash, the radar flag, r4), unused with +&18 = 2
        for a in (0x6EE30, 0x6EE34, 0x6EE38, 0x5AD80, 0x5B11C, 0x5BA40):
            c.mem[a:a + 4] = arm.uc.mem_read(a, 4)
        if not diff_mem(arm, c, "browse %d" % i):
            return False
    return True


TRACKS = "11 12 13 14 21 22 23 24 31 32 33 34 41 42 43 44 51".split()


def test_tracks(game):
    """The collision probe (&23CB4) around every object of every series 1
    track, loaded from the game files in the directory GAME."""
    rnd = random.Random(4)
    c = C(b"")
    c.lib.load_race.argtypes = [ctypes.c_void_p, ctypes.c_char_p] + [ctypes.c_int] * 3
    f = c.fn("world_probe", 3)
    for lt in TRACKS:
        if c.lib.load_race(c.g, game.encode(), 1, int(lt[0]), int(lt[1])) != 0:
            return False
        arm = Machine(bytes(c.mem))
        w = arm.word
        hits = 0

        def probe(o):
            nonlocal hits
            r = rnd.choice((0x800, 0x2400, 0x4400))  # near the middle and out to the big rings
            x = w(o) + rnd.randrange(-r, r)
            y = w(o + 4) + rnd.randrange(-r, r)
            z = -rnd.choice((0, 0x800, 0x2000, 0x8000)) + rnd.randrange(-0xC00, 0xC00)  # floor heights
            arm.call(0x23CB4, x, y, z)
            f(x, y, z)
            if [w(0x23CA4 + j) & 0xFFFFFFFF for j in (0, 4, 8)] != [c.word(0x23CA4 + j) for j in (0, 4, 8)]:
                print("track %s probe %X,%X,%X: ARM %s C %s" % (lt, x, y, z,
                      [hex(w(0x23CA4 + j)) for j in (0, 4, 8)], [hex(c.word(0x23CA4 + j)) for j in (0, 4, 8)]))
                return False
            hits += w(0x23CA4) != 1
            return True

        for hdr in (0x5444C + 0x2800, 0x5444C + 0x5000):
            for i in range(w(hdr - 0x14) * w(hdr - 0x10)):
                cell = w(hdr + i * 4)
                rec = 0x5444C + (ctypes.c_int32(cell).value >> 8)
                for k in range((cell & 0xFF) + 1):
                    for _ in range(8):
                        if not probe(rec + 20 * k):
                            return False
        # Models swapped in while racing are not in the track: put each in
        # turn on the last record.
        for m in range(-8, 256):
            if w(w((0x2B8CC + m * 4) & 0x7FFFF) + 0x14) in (0, 0x23C94):
                continue
            poke(arm, c, rec + 12, m)
            for _ in range(32):
                if not probe(rec):
                    return False
        if not diff_mem(arm, c, "track %s" % lt):
            return False
        print("track %s: %d hits" % (lt, hits))
    return True


def test_run(dump):
    """The race control pass (&6F0EC) one frame at a time, no input."""
    arm, c = Machine(dump), C(dump)
    run = c.fn("race_run", 3)
    keep_r10(arm)
    no_input(arm)
    for i in range(30):
        poke(arm, c, 0x6ED10, 1)
        play = 1 - arm.word(0x75054)
        arm.uc.reg_write(UC_ARM_REG_SP, 0x3F0000)
        arm.call(0x6F0EC, 1, 0, play)
        run(1, 0, play)
        if not diff_mem(arm, c, "run %d" % i):
            return False
    return True


MOD, SONG, ARENA = 0x100000, 0x200000, 0x300000
ROM = "orig/ROM310"
PITCH_TABLE = 0x16B220     # SoundChannels' Sound_Pitch table in the RISC OS 3.10 ROM


class ExSound(Machine):
    """The ExSound module at MOD, with Sound_Pitch from the ROM's table."""

    def __init__(self, game):
        super().__init__(b"")
        mod = open(game + "/Code/ExSound,ffa", "rb").read()
        ctypes.memmove(ctypes.addressof(self.buf) + MOD, mod, len(mod))
        for a in (0x598, 0x5A0, 0x5D0, 0x13D4, 0x13E8, 0x160C,  # NV (never) on the ARM2, undefined now
                  0x13E4, 0x1608):                           # and TEQP PC mode switches
            self.uc.mem_write(MOD + a, (0xE1A00000).to_bytes(4, "little"))
        # SoundChannels' log scale table at the full volume 127: the identity
        self.uc.mem_write(0x3F2000, bytes(range(256)))
        self.uc.mem_write(MOD + 0x50C, (0x3F2000).to_bytes(4, "little"))
        rom = open(ROM, "rb").read()
        self.table = [int.from_bytes(rom[PITCH_TABLE + 4 * i:PITCH_TABLE + 4 * i + 4], "little") for i in range(256)]

    def _swi(self, uc, intno, user):
        pc = uc.reg_read(UC_ARM_REG_PC)
        num = int.from_bytes(uc.mem_read(pc - 4, 4), "little") & 0xFFFFFF
        if num & ~0x20000 == 0x40188:        # Sound_Pitch (ROM &16B1F4)
            p = s32(uc.reg_read(UC_ARM_REG_R0))
            if p < 0x8000:
                r = (p + 0x6AB0) & 0xFFFFFFFF
                r = ((r >> 12) | (r << 20)) & 0xFF00FFFF
                sh = (r ^ 0xF) & 0xFF
                uc.reg_write(UC_ARM_REG_R0, 0 if sh >= 32 else self.table[r >> 24] >> sh)

    def run(self, addr, regs=None):
        """Call addr with LR pushed (a voice's fill returns with LDM SP!, {PC})."""
        uc = self.uc
        for i, v in (regs or {}).items():
            uc.reg_write(REGS[i], v & 0xFFFFFFFF)
        uc.reg_write(UC_ARM_REG_CPSR, 0xD3)
        uc.reg_write(UC_ARM_REG_SPSR, 0xD3)
        uc.mem_write(STACK - 4, SENTINEL.to_bytes(4, "little"))
        uc.reg_write(UC_ARM_REG_SP, STACK - 4)
        uc.reg_write(UC_ARM_REG_LR, SENTINEL)
        uc.emu_start(addr, SENTINEL, count=1_000_000)


def test_music(game, tunes=(0, 1, 2, 3), ticks=3000):
    """Play each tune for `ticks` ticks of the sequencer (&13D8), filling the
    four voices (&558) after each, against music_tick and music_fill. Tune 0
    runs past its end (20480 ticks) to the loop."""
    lib = ctypes.CDLL("build/libsr.so")
    g = new_state(lib)
    lib.snd_load(g, game.encode())
    lib.music_load.argtypes = [ctypes.c_void_p, ctypes.c_char_p, ctypes.c_int]
    out = (ctypes.c_uint8 * 208)()
    ok = True
    for tune in tunes:
        if lib.music_load(g, game.encode(), tune) != 0:
            return False
        arm = ExSound(game)
        song = open("%s/Music/Type%d,c75" % (game, tune), "rb").read()
        arm.uc.mem_write(SONG, song)
        arena = b""
        for s in range(32):        # the C arena's layout: each file, aligned, then a zero word
            at = int.from_bytes(song[8 + 4 * s:12 + 4 * s], "little")
            if at == 0:
                continue
            name = song[at:song.index(b"\r", at)].decode().split(".")[-1]
            note = [n for n in os.listdir(game + "/Notes") if n.lower() == (name + ",c74").lower()][0]
            data = open(game + "/Notes/" + note, "rb").read()
            arm.uc.mem_write(MOD + 0x87C + 8 * s, len(arena).to_bytes(4, "little") + len(data).to_bytes(4, "little"))
            arena += data.ljust(((len(data) + 3) & ~3) + 4, b"\0")
        arm.uc.mem_write(ARENA, arena)
        arm.uc.mem_write(MOD + 0x97C, ARENA.to_bytes(4, "little"))
        arm.uc.mem_write(MOD + 0x1790, SONG.to_bytes(4, "little"))
        arm.run(MOD + 0x17B8)       # ExS_MusicStart
        bad = 0
        for t in range(ticks if tune else max(ticks, 21000)):
            arm.run(MOD + 0x13D8)
            lib.music_tick(g)
            for v in range(4):
                arm.run(MOD + 0x558, {7: v, 9: 0, 10: 0x3F0100 + 208, 11: 1, 12: 0x3F0100})
                lib.music_fill(g, v, out, 208)
                if arm.read(0x3F0100, 208) != bytes(out):
                    if bad < 3:
                        print("music: tune %d tick %d voice %d differs" % (tune, t, v))
                    bad += 1
        print("music: tune %d, %d of %d buffers differ" % (tune, bad, (t + 1) * 4))
        ok &= bad == 0
    return ok


def fuzzy_code(base):
    """Intro lines 680-730 (fuzzy% and its data) assembled at base, by hand:
    no ARM assembler here. Returns (bytes, labels)."""
    AL, EQ, NE, MI, PL = 0xE, 0, 1, 4, 5
    AND, EOR, SUB, ADD, TST, CMP, ORR = 0, 1, 2, 4, 8, 10, 12
    lab = {"off": 0, "bl": 12, "r1": 20, "r2": 24, "countdown": 28, "nextscreen": 32, "merge": 36, "minus": 40}
    data = [0] * 3 + [0, 0, 1023, 1023, 160 * 255 + 156, -40960 & 0xFFFFFFFF, 0, 0xFFFFFFFF]
    prog = []   # (label or None, function of (pc, labels) -> word)

    def dp(op, rd, rn, op2, cond=AL, s=0, imm=False):
        return lambda pc, l: cond << 28 | imm << 25 | op << 21 | (s or op in (TST, CMP)) << 20 | rn << 16 | rd << 12 | op2

    def reg(rm, kind=0, amount=0, rs=None):
        return rm | kind << 5 | (rs << 8 | 16 if rs is not None else amount << 7)

    def ldr_lit(rd, name):
        def f(pc, l):
            off = l[name] - (pc + 8)
            return 0xE5100000 | (off >= 0) << 23 | 15 << 16 | rd << 12 | abs(off)
        return f

    def mem(load, rd, rn, rm):
        return lambda pc, l: 0xE7800000 | load << 20 | rn << 16 | rd << 12 | rm

    def b(name, cond=AL):
        return lambda pc, l: cond << 28 | 0xA << 24 | ((l[name] - pc - 8) >> 2) & 0xFFFFFF

    def adr(rd, name):
        return lambda pc, l: 0xE24F0000 | rd << 12 | (pc + 8 - l[name])

    half = [dp(AND, 8, 0, reg(1)), dp(ORR, 8, 8, reg(0)), dp(TST, 0, 7, 4, imm=True),
            dp(ORR, 8, 8, reg(1), cond=NE)]
    store = [mem(1, 10, 9, 4), dp(TST, 0, 7, 8, imm=True), dp(EOR, 10, 10, reg(12), cond=NE),
             dp(ORR, 10, 10, reg(8)), mem(0, 10, 5, 4), dp(SUB, 4, 4, 4, s=1, imm=True), b("leaveloop", MI)]
    prog = [("fuzzy", ldr_lit(4, "countdown")), (None, ldr_lit(5, "bl")), (None, ldr_lit(6, "nextscreen")),
            (None, ldr_lit(7, "merge")), (None, ldr_lit(12, "minus")), (None, dp(ADD, 9, 6, reg(5))),
            ("fuzzyloop", adr(2, "r1")), (None, lambda pc, l: 0xE8920003),
            (None, dp(EOR, 0, 0, reg(1, 3, rs=1))), (None, dp(ADD, 1, 1, reg(0))),
            (None, lambda pc, l: 0xE8820003), (None, dp(CMP, 0, 7, 0, imm=True)), (None, b("directstore", EQ))]
    prog += [(None, f) for f in half]
    prog += [(None, dp(TST, 0, 7, 4, imm=True)), (None, dp(TST, 0, 0, 15, cond=NE, imm=True)),
             (None, dp(ADD, 9, 9, reg(1, 1, 31), cond=NE))]
    prog += [(None, f) for f in store + half + store]
    prog += [(None, b("fuzzyloop")), ("directstore", mem(0, 0, 5, 4)), (None, dp(SUB, 4, 4, 4, s=1, imm=True)),
             (None, b("leaveloop", MI)), (None, mem(0, 1, 5, 4)), (None, dp(SUB, 4, 4, 4, s=1, imm=True)),
             (None, b("fuzzyloop", PL)), ("leaveloop", lambda pc, l: 0xE1A0F00E)]
    at = 4 * len(data)
    for name, _ in prog:
        if name:
            lab[name] = at
        at += 4
    words = data + [f(base + 4 * len(data) + 4 * i, {k: base + v for k, v in lab.items()}) for i, (_, f) in enumerate(prog)]
    return b"".join(w.to_bytes(4, "little") for w in words), lab


def test_fuzz(game, calls=12):
    """Intro's fuzzy% (hand assembled, with the ARM2's rotated unaligned
    loads emulated in a hook) against intro_fuzz, through static, every
    merge mode and the final inverted pass."""
    from unicorn import Uc, UC_ARCH_ARM, UC_MODE_ARM

    class Intro(ctypes.Structure):
        _fields_ = [("mem", ctypes.c_uint8 * 81920), ("r1", ctypes.c_uint32), ("r2", ctypes.c_uint32),
                    ("merge", ctypes.c_uint32), ("start", ctypes.c_uint32), ("phase", ctypes.c_int), ("time", ctypes.c_int)]

    lib = ctypes.CDLL("build/libsr.so")
    t = Intro()
    if lib.intro_init(new_state(lib), ctypes.byref(t), game.encode()) != 0:
        return False
    code, lab = fuzzy_code(0x8000)
    uc = Uc(UC_ARCH_ARM, UC_MODE_ARM)
    uc.mem_map(0, 0x200000)
    uc.mem_write(0x8000, code)
    uc.mem_write(0x8000 + lab["bl"], (0x100000 + 40960).to_bytes(4, "little"))
    uc.mem_write(0x100000, bytes(t.mem))
    uc.mem_write(0, (0xE1A0F00E).to_bytes(4, "little"))

    def ldr(uc, addr, size, user):   # LDR R10,[R9,R4] as the ARM2 does it: Unicorn loads unaligned words whole
        if int.from_bytes(uc.mem_read(addr, 4), "little") == 0xE799A004:
            a = (uc.reg_read(UC_ARM_REG_R9) + uc.reg_read(UC_ARM_REG_R4)) & 0xFFFFFFFF
            w = int.from_bytes(uc.mem_read(a & ~3, 4), "little")
            r = (a & 3) * 8
            uc.reg_write(UC_ARM_REG_R10, (w >> r | w << (32 - r)) & 0xFFFFFFFF if r else w)
            uc.reg_write(UC_ARM_REG_PC, addr + 4)
    uc.hook_add(UC_HOOK_CODE, ldr, begin=0x8000, end=0x8000 + len(code))
    ok = True
    rng = random.Random(1)
    for n in range(calls):
        t.merge = 0 if n < 3 else 8 if n == calls - 1 else rng.getrandbits(32)
        uc.mem_write(0x8000 + lab["merge"], t.merge.to_bytes(4, "little"))
        uc.reg_write(UC_ARM_REG_LR, 0)
        uc.emu_start(0x8000 + lab["fuzzy"], 0, count=2_000_000)
        lib.intro_fuzz(ctypes.byref(t))
        if bytes(uc.mem_read(0x100000, 81920)) != bytes(t.mem):
            print("fuzz: call %d (merge %08X) differs" % (n, t.merge))
            ok = False
    return ok


def test_gears(dump):
    """ki% (&5DE00), the garage's gear test, on random gears, engines and nitro."""
    arm, c = Machine(dump), C(dump)
    f = c.lib.game_gear_test
    rnd = random.Random(3)
    for t in range(300):
        gears = sorted(rnd.randrange(20, 241) for _ in range(4))
        if t % 3:
            gears = [g + 20 * i for i, g in enumerate(sorted(rnd.randrange(10, 160) for _ in range(4)))]
        block = [0, 0, int(rnd.randrange(50, 301) / 100 * 65536), rnd.randrange(2)] + [int(g * 628.7) for g in gears]
        block += [rnd.getrandbits(31) for _ in range(GEAR_WORDS - len(block))]
        block[8] = 0x60098
        block[15:19] = [0x126B4, 0x29B, 0x17061, 0x1EB2C]
        arm.uc.mem_write(0x5DDB0, struct.pack("<20i", *block))
        arm.call(0x5DE00)
        n = (ctypes.c_int32 * GEAR_WORDS)(*block)
        curve = (ctypes.c_int32 * GEAR_STEPS)()
        f(n, curve)
        want = [arm.word(0x5DDB0 + 4 * i) for i in range(GEAR_WORDS)]
        got = list(n)
        wc = [arm.word(0x60098 + 4 * i) for i in range(GEAR_STEPS)]
        if want != got or wc != list(curve):
            print("gears %s: arm=%s c=%s" % (block[:8], want, got))
            return False
    return True


TESTS = {"div": test_div, "probe": test_probe, "insert": test_insert, "car": test_car, "poly": test_poly, "model": test_model, "scene": test_scene, "killer": test_killer, "dash": test_dash, "view": test_view, "frame": test_frame, "run": test_run, "loop": test_loop, "finish": test_finish, "start": test_start, "tracks": test_tracks, "music": test_music, "fuzz": test_fuzz, "gears": test_gears, "browse": test_browse, "map": test_map}


def main():
    dump = sys.argv[1]
    names = sys.argv[2:] or [n for n in TESTS if n not in ("start", "tracks", "music", "fuzz", "browse", "map")]  # these take the game directory
    ok = True
    for name in names:
        res = TESTS[name](dump)
        print("%-12s %s" % (name, "OK" if res else "FAIL"))
        ok &= res
    sys.exit(0 if ok else 1)


if __name__ == "__main__":
    main()
