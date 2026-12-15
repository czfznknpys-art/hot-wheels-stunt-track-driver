"""Compare file transfers against the game's Watcom call sites in temporary storage."""
import ctypes as c
import hashlib
import io
from pathlib import Path
import random
import struct
import subprocess
import sys
import tempfile

from unicorn import Uc, UC_ARCH_X86, UC_MODE_32, UC_HOOK_CODE
from unicorn.x86_const import (UC_X86_REG_EAX as A, UC_X86_REG_EDX as D,
                              UC_X86_REG_ECX as C, UC_X86_REG_EBX as B,
                              UC_X86_REG_ESP as SP, UC_X86_REG_EIP as IP)


def read(path):
    if len(sys.argv) == 3:
        return (Path(sys.argv[1]) if path == 'STUNT.EXE' else Path(sys.argv[2]) / path).read_bytes()
    out = io.BytesIO()
    disc.get_file_from_iso_fp(out, iso_path='/SETUP/HOT98/' + path + ';1')
    return out.getvalue()


def put(addr, val):
    machine.mem_write(addr, struct.pack('<I', val))


def string(addr):
    return bytes(machine.mem_read(addr, 32)).split(b'\0')[0].decode()


def crt(machine, pc, size, unused):
    global written
    a, d, b, stream = map(machine.reg_read, (A, D, B, C))
    if pc == 0x42d1c0:
        assert string(a) == 'saves\\' + filename and string(d) == mode
        value = 0 if missing else 77
    elif pc == 0x42d4ab:
        assert a == 77
        value = 0
    else:
        assert (a, d, b, stream) == (base, 1, length, 77)
        if pc == 0x42d2ac:
            assert mode == 'rb'
            machine.mem_write(a, payload[:b])
            value = min(len(payload), b)
        else:
            assert mode == 'wb'
            written = bytes(machine.mem_read(a, b))
            value = b
    trace.append(pc)
    machine.reg_write(A, value)


def run(pc):
    trace.clear()
    put(0x710000, 0x780000)
    machine.reg_write(SP, 0x710000)
    machine.reg_write(A, slot)
    machine.emu_start(pc, 0x780000, count=20000)
    assert machine.reg_read(IP) == 0x780000
    expected = [0x42d1c0]
    if not missing:
        expected += [0x42d2ac if mode == 'rb' else 0x42d9b9, 0x42d4ab]
    assert trace == expected


if len(sys.argv) == 2:
    import pycdlib
    disc = pycdlib.PyCdlib()
    disc.open(sys.argv[1])
elif len(sys.argv) != 3:
    sys.exit('Usage: check.py DISC.iso or check.py STUNT.EXE EXTRACTED_ROOT')

exe = read('STUNT.EXE')
assert hashlib.sha256(exe).hexdigest() == 'a938949d705e2e06af80c22bdd76b10b52df811342e5a5b28bc23ba716903850'
machine = Uc(UC_ARCH_X86, UC_MODE_32)
machine.mem_map(0x400000, 0x400000)
machine.mem_write(0x410000, exe[1024:1024+177152])
machine.mem_write(0x480000, exe[0x6b800:0x74800])
for pc in [0x42d1c0, 0x42d2ac, 0x42d9b9, 0x42d4ab]:
    machine.mem_write(pc, b'\xc3')
    machine.hook_add(UC_HOOK_CODE, crt, begin=pc, end=pc)
put(0x488180, 0x770000)
machine.mem_write(0x770000, b'\xb8'+struct.pack('<I', 0x720000)+b'\xc3')
trace = []
rng = random.Random(98)
here = Path(__file__).resolve().parent
with tempfile.TemporaryDirectory() as temp:
    root = Path(temp)
    so = root / 'saves.so'
    subprocess.run(['cc', '-std=c11', '-Wall', '-Wextra', '-Werror', '-O2', '-fPIC',
                    '-shared', 'persistence.c', '../times.c', '-o', str(so)],
                   cwd=here, check=True)
    lib = c.CDLL(str(so))
    directory = str(root).encode()
    for kind, filename, load_pc, save_pc, base, length in [
        ('switches', 'onoff.dat', 0x41e234, 0x41e1f8, 0x48591c, 28),
        ('wheel', 'wheel.dat', 0x41fc0c, 0x41fbd0, 0x660000, 240),
        ('tracks', 'tracks.dat', 0x41ebdc, 0x41eb8c, 0x660000, 415),
        ('times', 'times.dat', 0x41e180, 0x41e1bc, 0x5f9f30, 480)]:
        sample = read('SAVES/' + filename.upper()) if kind != 'tracks' else rng.randbytes(length)
        assert len(sample) == length
        path = root / filename
        load, save = getattr(lib, 'load_'+kind), getattr(lib, 'save_'+kind)
        args = [c.c_size_t(length)] if kind in ('wheel', 'tracks') else []
        for slot in range(12):
            put(0x486824 + 160*slot, base)
            put(0x486828 + 160*slot, length)
            put(0x48572c, base)
            put(0x485734, length)
            data = sample if slot == 0 else rng.randbytes(length)
            for payload in [None, data[:-1], data+b'x', data]:
                mode = 'rb'
                missing = payload is None
                path.unlink(missing_ok=True)
                if not missing:
                    path.write_bytes(payload)
                initial = rng.randbytes(length)
                machine.mem_write(base, initial)
                buffer = c.create_string_buffer(initial, length)
                run(load_pc)
                assert load(directory, buffer, *args) == int(not missing and len(payload) >= length)
                assert buffer.raw == machine.mem_read(base, length)
            mode = 'wb'
            written = None
            run(save_pc)
            assert save(directory, buffer, *args)
            assert path.read_bytes() == written == data
            c.memset(buffer, 0, length)
            assert load(directory, buffer, *args) and buffer.raw == data
    for i in range(32):
        seed = c.c_uint32(rng.getrandbits(32))
        put(0x72000c, seed.value)
        run(0x41e100)
        assert lib.reset_times(directory, buffer, c.byref(seed))
        assert path.read_bytes() == written == buffer.raw
        assert bytes(seed) == machine.mem_read(0x72000c, 4)
if len(sys.argv) == 2:
    disc.close()
print('192 reads, 48 write/read round trips and 32 default score writes matched x86')
