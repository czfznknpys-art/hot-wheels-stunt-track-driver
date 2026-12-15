"""Compare menu controls to the original executable in Unicorn."""
import ctypes as C
import hashlib
import random
import struct
import subprocess
import sys
import tempfile
from pathlib import Path
from unicorn import Uc, UC_ARCH_X86, UC_MODE_32, UC_HOOK_CODE
from unicorn.x86_const import (UC_X86_REG_ESP as SP, UC_X86_REG_EAX as A,
    UC_X86_REG_EDX as D, UC_X86_REG_EIP as IP, UC_X86_REG_FPCW as CW)

if not __debug__:
    raise SystemExit("Enable assertions")
exe = Path(sys.argv[1]).read_bytes()
assert hashlib.sha256(exe).hexdigest() == 'a938949d705e2e06af80c22bdd76b10b52df811342e5a5b28bc23ba716903850'
u = Uc(UC_ARCH_X86, UC_MODE_32)
u.mem_map(0x400000, 0x400000)
u.mem_write(0x410000, exe[1024:1024+177152])
u.mem_write(0x440000, exe[0x2b800:0x75400])
u.reg_write(CW,0x37f)
U,I,F,P = C.c_uint32,C.c_int32,C.c_float,C.c_void_p

class Control(C.Structure):
    _fields_ = [('sizes',P)] + [(k,I) for k in 'x y w h initial frame kind action'.split()]

class Piece(C.Structure):
    _fields_ = [('positions',P),('first',I),('variant',I)]

def put(a,n):
    u.mem_write(a,struct.pack('<I',n&0xffffffff))

def get(a):
    return struct.unpack('<I',u.mem_read(a,4))[0]

def run(addr,a=0,d=0):
    put(0x710000,0x780000)
    u.reg_write(SP,0x710000)
    u.reg_write(A,a)
    u.reg_write(D,d)
    try: u.emu_start(addr,0x780000,count=20000)
    except Exception:
        print(t,hex(addr),hex(u.reg_read(IP)),hex(u.reg_read(SP)))
        raise
    assert u.reg_read(IP)==0x780000 and u.reg_read(SP)==0x710004
    return I(u.reg_read(A)).value

def hook(cpu,addr,size,data):
    if addr == 0x760000:
        reference.append('clock')
        cpu.reg_write(A,now)
    elif addr == 0x4240fc:
        reference.append(cpu.reg_read(A))
    else:
        sp = cpu.reg_read(SP)
        assert get(sp+12)==15 and get(sp+20)==0x620000
        reference.append((I(get(sp+4)).value,I(get(sp+8)).value,get(sp+16)))

@C.CFUNCTYPE(U)
def ticks():
    actual.append('clock')
    return now

@C.CFUNCTYPE(None,I)
def activate(i):
    actual.append(i)

@C.CFUNCTYPE(None,I,I,U)
def draw(x,y,frame):
    actual.append((x,y,frame))

for addr in (0x760000,0x4240fc,0x410544):
    u.mem_write(addr,b'\xc3')
    u.hook_add(UC_HOOK_CODE,hook,None,begin=addr,end=addr)
put(0x6a0108,0x760000)
put(0x5f9c8c,0)
put(0x486824,0x630000)
put(0x5b44a0,0x620000)
put(0x485484,0x640000)
put(0x5f9f14,0x640000)
state = [0x5f9c30,0x5f9c4c,0x5f9c94,0x5f9c60,0x485930,0x5f9c40,0x5f9c38,0x5f9c34,0x5f9cbc]
r = random.Random(420)
frames = (U*12)(*[0x650000+64*i for i in range(12)])
sizes = (C.c_ubyte*24)(*[r.randrange(10,50) for _ in range(24)])
u.mem_write(0x640000,bytes(frames))
for i,frame in enumerate(frames):
    put(frame+12,sizes[2*i])
    put(frame+16,sizes[2*i+1])
