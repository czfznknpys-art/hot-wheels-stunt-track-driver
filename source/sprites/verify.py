"""Compare portable ASP rendering with STUNT.EXE on a local disc image."""
import ctypes as c
import hashlib
import io
from pathlib import Path
import random
import struct
import subprocess
import sys
import tempfile

import pycdlib
from unicorn import Uc, UC_ARCH_X86, UC_MODE_32
from unicorn.x86_const import UC_X86_REG_ESP, UC_X86_REG_EIP


class Surface(c.Structure):
    _fields_ = [('pixels', c.c_void_p), ('length', c.c_size_t)] + [
        (i, c.c_int32) for i in ('pitch', 'left', 'right', 'top', 'bottom')
    ] + [('blend', c.c_void_p)]


def read(path):
    stream = io.BytesIO()
    disc.get_file_from_iso_fp(stream, iso_path=path)
    return stream.getvalue()


def words(*args):
    return struct.pack(f'<{len(args)}I', *(v & 0xffffffff for v in args))


def compare(name, frame, mode, opacity, clipped, position=(5, 6)):
    flags, ox, oy, w, h = struct.unpack_from('<Iiiii', frame)
    assert w < pitch - 12 and h < lines - 12
    x, y = position
    left, right, top, bottom = 3, pitch - 4, 4, lines - 5
    if clipped:
        left = x + rng.randrange(w)
        top = y + rng.randrange(h)
        right = rng.randrange(left, x+w)
        bottom = rng.randrange(top, y+h)
    color, preserve = rng.randrange(256), rng.randrange(256)
    if mode == 2:
        for row in range(h):
            start, = struct.unpack_from('<I', frame, 20 + 4*row)
            if frame[start + 1]:
                preserve = frame[start + 2]
                break

    surface = Surface(c.addressof(pixels), len(initial), pitch, left, right,
                      top, bottom, c.addressof(table))
    x, y = x - ox, y - oy
    pixels.raw = initial
    assert draw(c.byref(surface), frame, len(frame), x, y, mode, opacity, color, preserve), name

    machine.mem_write(0x5b4490, words(left, right, top, bottom))
    machine.mem_write(src, frame)
    machine.mem_write(dst, initial)
    args = ([opacity], [opacity, color], [color, preserve])[mode]
    machine.mem_write(sp, words(stop, x, y, *args, src, dst))
    machine.reg_write(UC_X86_REG_ESP, sp)
    pc = [0x410544, 0x410a98, 0x410dac][mode]
    machine.emu_start(pc, stop, count=5000000)
    assert machine.reg_read(UC_X86_REG_EIP) == stop
    assert machine.reg_read(UC_X86_REG_ESP) == sp + 4
    expected = machine.mem_read(dst, len(initial))
    actual = pixels.raw
    if expected != actual:
        i = next(i for i in range(len(initial)) if expected[i] != actual[i])
        raise AssertionError((name, hex(pc), args, flags, w, h, left, right,
                              top, bottom, i % pitch, i // pitch, expected[i], actual[i]))
    totals[mode] += 1


with tempfile.TemporaryDirectory() as tmp:
    so = Path(tmp) / 'sprite.so'
    subprocess.run(['cc', '-std=c11', '-O2', '-shared', '-fPIC', '-Wall', '-Wextra',
                    '-Werror', str(Path(__file__).with_name('sprite.c')), '-o', str(so)],
                   check=True)
    draw = c.CDLL(str(so)).asp_draw
    draw.argtypes = [c.POINTER(Surface), c.c_void_p, c.c_size_t, c.c_int32, c.c_int32,
                     c.c_int, c.c_uint8, c.c_uint8, c.c_uint8]

disc = pycdlib.PyCdlib()
disc.open(sys.argv[1])
exe = read('/SETUP/HOT98/STUNT.EXE;1')
assert hashlib.sha256(exe).hexdigest() == 'a938949d705e2e06af80c22bdd76b10b52df811342e5a5b28bc23ba716903850'
blend = read('/SETUP/HOT98/MENUDATA/GARAGE.ALF;1')
assert len(blend) == 1 << 20
table = c.create_string_buffer(blend)
machine = Uc(UC_ARCH_X86, UC_MODE_32)
machine.mem_map(0x400000, 0x400000)
machine.mem_write(0x410000, exe[1024:1024+177152])
machine.mem_write(0x480040, exe[0x6b840:0x6b940])
machine.mem_write(0x4b4478, blend)
src, dst, sp, stop = 0x600000, 0x680000, 0x710000, 0x780000
pitch, lines = 400, 350
machine.mem_write(0x5b4478, words(pitch))
rng = random.Random(123)
initial = rng.randbytes(pitch * lines)
pixels = c.create_string_buffer(initial, len(initial))
totals = [0, 0, 0]
archives = empty = frames = alpha = 0
for path, _, files in disc.walk(iso_path='/'):
    for filename in files:
        if not filename.endswith('.ASP;1'):
            continue
        archives += 1
        data = read(path + '/' + filename)
        count, = struct.unpack_from('<I', data)
        offsets = (*struct.unpack_from(f'<{count}I', data, 4), len(data)-768)
        for i, (start, end) in enumerate(zip(offsets, offsets[1:])):
            if start == len(data)-768:
                empty += 1
                continue
            name = (filename, i)
            frame = data[start:end]
            frames += 1
            alpha += frame[0] & 1
            for clipped in [False, True]:
                compare(name, frame, 0, 15, clipped)
                compare(name, frame, 0, frames % 15, clipped)
                compare(name, frame, 1, frames % 16, clipped)
                if not frame[0] & 1:
                    compare(name, frame, 2, 15, clipped)
disc.close()
print(archives, 'archives,', frames, 'frames,', alpha, 'with alpha,', empty, 'empty slots')
assert (archives, frames, alpha, empty) == (58, 969, 94, 625)
print('Original frames by mode', totals)

# A synthetic lookup makes every alpha level distinct even if the palette does not.
table.raw = b''.join(bytes([i]) * 65536 for i in range(16)) + b'\0'
machine.mem_write(0x4b4478, table.raw[:-1])
ramp = words(1, -4, 7, 16, 1, 24) + bytes([0, 16])
ramp += b''.join(bytes([13, i]) for i in range(16)) + bytes(2)
for opacity in range(16):
    for mode in (0, 1):
        compare('alpha ramp', ramp, mode, opacity, False)

# Include full rejection, each edge clipped separately, and a one-pixel overlap.
plain = words(0, 2, -1, 16, 1, 24) + bytes([1, 4, 1, 2, 3, 4, 9, 2, 3, 1, 0, 0])
for frame in [plain, ramp]:
    for position in [(-80, 6), (500, 6), (5, -2), (5, 400), (-12, 4), (396, 345)]:
        for mode, opacity in [(0, 255), (1, 12), (0, 3), (2, 15)]:
            if frame == ramp and mode == 2:
                continue
            compare('edges', frame, mode, opacity, False, position)
print('Passed', sum(totals), 'full framebuffer comparisons', totals)

# Invalid data is tested only on the bounded C API.
surface = Surface(c.addressof(pixels), len(initial), pitch, 0, pitch-1, 0, lines-1,
                  c.addressof(table))
for size in range(len(ramp)):
    assert not draw(c.byref(surface), ramp, size, 5, 6, 0, 15, 0, 0)
for offset, value in [(20, 0xff), (25, 17), (27, 16)]:
    bad = ramp[:offset] + bytes([value]) + ramp[offset + 1:]
    assert not draw(c.byref(surface), bad, len(bad), 5, 6, 0, 15, 0, 0)
assert not draw(c.byref(surface), ramp, len(ramp), 5, 6, 2, 15, 0, 0)
print('Passed truncation and invalid input checks')
