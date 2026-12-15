"""Compare asset output to isolated STUNT.EXE routines on a supplied retail ISO."""
import ctypes as c
from collections import Counter
from hashlib import sha256
from pathlib import Path
from random import Random
import struct
import subprocess
import sys
import tempfile

import pycdlib
from unicorn import Uc, UC_ARCH_X86, UC_MODE_32, UC_HOOK_CODE
from unicorn.x86_const import (UC_X86_REG_EAX as A, UC_X86_REG_EBX as B,
    UC_X86_REG_ECX as C, UC_X86_REG_EDX as D, UC_X86_REG_ESP as SP, UC_X86_REG_EIP as IP)


class Asset(c.Structure):
    _fields_ = [('data', c.c_char_p), ('size', c.c_size_t)]


class Frame(c.Structure):
    _fields_ = [('data', c.c_void_p), ('size', c.c_size_t)]


class Asp(c.Structure):
    _fields_ = [('file', Asset), ('count', c.c_uint32)]


def read(path):
    with iso.open_file_from_iso(iso_path=path) as f:
        return f.read()


def host(u, address, size, context):
    global pos, heap
    if address == 0x42d840:
        u.reg_write(A, data[pos])
        pos += 1
        return
    a, d, b = map(u.reg_read, (A,D,B))
    result = 0
    if address == 0x42d1c0:
        pos = 0
        result = 0x730000
    elif address == 0x42d61b:
        result = heap
        heap += a
        assert heap < 0xb00000
    elif address == 0x42d74c:
        pos = (0, pos, len(data))[b] + c.c_int32(d).value
    elif address == 0x42dd98:
        result = pos
    elif address == 0x42d2ac:
        block = data[pos:pos+d*b]
        u.mem_write(a, block)
        pos += len(block)
        result = len(block)//d
    elif address == 0x430d58:
        result = len(data)
    elif address == 0x430d9c:
        u.mem_write(d, data)
        result = 1
    u.reg_write(A, result)


def call(pc, a=0x720000, d=0x710000, b=0x710004, cx=0, stop=0x780000):
    global heap
    heap = 0x800000
    for reg, value in zip((A,D,B,C,SP), (a,d,b,cx,0x700000)):
        u.reg_write(reg, value)
    u.mem_write(0x700000, struct.pack('<I', stop))
    u.emu_start(pc, stop, timeout=15000000)
    assert u.reg_read(IP) == stop
    return u.reg_read(A)


def word(address):
    return int.from_bytes(u.mem_read(address,4),'little')


assert __debug__, "Use Python without -O"
iso = pycdlib.PyCdlib()
iso.open(sys.argv[1])
root = '/SETUP/HOT98'
exe = read(root+'/STUNT.EXE;1')
assert sha256(exe).hexdigest() == 'a938949d705e2e06af80c22bdd76b10b52df811342e5a5b28bc23ba716903850'
u = Uc(UC_ARCH_X86, UC_MODE_32)
u.mem_map(0x400000,0x800000)
u.mem_write(0x410000,exe[1024:0x2b800])
u.mem_write(0x440000,exe[0x2b800:0x75400])
for address in (0x42d840,0x42d1c0,0x42d61b,0x42d74c,0x42dd98,0x42d2ac,
                0x42d4ab,0x42dce7,0x430d58,0x430d9c):
    u.mem_write(address,b'\xc3')
    u.hook_add(UC_HOOK_CODE,host,begin=address,end=address)

with tempfile.TemporaryDirectory() as tmp:
    library = tmp+'/assets.so'
    subprocess.run(['cc','-O2','-std=c11','-Wall','-Wextra','-pedantic','-Werror',
                    '-shared','-fPIC',str(Path(__file__).with_name('assets.c')),'-o',library],check=True)
    lib = c.CDLL(library)