mask = bytes(range(16))*19241
u.mem_write(0x790000,mask)
def test(t):
    global now,actual,reference
    actual,reference = [],[]
    now = 0xfffffff0 if t%2 else 12345
    s = (U*9)(55,t&1,t&2,t&4,t&8,int(t%19==0),10,20,30)
    for addr,value in zip(state,s):
        put(addr,value)
    n = 0 if t%23==0 else 4
    for addr in (0x48682c,0x5f9ce8,0x5f9bd4):
        put(addr,n)
    items = (Control*4)()
    pieces = (Piece*4)()
    positions = (I*48)()
    times = (I*16)()
    for i,o in enumerate(items):
        px = 50+i*48
        kind = r.choice([0,1,2,3,4,103,9])
        items[i] = Control(C.addressof(sizes) if r.randrange(2) else None,px,80,31,24,
                           r.randrange(3),r.randrange(3),kind,r.randrange(5))
        o = items[i]
        for offset,val in zip((32,40,44,48,52,56,60,80,84),
                              (0x640000 if o.sizes else 0,px,80,31,24,o.initial,o.frame,kind,o.action)):
            put(0x630000+i*88+offset,val)
        pieces[i] = Piece(C.addressof(positions)+48*i,i*3,t%3)
        for j in range(3):
            for k,val in enumerate([px+j,80+j,3,-2]):
                positions[12*i+4*j+k] = val
                put(0x660000+132*i+44*j+[0,4,32,36][k],val)
        put(0x487868+48*i,3*i)
        put(0x48786c+48*i,t%3)
        put(0x487874+48*i,0x660000+132*i)
        for j,val in enumerate([r.randrange(600),r.randrange(2),px,80]):
            times[4*i+j] = val
            put(0x485870+24*i+4*j,val)
    def compare():
        assert actual==reference,(t,actual,reference)
        assert list(s)==list(map(get,state)),t
        for i,o in enumerate(items):
            assert o.frame==get(0x630000+88*i+60),(t,i,o.frame)
    x = F(50+r.randrange(4)*48+r.choice([0,0.5,-15,2.75,7,15,24]))
    y = F(80+r.choice([0,0.5,-12,2.75,9,12]))
    u.mem_write(0x48544c,struct.pack('<ff',x.value,y.value))
    run(0x420e7c)
    lib.finish_controls(s,items,n,x,y,ticks,activate)
    compare()
    assert run(0x425964)==lib.hover_control(items,n,x,y)
    compare()
    run(0x425b54)
    lib.reset_controls(items,n)
    run(0x421488)
    lib.clear_clicks(s)
    compare()
    put(0x48548c,11)
    put(0x485490,15)
    run(0x4212e8)
    lib.draw_results(items,times,n,11,15,frames,draw)
    compare()
    progress = U(8)
    put(0x485430,8)
    run(0x4206f8)
    lib.reset_results(items,times,n,C.byref(progress))
    assert get(0x485430)==progress.value
    assert list(times)==[get(0x485870+24*i+4*j) for i in range(4) for j in range(4)]
    compare()
    run(0x421740,0x620000)
    lib.draw_pieces(pieces,n,sizes,frames,draw)
    compare()
    assert run(0x421cc8)==lib.piece_hit(pieces,n,sizes,x,y)
    run(0x421c9c,t%7)
    lib.set_variants(pieces,n,t%7)
    assert all(p.variant==get(0x48786c+48*i) for i,p in enumerate(pieces))
    ox,oy = I(21),I(-12)
    a,b = r.randrange(-500,1200),r.randrange(-500,1200)
    if t<8:
        ox,oy = I(0x7fffffff-t),I(0x7fffffff-t)
        if t&1: a,b = -2147483648+t,-2147483648+t
    put(0x5f9c70,ox.value)
    put(0x5f9c74,oy.value)
    run(0x421ae4,a,b)
    lib.scroll_editor(C.byref(ox),C.byref(oy),a,b)
    assert (ox.value,oy.value)==(I(get(0x5f9c70)).value,I(get(0x5f9c74)).value)
    data = mask if t%7 else None
    put(0x486808,0x790000 if data else 0)
    put(0x5f9c98,4)
    put(0x5f9c9c,7)
    a,b = r.choice([-5,-4,14,636,637]),r.choice([-8,-7,473,474])
    assert run(0x420fa4,a,b)==lib.mask_sample(data,4,7,a,b)
    assert run(0x421020)==lib.wheel_hit(data,x,y)

with tempfile.TemporaryDirectory() as tmp:
    so = Path(tmp)/'controls.so'
    subprocess.run(['cc','-std=c11','-pedantic','-Wall','-Wextra','-Werror','-O2','-fPIC','-shared',
                    str(Path(__file__).with_name('controls.c')), '-o', str(so)],check=True)
    lib = C.CDLL(str(so))
    for name in ('reset_controls','finish_controls','clear_clicks','draw_results','reset_results',
                 'draw_pieces','set_variants','scroll_editor'):
        getattr(lib,name).restype = None
    for t in range(512):
        test(t)
print('512 menu control scenarios passed across 12 functions')
