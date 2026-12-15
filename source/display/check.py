"""Run display differentials from the original executable."""
import ctypes as c
import hashlib
from pathlib import Path
import random
import struct
import subprocess
import sys
import tempfile

from unicorn import Uc, UC_ARCH_X86, UC_MODE_32, UC_HOOK_CODE
from unicorn.x86_const import (UC_X86_REG_DS, UC_X86_REG_EAX, UC_X86_REG_EIP,
                              UC_X86_REG_ES, UC_X86_REG_ESP, UC_X86_REG_GDTR,
                              UC_X86_REG_SS)

P, U, I = c.c_void_p, c.c_uint, c.c_int
Callback = c.CFUNCTYPE(I, U)
Lock = c.CFUNCTYPE(I, U, U, c.POINTER(P), c.POINTER(U))


class Host(c.Structure):
    _fields_ = [('restore', Callback), ('lock', Lock), ('unlock', Callback),
                ('flip', Callback), ('wait_vblank', Callback)]


def event(name, *args):
    actual.append((name, *args))
    return -1 if name == fail else 0


@Lock
def lock(target, flags, pixels, stride):
    pixels[0] = c.addressof(buffer)
    stride[0] = pitch
    return event('lock', target, flags)


def callback(name):
    return Callback(lambda value: event(name, value))


def store(addr, value):
    machine.mem_write(addr, struct.pack('<I', value))


def word(addr):
    return int.from_bytes(machine.mem_read(addr, 4), 'little')


def hook(machine, address, size, method):
    name, argc = method
    sp = machine.reg_read(UC_X86_REG_ESP)
    obj, *args = [word(sp+4*i) for i in range(1, argc+1)]
    if name in ('flip', 'wait_vblank'):
        assert obj == (front if name == 'flip' else device)
        assert args == ([0, 1] if name == 'flip' else [1, 0])
        expected.append((name, 1))
    else:
        target = [front, back].index(obj)
        if name == 'lock':
            rect, desc, flags, handle = args
            assert rect == handle == 0 and word(desc) == 108
            store(desc+16, pitch)
            store(desc+36, dst)
            expected.append((name, target, flags))
        else:
            assert args == ([0] if name == 'unlock' else [])
            expected.append((name, target))
    machine.reg_write(UC_X86_REG_EAX, -1 if name == fail else 0)


def run(pc):
    store(stack, stop)
    machine.reg_write(UC_X86_REG_ESP, stack)
    machine.emu_start(pc, stop, count=1000000)
    assert machine.reg_read(UC_X86_REG_ESP) == stack + 4
    assert machine.reg_read(UC_X86_REG_EIP) == stop


exe = Path(sys.argv[1]).read_bytes()
assert hashlib.sha256(exe).hexdigest() == 'a938949d705e2e06af80c22bdd76b10b52df811342e5a5b28bc23ba716903850'
here = Path(__file__).resolve().parent
with tempfile.TemporaryDirectory() as tmp:
    so = Path(tmp) / 'display.so'
    subprocess.run(['cc', '-std=c11', '-Wall', '-Wextra', '-Werror', '-O2', '-fPIC',
                    '-shared', 'display.c', '../video.c', '-o', str(so)], cwd=here, check=True)
    lib = c.CDLL(str(so))
lib.display_present.argtypes = [c.POINTER(Host), I, P, U, U, U]
lib.display_rgb.argtypes = [P, U, U, U, P, P]
lib.display_frame.argtypes = [P, U, U, U, P, U]
lib.display_clear.argtypes = [P, U, U]
lib.display_clear.restype = None
lib.display_vblank.argtypes = [c.POINTER(Host)]
host = Host(callback('restore'), lock, callback('unlock'), callback('flip'), callback('wait_vblank'))

machine = Uc(UC_ARCH_X86, UC_MODE_32)
machine.mem_map(0x400000, 0x400000)
machine.mem_write(0x400008, struct.pack('<Q', 0x00cf93000000ffff))
machine.reg_write(UC_X86_REG_GDTR, (0, 0x400000, 15, 0))
for reg in (UC_X86_REG_DS, UC_X86_REG_ES, UC_X86_REG_SS):
    machine.reg_write(reg, 8)
machine.mem_write(0x410000, exe[1024:1024+177152])
src, dst, stack, stop = 0x600000, 0x680000, 0x710000, 0x780000
device, front, back = 0x550000, 0x551000, 0x552000
store(0x4b445c, device)
store(0x4b4464, front)
store(0x4b4468, back)
store(0x5b44a0, src)
for offset, name, argc in [(108, 'restore', 1), (100, 'lock', 5), (128, 'unlock', 2),
                           (44, 'flip', 3), (88, 'wait_vblank', 3)]:
    pc = 0x560000 + offset
    for obj in [front, back, device]:
        store(obj, obj+256)
        store(obj+256+offset, pc)
    machine.mem_write(pc, struct.pack('<BH', 0xc2, argc*4))
    machine.hook_add(UC_HOOK_CODE, hook, (name, argc), pc, pc)

rng = random.Random(240)
actual, expected = [], []
for fail in (None, 'wait_vblank'):
    run(0x416020)
    assert lib.display_vblank(host) == c.c_int(machine.reg_read(UC_X86_REG_EAX)).value
    assert actual == expected

cases = [(640, 480, 480), (320, 240, 240), (320, 240, 200), (320, 200, 200)]
cases += [(rng.randrange(8, 320), 240, 200) for _ in range(16)]
cases += [(rng.randrange(8, 320), 100, 100) for _ in range(16)]
for w, h, out in cases:
    pitch = w + rng.randrange(32)
    source = rng.randbytes(w*h+16)
    initial = rng.randbytes(pitch*out+16)
    buffer = c.create_string_buffer(initial, len(initial))
    store(0x5b447c, h)
    store(0x5b4480, w)
    store(0x5b4484, out)
    machine.mem_write(src, source)
    for fail in (None, 'inactive', 'restore', 'lock', 'unlock', 'flip'):
        active = fail != 'inactive'
        store(0x480328, active)
        actual, expected = [], []
        machine.mem_write(dst, initial)
        buffer.raw = initial
        run(0x414e88)
        result = lib.display_present(host, active, source, w, h, out)
        assert actual == expected
        assert result == int(any(call[0] == 'unlock' for call in expected))
        indexed = machine.mem_read(dst, len(initial))
        assert indexed == buffer.raw
        if fail is None:
            rgb = rng.randbytes(768)
            colors = [rgb[i:i+3] for i in range(0, 768, 3)]
            packed = c.create_string_buffer(w*out*3)
            assert lib.display_rgb(buffer, w, out, pitch, rgb, packed)
            assert packed.raw == b''.join(colors[indexed[y*pitch+x]]
                                           for y in range(out) for x in range(w))
    run(0x414fe4)
    image = c.create_string_buffer(source, len(source))
    lib.display_clear(image, w, out)
    assert machine.mem_read(src, len(source)) == image.raw
    assert not lib.display_frame(image, w, h, out, buffer, w-1)
    assert not lib.display_frame(image, w, out-1, out, buffer, pitch)
print('216 x86 presentations, 36 clears, 2 vblank calls, 36 RGB conversions passed')
