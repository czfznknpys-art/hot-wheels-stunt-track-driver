"""Run with STUNT.EXE as argument. Compare the dispatcher, stubbing direct calls."""
import ctypes as C
import hashlib
from pathlib import Path
import struct
import subprocess
import sys
import tempfile

from unicorn import Uc, UC_ARCH_X86, UC_MODE_32, UC_HOOK_CODE
from unicorn.x86_const import (UC_X86_REG_ESP as SP, UC_X86_REG_EAX as A,
    UC_X86_REG_EBX as B, UC_X86_REG_ECX as CX, UC_X86_REG_EDX as D, UC_X86_REG_EIP as IP)

U, P = C.c_uint32, C.c_void_p
Call = C.CFUNCTYPE(C.c_size_t, P, C.c_int, *([C.c_size_t]*4))

def fields(names, tp=U):
    return [(key, tp) for key in names.split()]

class Object(C.Structure):
    _fields_ = [('frames', P)] + fields('x y initial current')

class Scene(C.Structure):
    _fields_ = fields('background kind width height') + [('objects', P)] + fields('count palette duration counter')

state = dict(active=0x5f9c8c, framebuffer=0x5b44a0, blocked=0x5f9bf8, pressed=0x5f9c4c,
             selected=0x5f9c54, wheel_count=0x485730, pending=0x485444, wheel_bytes=0x485734,
             start=0x48111c, running=0x5f9c84, cue=0x5f9c48, effect=0x5f9f28, busy=0x5f9c7c,
             progress=0x485430, animation_count=0x5f9bd4, audio_a=0x5f725c, audio_b=0x5f7260,
             audio_time=0x5f74cc, reset_two=0x485924, reset_five=0x485930, track=0x485448,
             playing=0x5f9c80)

class Menu(C.Structure):
    _fields_ = (fields('scenes wheels animations icons wheel_frames', P) +
                [('video_dir', C.c_char_p), ('user', P), ('call', Call)] +
                [(key, U) for key in state])

if not __debug__:
    raise SystemExit("Assertions must be enabled")
exe = Path(sys.argv[1]).read_bytes()
assert hashlib.sha256(exe).hexdigest() == 'a938949d705e2e06af80c22bdd76b10b52df811342e5a5b28bc23ba716903850'
u = Uc(UC_ARCH_X86, UC_MODE_32)
u.mem_map(0x400000, 0x400000)
u.mem_write(0x410000, exe[1024:1024+177152])
u.mem_write(0x440000, exe[0x2b800:0x75400])

def put(a, n):
    u.mem_write(a, struct.pack('<I', n & 0xffffffff))

def get(a):
    return struct.unpack('<I', u.mem_read(a, 4))[0]

def string(a):
    return bytes(u.mem_read(a, 256)).split(b'\0')[0]

sites = [0x4103dc, 0x4214a0, 0x420e7c, 0x420da4, 0x422278, 0x41f584, 0x4212e8,
         0x421740, 0x421cc8, 0x421b40, 0x417b68, 0x42189c, 0x410544,
         0x4205ec, 0x760000, 0x426534, 0x426620, 0x4266b0, 0x42dce7,
         0x42d1c0, 0x42d9b9, 0x42d4ab, 0x420acc, 0x42dd80, 0x415694, 0x414e88,
         0x413d44, 0x41a920, 0x415fcc, 0x416034, 0x41a644, 0x41b7ac]

def result(cmd):
    if cmd == 14:
        return next(ticks)
    return {8:hit, 19:stream, 28:12543}.get(cmd, 0)

def hook(cpu, addr, size, cmd):
    r = cpu.reg_read
    sp = r(SP)
    args = []
    if cmd == 0:
        assert get(sp+4) == get(sp+8) == 0
        args = [get(sp+i) for i in (12,16,20,24)]
    elif cmd == 12:
        assert get(sp+12) == 15
        args = [get(sp+i) for i in (4,8,16,20)]
    elif cmd in (7,9,10,11,18,21,27,29):
        args = [r(A)]
        if cmd == 10:
            assert r(D) == r(B) == r(CX) == get(sp+4) == get(sp+8) == 0
    elif cmd in (19,26):
        args = [string(r(A)), string(r(D))]
    elif cmd == 20:
        args = [bytes(u.mem_read(r(A), r(B))), r(D), r(B), r(CX)]
    elif cmd == 23:
        args = [r(A),r(D),r(B)]
    elif cmd == 30:
        args = [r(A),r(D)]
    if cmd == 2 and change:
        put(state['active'], 1)
    trace.append((cmd, *args, *([0]*(4-len(args))), get(state['audio_time'])))
    if cmd in (8,14,19,28):
        cpu.reg_write(A, result(cmd))

@Call
def service(ctx, cmd, a,b,c,d):
    if cmd in (19,26):
        a,b = C.string_at(a), C.string_at(b)
    if cmd == 20:
        a = C.string_at(a,c)
    if cmd == 2 and change:
        menu.active = 1
    trace.append((cmd,a,b,c,d,menu.audio_time))
    return result(cmd)

