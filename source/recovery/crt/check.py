"""Differential tests for the Watcom runtime subset."""
import ctypes as c
import hashlib
from pathlib import Path
import random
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
    so = Path(tmp) / 'primitives.so'
    subprocess.run(['cc', '-O2', '-std=c11', '-Wall', '-Wextra', '-pedantic', '-Werror',
                    '-shared', '-fPIC', 'primitives.c', 'arena.c', 'descriptors.c', 'streams.c', 'services.c', 'format.c', '-lm', '-o', str(so)], cwd=here, check=True)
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


lib.crt_move.restype = lib.crt_fill_bytes.restype = lib.crt_fill_words.restype = lib.crt_format_flags.restype = c.c_void_p
lib.crt_elapsed.restype = c.c_uint32
from unicorn.x86_const import UC_X86_REG_GDTR, UC_X86_REG_DS, UC_X86_REG_ES, UC_X86_REG_SS
u.mem_write(0x400008,struct.pack("<Q",0x00cf93000000ffff))
u.reg_write(UC_X86_REG_GDTR,(0,0x400000,15,0))
for reg in (UC_X86_REG_DS,UC_X86_REG_ES,UC_X86_REG_SS): u.reg_write(reg,8)
for trial in range(256):
    data = rng.randbytes(512)
    n = trial
    p,q = rng.randrange(128),rng.randrange(128)
    block = c.create_string_buffer(data, 512)
    base = c.addressof(block)
    u.mem_write(src, data)
    assert lib.crt_move(c.byref(block,p),c.byref(block,q),n)-base == run(0x433bd2,src+p,src+q,n)-src
    assert block.raw == u.mem_read(src,512)
    run(0x435a19,0,0,0,0,src+q,src+p,n)
    lib.crt_copy_forward(c.byref(block,q),c.byref(block,p),n)
    assert block.raw == u.mem_read(src,512)
    for pc,fn,count in [(0x4354e7,lib.crt_fill_words,n//4),(0x4354b0,lib.crt_fill_bytes,n)]:
        pattern = rng.getrandbits(32)
        assert fn(c.byref(block,p),pattern,count)-base == run(pc,src+p,pattern,0,count)-src
        assert block.raw == u.mem_read(src,512)
    block[400:404] = bytes(4)
    u.mem_write(src,block.raw)
    assert run(0x434de4,src,8,n) == lib.crt_narrow_length(block,n)
    assert run(0x434e08,src,8,n) == lib.crt_wide_length(block,n)
    run(0x43546e,src)
    lib.crt_upper(block)
    assert block.raw == u.mem_read(src,512)
    minimum = rng.getrandbits(32)
    size = c.c_uint32(rng.getrandbits(32) if trial%2 else 0xffffffff-trial)
    u.mem_write(0x48834c,words(minimum))
    u.mem_write(src,bytes(size))
    assert run(0x434716,src)==lib.crt_heap_extent(c.byref(size),minimum)
    assert bytes(size)==u.mem_read(src,4)
    v = rng.getrandbits(32)
    width = rng.randint(8,16)
    run(0x434e2b,v,dst,width)
    lib.crt_hex(v,block,width)
    assert block.raw[:width+1] == u.mem_read(dst,width+1)
    precision = c.c_int(trial%10-1)
    u.mem_write(src+8,bytes(precision))
    run(0x434e89,dst,v,src)
    lib.crt_fixed(block,v,c.byref(precision))
    assert bytes(precision)==u.mem_read(src+8,4)
    assert block.value+b'\0' == u.mem_read(dst,len(block.value)+1)
    fmt = bytes(rng.choices(b'-#+ 0',k=trial%12))+b'd'
    s = c.create_string_buffer(fmt)
    f,pad = c.c_uint8(),c.c_char(b' ')
    u.mem_write(src,s.raw)
    u.mem_write(dst+22,b' ')
    assert run(0x434d85,src,dst)-src == lib.crt_format_flags(s,c.byref(f),c.byref(pad))-c.addressof(s)
    assert bytes(f)==u.mem_read(dst+20,1) and bytes(pad)==u.mem_read(dst+22,1)
    start = c.c_uint64()
    total = c.c_uint64(rng.getrandbits(64))
    u.mem_write(dst,bytes(total))
    for pc in (0x435564,0x435572):
        ticks = c.c_uint64(rng.getrandbits(64))
        low = run(pc,ticks.value,ticks.value>>32,0,0,src,dst)
        if pc == 0x435564:
            lib.crt_stamp(ticks,c.byref(start))
            assert bytes(start) == u.mem_read(src,8)
        else:
            assert low == lib.crt_elapsed(ticks,c.byref(start),c.byref(total))
            assert bytes(total)==u.mem_read(dst,8)
    matrix = (c.c_float*9)(*(rng.randint(-500,500)/256 for i in range(9)))
    u.mem_write(src,bytes(matrix))
    ints = (c.c_int*3)(*(rng.randint(-5000,5000) for i in range(3)))
    floats = (c.c_float*3)(*(v/64 for v in ints))
    u.mem_write(dst,bytes(ints))
    run(0x4355af,0,0,0,0,src,dst,dst+4,dst+8)
    lib.crt_rotate_int(matrix,*(c.byref(ints,i*4) for i in range(3)))
    assert bytes(ints)==u.mem_read(dst,12)
    u.mem_write(dst,bytes(floats))
    run(0x435669,0,0,0,0,src,0,0,dst)
    lib.crt_rotate_float(matrix,floats)
    assert bytes(floats)==u.mem_read(dst,12)
print('256 trials each of 15 runtime and matrix routines passed')
# Map the same arena offsets in both processes. Compare even stale links inside
# allocated blocks, the free list, size estimates and every sentinel.
heap = 0x10000
u.mem_map(heap,0x4000)
store = c.create_string_buffer(heap + 0x4000)
head = c.c_uint32()
u.mem_write(0x487ee0,words(0))
for base in [heap+8192,heap,heap+4096]:
    u.mem_write(base,words(4092))
    store[base:base+4]=words(4092)
    pos=lib.crt_arena_link(store,c.byref(head),base)
    assert pos==run(0x434601,base)
    assert bytes(head)==u.mem_read(0x487ee0,4)
    assert store[heap:heap+12288]==u.mem_read(heap,12288)
    for offset,value in [(pos,4049),(base+20,-1),(base+24,1)]:
        u.mem_write(offset,words(value))
        store[offset:offset+4]=words(value)
    live=[pos+4]
    for i in range(1000):
        if i==0 or (live and rng.randrange(100)<45):
            ptr=live.pop(rng.randrange(len(live)))
            run(0x4344f6,ptr,8,base)
            lib.crt_arena_release(store,base,ptr)
        else:
            n=rng.randrange(500)
            ptr=lib.crt_arena_take(store,base,n)
            assert ptr==run(0x43444e,n,8,base)
            if ptr: live.append(ptr)
        assert store[base:base+4096]==u.mem_read(base,4096), (base,i)
print('Three ordered arena links and 3000 allocation/release comparisons passed')

from unicorn.x86_const import UC_X86_REG_FPSW, UC_X86_REG_FPTAG
previous_cpu=u.context_save()
previous_slot=bytes(u.mem_read(0x601b1c,4))
lib.crt_single_precision.restype=c.c_uint32
for i in range(256):
    saved=c.c_uint32(i*0x01010101)
    u.mem_write(0x601b1c,words(saved.value))
    u.reg_write(CW,0x37f)
    u.reg_write(UC_X86_REG_FPSW,(i&7)<<11)
    u.reg_write(UC_X86_REG_FPTAG,0)
    fpu=(c.c_uint16*3)(0x37f,(i&7)<<11,0)
    assert run(0x435589)==lib.crt_single_precision(fpu,c.byref(saved))
    assert u.mem_read(0x601b1c,4)==words(saved.value)
    assert list(fpu)==[u.reg_read(reg) for reg in (CW,UC_X86_REG_FPSW,UC_X86_REG_FPTAG)]
u.context_restore(previous_cpu)
u.mem_write(0x601b1c,previous_slot)
print("256 x87 initialization, tag, status, precision and saved slot checks passed")

from startup_checks import Retail, startup, open_tests
retail = Retail(u,run)
startup(retail,lib)
open_tests(retail,lib)
from format_checks import check_output, check_input, check_wide
check_output(retail,lib)
check_input(retail,lib)
check_wide(retail,lib)
