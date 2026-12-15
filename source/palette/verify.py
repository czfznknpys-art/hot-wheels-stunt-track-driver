"""Differential palette tests. Supply the original ISO as argument one."""
import ctypes as c
import hashlib
import io
from pathlib import Path
import struct
import subprocess
import sys
import tempfile

import pycdlib
from unicorn import Uc, UC_ARCH_X86, UC_MODE_32, UC_HOOK_CODE
from unicorn.x86_const import UC_X86_REG_EAX as AX, UC_X86_REG_EDX as DX
from unicorn.x86_const import UC_X86_REG_EBX as BX, UC_X86_REG_ESP as SP, UC_X86_REG_EIP as IP

P, U = c.c_void_p, c.c_uint
Create = c.CFUNCTYPE(c.c_int, U, P, c.POINTER(P))
Attach = c.CFUNCTYPE(c.c_int, P)
Set = c.CFUNCTYPE(c.c_int, P, U, U, U, P)
Release = c.CFUNCTYPE(None, P)


class Display(c.Structure):
    _fields_ = [('handle', P), ('create', Create), ('attach', Attach),
                ('set', Set), ('release', Release), ('cache', c.c_ubyte * 1024)]


class Asset(c.Structure):
    _fields_ = [('data', c.c_char_p), ('size', c.c_size_t)]


def read(path):
    out = io.BytesIO()
    disc.get_file_from_iso_fp(out, iso_path=path)
    return out.getvalue()


def store(where, value):
    emu.mem_write(where, struct.pack('<I', value))


def word(where):
    return int.from_bytes(emu.mem_read(where, 4), 'little')


def host(emu, pc, size, data):
    global pos
    a, d, b = map(emu.reg_read, (AX, DX, BX))
    rv = 0
    if pc == 0x42d1c0:
        rv = int(file is not None)
    elif pc == 0x42d74c:
        assert d == 0xfffffd00 and b == 2
        pos = len(file) - 768
        rv = int(pos < 0)
    elif pc == 0x42d840:
        rv = file[pos]
        pos += 1
    elif pc == 0x42d61b:
        assert a == 0x408
        rv = cache
    elif pc == 0x42d2ac:
        assert a == 0x4b4478 and b == 1048576 and d == 1
        emu.mem_write(a, file[:b])
        rv = min(len(file), b)
    elif pc != 0x42d4ab:
        args = [word(emu.reg_read(SP)+i*4) for i in range(1, 6)]
        receiver = args[0]
        if pc == create:
            assert receiver == device and args[3:] == [0x4b4474, 0]
            store(args[3], handle)
            expected.append(('create', args[1], bytes(emu.mem_read(args[2], 1024))))
            rv = int(fail == 'create')
        elif pc == attach:
            assert receiver == front
            expected.append(('attach', args[1]))
            rv = int(fail == 'attach')
        elif pc == update:
            expected.append(('set', *args[:4], bytes(emu.mem_read(args[4], 1024))))
            rv = int(fail == 'set')
        else:
            expected.append(('release', receiver))
    emu.reg_write(AX, rv)


@Create
def new(flags, entries, out):
    actual.append(('create', flags, c.string_at(entries, 1024)))
    out[0] = handle
    return int(fail == 'create')


@Attach
def bind(obj):
    actual.append(('attach', obj))
    return int(fail == 'attach')


@Set
def write(obj, flags, start, count, entries):
    actual.append(('set', obj, flags, start, count, c.string_at(entries, 1024)))
    return int(fail == 'set')


@Release
def close(obj):
    actual.append(('release', obj))


def invoke(pc):
    store(stack, stop)
    emu.reg_write(SP, stack)
    emu.reg_write(AX, 0x601000)
    emu.emu_start(pc, stop, count=50000)
    assert emu.reg_read(IP) == stop and emu.reg_read(SP) == stack+4
    return emu.reg_read(AX)


def check(data, existing=False, error=None, black=False):
    global file, expected, actual, fail
    file, expected, actual, fail = data, [], [], error
    initial = handle if existing else 0
    display = Display(initial, new, bind, write, close)
    store(0x4b4474, initial)
    store(0x4b4450, cache if existing else 0)
    emu.mem_write(cache, bytes(1032))
    if black:
        result = lib.palette_black(c.byref(display))
    else:
        result = lib.palette_load(c.byref(display), Asset(file, len(file or b'')))
    assert invoke(0x415694 if black else 0x4156c8) == result
    assert actual == expected
    assert (display.handle or 0) == word(0x4b4474)
    assert bytes(display.cache) == emu.mem_read(cache+4, 1024)


here = Path(__file__).resolve().parent
with tempfile.TemporaryDirectory() as tmp:
    so = Path(tmp) / 'test.so'
    subprocess.run(['cc', '-std=c11', '-O2', '-Wall', '-Wextra', '-Werror', '-fPIC',
                    '-shared', 'palette.c', '../video.c', '../assets/assets.c', '-o', str(so)],
                   cwd=here, check=True)
    lib = c.CDLL(str(so))
    lib.palette_black.argtypes = [c.POINTER(Display)]
    lib.palette_load.argtypes = [c.POINTER(Display), Asset]
    lib.asset_alf.argtypes = [Asset, P, c.c_size_t]

disc = pycdlib.PyCdlib()
disc.open(sys.argv[1])
exe = read('/SETUP/HOT98/STUNT.EXE;1')
assert hashlib.sha256(exe).hexdigest() == 'a938949d705e2e06af80c22bdd76b10b52df811342e5a5b28bc23ba716903850'
emu = Uc(UC_ARCH_X86, UC_MODE_32)
emu.mem_map(0x400000, 0x400000)
emu.mem_write(0x410000, exe[1024:1024+177152])
device, front, handle, cache, stack, stop = 0x610000, 0x611000, 0x612000, 0x620000, 0x710000, 0x780000
create, attach, update, release = 0x630000, 0x630100, 0x630200, 0x630300
store(0x4b4460, device)
store(0x4b4464, front)
for obj, offset, pc, argc in [(device, 20, create, 5), (front, 124, attach, 2),
                              (handle, 24, update, 5), (handle, 8, release, 1)]:
    store(obj, obj+256)
    store(obj+256+offset, pc)
    emu.mem_write(pc, struct.pack('<BH', 0xc2, argc*4))
    emu.hook_add(UC_HOOK_CODE, host, begin=pc, end=pc)
for pc in (0x42d1c0, 0x42d74c, 0x42d840, 0x42d4ab, 0x42d61b, 0x42d2ac):
    emu.mem_write(pc, b'\xc3')
    emu.hook_add(UC_HOOK_CODE, host, begin=pc, end=pc)

file = read('/SETUP/HOT98/MENUDATA/GARAGE.ALF;1')
table = c.create_string_buffer(1048576)
assert lib.asset_alf(Asset(file, len(file)), table, len(table)) == invoke(0x4154c4) == 1
assert table.raw == emu.mem_read(0x4b4478, len(table))
n = 0
for path, _, names in disc.walk(iso_path='/'):
    for name in names:
        if name.endswith('.ASP;1'):
            check(read(path + '/' + name), bool(n % 2))
            n += 1
disc.close()
assert n == 58
for error in [None, 'create', 'attach', 'set']:
    check(bytes(range(256))*3, error=error)
    check(None, error=error, black=True)
check(None, existing=True, black=True)
check(None)
check(bytes(767))
print('Passed GARAGE.ALF, 58 ASP palettes and 11 lifecycle and failure checks')