put(0x6a0108, 0x760000)
for cmd, addr in enumerate(sites):
    u.mem_write(addr, b'\xc2\x08\x00' if cmd == 10 else b'\xc3')
    u.hook_add(UC_HOOK_CODE, hook, cmd, begin=addr, end=addr)

def test(kind, i, wheel_data=None):
    global ticks, trace, hit, stream, change, menu
    change = i & 32
    hit = -1 if i & 4 else 2
    stream = 0x650000 if i & 8 else 0
    times = [(100,101), (100,3499), (100,3500), (5999,6000),
             (6000,6001), (6001,6002), (100,0xffffffff), (0xffffffff,0)][i % 8]
    frames = (U*4)(11,22,33,44)
    wheels = (U*15)(5,6,1,2,0, 7,8,0,1,0, 9,10,1,3,0)
    if wheel_data is not None:
        wheels = (U*60)(*struct.unpack('<60I',wheel_data))
        frames = (U*12)(*range(100,112))
    animations = (U*12)(*range(12))
    objects = (Object*6)()
    scenes = (Scene*2)()
    scenes[0] = Scene(238 if i&1 else 0, kind, 640,480,C.addressof(objects),
                      6 if i&2 else 0, 57,5000,0xffffffff)
    scenes[1].counter = 11
    menu = Menu(C.addressof(scenes), C.addressof(wheels), C.addressof(animations),
                C.addressof(frames) if i&8 else None, C.addressof(frames), b'game', None, service,
                0, 0x610000 if i&2 else 0, i&4, i&1, 0, 3 if i&32 else 0, 1,60,
                1000, i&16,i&8, 573,1, 7 if i&4 else 6, 6 if i&32 else 0,
                i&1,i&2,80,i&8,i&16,42,0)
    if wheel_data is not None:
        menu.wheel_count,menu.wheel_bytes,menu.pending = 12,len(wheel_data),i%12
    for key, addr in state.items():
        put(addr, getattr(menu,key))
    for j,o in enumerate(objects):
        o.frames,o.x,o.y,o.initial,o.current = C.addressof(frames),j*11,100-j,2,j%4
        for offset,value in zip([32,40,44,56,60],[0x660000,o.x,o.y,o.initial,o.current]):
            put(0x670000+88*j+offset,value)
        put(0x485870+24*j, 2*j)
        put(0x485874+24*j, 2*j+1)
    s = scenes[0]
    for offset,value in zip([0,4,16,20,24,32,36,44,56,216],
                            [s.background,kind,640,480,0x670000,s.count,57,5000,s.counter,11]):
        put(0x48680c+offset,value)
    put(0x48572c,0x680000)
    put(0x485724,0x660000)
    put(0x5f9f1c,0x660000 if menu.icons else 0)
    u.mem_write(0x680000,bytes(wheels))
    u.mem_write(0x660000,bytes(frames))
    u.mem_write(0x5f9cf4,b'game\0')
    put(0x710000,0x780000)
    u.reg_write(SP,0x710000)
    ticks,trace = iter(times),[]
    u.emu_start(0x41fc68,0x780000,count=5000)
    assert u.reg_read(IP) == 0x780000 and u.reg_read(SP) == 0x710004
    expected = trace
    ticks,trace = iter(times),[]
    lib.dispatch_frame(C.byref(menu))
    assert trace == expected,(kind,i,trace,expected)
    for key, addr in state.items():
        assert getattr(menu,key) == get(addr),(kind,i,key,getattr(menu,key),get(addr))
    assert bytes(wheels) == u.mem_read(0x680000,C.sizeof(wheels))
    for j,o in enumerate(objects):
        assert o.initial == get(0x670000+88*j+56) and o.current == get(0x670000+88*j+60)
        for k in range(2):
            assert animations[2*j+k] == get(0x485870+24*j+4*k)
    for j,s in enumerate(scenes):
        assert s.counter == get(0x486844+160*j)

with tempfile.TemporaryDirectory() as tmp:
    so = Path(tmp)/'dispatch.so'
    subprocess.run(['cc','-std=c11','-Wall','-Wextra','-Werror','-O2','-fPIC','-shared',
                    str(Path(__file__).with_name('dispatch.c')), '-o', str(so)],check=True)
    lib = C.CDLL(str(so))
    lib.dispatch_frame.restype = None
    lib.dispatch_frame.argtypes = [C.POINTER(Menu)]
    for kind in [*range(9),0xffffffff]:
        for i in range(64):
            test(kind,i)
    print('640 dispatcher comparisons passed')
    if len(sys.argv)>2:
        wheel_data=(Path(sys.argv[2])/'SAVES'/'WHEEL.DAT').read_bytes()
        for kind in (6,7):
            for i in range(64):
                test(kind,i,wheel_data)
        print('128 dispatcher comparisons using WHEEL.DAT passed')