ptr, size, uint = c.c_void_p, c.c_size_t, c.c_uint32
lib.asp_open.argtypes = [Asset,ptr]
lib.asp_frame.argtypes = [ptr,uint,ptr]
lib.asset_palette.argtypes = [Asset,uint,uint,ptr,size]
lib.asset_alf.argtypes = [Asset,ptr,size]
lib.asset_scn.argtypes = [Asset,ptr]
lib.asset_pcx.argtypes = lib.texture_bmp.argtypes = [Asset,ptr,size,ptr]
lib.texture_palette.argtypes = [Asset,ptr]
lib.texture_nearest.argtypes = [c.c_uint8]*3 + [ptr]
lib.model_faces.argtypes = [Asset,ptr,size,ptr]
lib.texture_nearest.restype = c.c_uint8
buf = c.create_string_buffer(1<<20)
dims = (c.c_uint32*2)()
rgb = c.create_string_buffer(768)
count = Counter()
rng = Random(30)
for folder, _, files in iso.walk(iso_path=root):
    for name in files:
        ext = name.split('.')[-1].split(';')[0]
        if ext not in ('PCX','MAP','ASP','SCN','BMP','ALF','MMD'):
            continue
        data = read(folder+'/'+name)
        file = Asset(data,len(data))
        if ext == 'ASP':
            archive = Asp()
            assert lib.asp_open(file,c.byref(archive)), name
            addr = call(0x4157e8)
            n = archive.count
            assert addr and word(0x710000)==n
            offsets = [word(addr+4*i) for i in range(n)] + [addr+len(data)-772]
            assert offsets[0] == addr+4*n
            for i in range(n):
                frame = Frame()
                assert lib.asp_frame(c.byref(archive),i,c.byref(frame))
                assert frame.size == offsets[i+1]-offsets[i]
                assert c.string_at(frame.data,frame.size) == u.mem_read(offsets[i], frame.size)
                count['slots'] += 1
                if not frame.size:
                    count['empty'] += 1
            assert not lib.asp_frame(c.byref(archive),n,c.byref(frame))
        if ext in ('PCX','MAP'):
            assert lib.asset_pcx(file,buf,len(buf),dims),name
            addr = call(0x411000)
            assert addr and tuple(dims)==(word(0x710000),word(0x710004))
            length = dims[0]*dims[1]
            assert buf[:length] == u.mem_read(addr,length)
            assert not lib.asset_pcx(file,buf,length-1,dims)
            count['pixels'] += length
        if ext in ('PCX','MAP','ASP'):
            for first, n in ((17,23),(0,256)):
                assert lib.asset_palette(file,first,n,rgb,len(rgb))
                assert call(0x415598,b=first,cx=n)==1
                assert rgb[:3*n]==u.mem_read(0x710000,3*n)
                count['palette reads'] += 1
        if ext=='BMP':
            if int.from_bytes(data[18:22],'little')==256:
                assert lib.texture_bmp(file,buf,len(buf),dims),name
                addr = call(0x430c20)
                length = word(0x710000)
                assert length == dims[0]*dims[1]
                assert buf[:length] == u.mem_read(addr,length)
                count['textures'] += 1
            assert lib.texture_palette(file,rgb)
            call(0x430cf4)
            assert rgb.raw == u.mem_read(0x710000,768)
            for _ in range(16):
                color = [rng.randrange(64) for j in range(3)]
                assert lib.texture_nearest(*color,rgb)==(call(0x430eb4,*color,0x710000)&255)
                count['nearest'] += 1
        if ext=='ALF':
            assert lib.asset_alf(file,buf,len(buf))
            assert call(0x4154c4)==1 and buf.raw==u.mem_read(0x4b4478,1<<20)
        if ext=='MMD':
            n = int.from_bytes(data[:4], 'little')
            assert len(data) == 128*n+8 and 48*n <= len(buf)
            actual = c.c_uint32()
            assert lib.model_faces(file,buf,n,c.byref(actual)) and actual.value==n
            u.mem_write(0x800000,data)
            u.mem_write(0x5fd660,struct.pack('<I',0x800000))
            u.mem_write(0x700308,bytes(4))
            call(0x430999,b=0,stop=0x430abf)
            for i in range(n):
                assert buf[48*i:48*i+48] == u.mem_read(0x800006+i*128,48)
            count['faces'] += n
        if ext=='SCN':
            offsets = (c.c_uint32*2048)()
            assert lib.asset_scn(file,offsets)
            call(0x41c450,stop=0x41c4a4)
            assert tuple(offsets)==struct.unpack('<2048I',u.mem_read(0x490014,8192))
            jam = read(folder+'/GARG.JAM;1')
            pos = 16
            frames = []
            while pos < len(jam):
                kind, mode, length, unpacked = struct.unpack_from('<4I',jam,pos)
                assert length >= 16
                if kind == 0:
                    frames.append(pos)
                pos += length
            assert pos == len(jam) and frames == offsets[:len(frames)]
            count['cached offsets'] = len(frames)
        count[ext] += 1
iso.close()
print(dict(count))
