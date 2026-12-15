"""Behavior checks for the vector helpers and portable Watcom replacements."""
import ctypes as c
import hashlib
from pathlib import Path
import random
import math
from fractions import Fraction
import struct
import subprocess
import sys
import tempfile

from unicorn import Uc, UC_ARCH_X86, UC_MODE_32
from unicorn.x86_const import (UC_X86_REG_EAX as A, UC_X86_REG_EDX as D,
    UC_X86_REG_EBX as B, UC_X86_REG_ECX as C, UC_X86_REG_ESP as SP,
    UC_X86_REG_EIP as IP, UC_X86_REG_FPCW as CW)

exe = Path(sys.argv[1]).read_bytes()
assert hashlib.sha256(exe).hexdigest() == 'a938949d705e2e06af80c22bdd76b10b52df811342e5a5b28bc23ba716903850'
here = Path(__file__).resolve().parent
with tempfile.TemporaryDirectory() as tmp:
    so = Path(tmp) / 'mathlib.so'
    subprocess.run(['cc', '-O2', '-std=c11', '-Wall', '-Wextra', '-pedantic', '-Werror',
                    '-shared', '-fPIC', 'mathlib.c', '-lm', '-o', str(so)], cwd=here, check=True)
    lib = c.CDLL(str(so))

u = Uc(UC_ARCH_X86, UC_MODE_32)
u.mem_map(0x400000, 0x400000)
u.mem_write(0x410000, exe[1024:1024+177152])
u.mem_write(0x480000, exe[0x6b800:0x75800])
u.reg_write(CW, 0x37f)
sp, stop, src, dst = 0x710000, 0x780000, 0x620000, 0x630000
rng = random.Random(98)


def words(*values):
    return b''.join(struct.pack('<I', v & 0xffffffff) for v in values)


def run(pc, *args, end=stop):
    for reg, value in zip((A, D, B, C), args):
        u.reg_write(reg, value)
    u.reg_write(SP, sp)
    u.mem_write(sp, words(stop, *args[4:]))
    try: u.emu_start(pc, end, count=100000)
    except Exception:
        print(hex(u.reg_read(IP)))
        raise
    assert u.reg_read(IP) == end
    return u.reg_read(A)


for pc, fn in [(0x433660, lib.quarter_offset), (0x4336f8, lib.half_offset)]:
    for i in range(4096*4):
        angle = i%4096 - 2048
        distance = (rng.randint(-10000, 10000) if i<4096 else
                    rng.randint(-21474836,21474836) if i<8192 else
                    (-2147483648,2147483647,-21474837,21474837)[i%4])
        if i>=12288:
            # Select a distance with an almost integral scaled coordinate.
            turn = (angle+(1024 if pc==0x433660 else 2048))%4096
            scaled = 100*math.cos(turn*(3.1415926535/2048))
            distance = Fraction(scaled).limit_denominator(21474836).denominator
        result = (c.c_int*2)()
        fn(angle, distance, result, c.byref(result, 4))
        run(pc, angle, distance, dst, dst+4)
        assert bytes(result) == u.mem_read(dst, 8), (angle, distance, list(result), struct.unpack('<ii', u.mem_read(dst, 8)))

lib.instance_rotated.restype = lib.seed_pointer.restype = lib.bounded_copy.restype = c.c_void_p
lib.decimal_value.restype = c.c_uint32
u.mem_write(0x488180, words(0x760000))
u.mem_write(0x760000, b'\xb8'+words(0x720000)+b'\xc3')
for trial in range(256):
    obj = c.create_string_buffer(rng.randbytes(128), 128)
    slot = trial % 10
    addr = 0x5fcc60 + slot*128
    u.mem_write(addr, obj.raw)
    assert run(0x433790, slot)-addr == lib.instance_rotated(obj)-c.addressof(obj)
    fields = [rng.randint(-99999, 99999) for _ in range(7)]
    run(0x43379c, slot, *fields)
    lib.instance_basis(obj, *fields)
    assert obj.raw == u.mem_read(addr, 128)
    run(0x4337fc, slot, trial)
    lib.instance_shared(obj, trial)
    assert obj.raw == u.mem_read(addr, 128)

    indices = words(*(rng.getrandbits(32) | rng.choice([0, 0xffff, 0xffff0000]) for _ in range(2*trial)))
    if indices:
        u.mem_write(src, indices)
    u.mem_write(dst, words(trial))
    u.mem_write(0x600260 + slot*4, words(src if trial%17 else 0))
    u.mem_write(0x5fd660 + slot*4, words(dst if trial%19 else 0))
    assert run(0x433808, slot) == lib.count_indices(indices if trial%17 else None, words(trial) if trial%19 else None)

    state = c.create_string_buffer(rng.randbytes(12), 12)
    u.mem_write(0x720004, state.raw)
    assert run(0x433ade)-0x720004 == lib.seed_pointer(state)-c.addressof(state)
    for pc, fn in [(0x433b0c, lib.seed_random), (0x433cca, lib.runtime_error),
                   (0x433cef, lib.system_error), (0x433cc5, lib.access_denied),
                   (0x433cd8, lib.bad_address), (0x433cdf, lib.bad_descriptor)]:
        value = rng.getrandbits(32)
        rv = run(pc, value)
        result = fn(state, value) if pc in (0x433b0c, 0x433cca, 0x433cef) else fn(state)
        assert state.raw == u.mem_read(0x720004, 12)
        if pc == 0x433cdf:
            assert rv == result & 0xffffffff

    a = rng.randbytes(100) + bytes(156)
    b = rng.randbytes(256)
    buf = c.create_string_buffer(b, 256)
    u.mem_write(src, a)
    u.mem_write(dst, b)
    assert run(0x433966, dst, src, trial) == dst
    assert lib.bounded_copy(buf, a, trial) == c.addressof(buf)
    assert buf.raw == u.mem_read(dst, 256)
    assert run(0x43398b, dst, src, 255) == lib.bounded_compare(buf, a, 255) & 0xffffffff
    assert run(0x433cb7, trial) == lib.ascii_lower(trial)
    text = bytes([trial]) + b'  -2345678901234z\0'
    u.mem_write(src, text)
    assert run(0x433a71, src) == lib.decimal_value(text)
print('32768 angle and distance comparisons plus 256 trials per object, string and thread helper passed')

from unicorn.x86_const import UC_X86_REG_GDTR, UC_X86_REG_DS, UC_X86_REG_ES, UC_X86_REG_SS
u.mem_write(0x400008,struct.pack("<Q",0x00cf93000000ffff))
u.reg_write(UC_X86_REG_GDTR,(0,0x400000,15,0))
for reg in (UC_X86_REG_DS,UC_X86_REG_ES,UC_X86_REG_SS): u.reg_write(reg,8)
directory = b'menudata'
u.mem_write(src, directory+b'\0')
for first in range(16):
    for second in range(16):
        out = c.create_string_buffer(100)
        length = lib.alpha_path(out, len(out), directory, first, second)
        assert run(0x433894, first, second, src, dst) == length
        assert out.value+b'\0' == u.mem_read(dst, length+1)
print('256 ALP paths matched')
