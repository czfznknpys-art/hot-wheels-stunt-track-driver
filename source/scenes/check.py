"""Compare 004240fc with host services replaced by synchronous call recorders."""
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

if not __debug__:
    raise SystemExit("Enable assertions")
exe = Path(sys.argv[1]).read_bytes()
assert hashlib.sha256(exe).hexdigest() == 'a938949d705e2e06af80c22bdd76b10b52df811342e5a5b28bc23ba716903850'
u = Uc(UC_ARCH_X86, UC_MODE_32)
u.mem_map(0x400000, 0x400000)
u.mem_write(0x410000, exe[1024:1024+177152])
u.mem_write(0x440000, exe[0x2b800:0x75400])
U,P,W = C.c_uint32,C.c_void_p,C.c_size_t
Call = C.CFUNCTYPE(W,P,C.c_int,W,W,W)
state = dict(active=0x5f9c8c,previous=0x5f9c78,timer=0x5f9bd8,transient=0x5f9c30,
    primary=0x5f9c4c,secondary=0x5f9c94,selected=0x5f97cc,track=0x485448,
    playing=0x5f9c80,audio_time=0x5f74cc,slot=0x5f9cd8,championship=0x5f7608,
    custom=0x5f9bf4,success=0x5d3d58,seconds=0x5d3d54,progress=0x485430,
    running=0x5f9c84,pending=0x485444,wheel=0x48543c,quit=0x5f7264,exit=0x5f9c50,
    file=0x5f9c88,editor=0x5f9ce4,sx=0x5f9c70,sy=0x5f9c74,cx=0x5f9c98,cy=0x5f9c9c,
    ox=0x485454,oy=0x485458,fb=0x5b44a0,count=0x5f9ce0,variants=0x5f9ce8,results=0x5f9bd4)

class Page(C.Structure):
    _fields_ = [('items',P)] + [(k,U) for k in 'bg w h palette counter'.split()]

class State(C.Structure):
    _fields_ = [('user',P),('call',Call),('pages',P),('rows',P),('wheels',P),('choices',P)] + [
        (k,U) for k in state] + [('available',U*7),('unlocked',U*7),('times',U*120),('entries',U*1024)]

def put(a,n):
    u.mem_write(a,struct.pack('<I',n&0xffffffff))

def get(a):
    return struct.unpack('<I',u.mem_read(a,4))[0]

def string(a):
    return bytes(u.mem_read(a,100)).split(b'\0')[0]

def hook(cpu,addr,size,cmd):
    r = cpu.reg_read
    if addr==0x41ede4 and loading: return
    sp = r(SP)
    a=b=c=0
    if cmd==17:
        fmt = string(get(sp+8))
        text = fmt % ((string(get(sp+12)),string(get(sp+16))) if fmt==b'%s%s' else C.c_int32(get(sp+12)).value)
        cpu.mem_write(get(sp+4),text+b'\0')
        cpu.reg_write(A,len(text))
        return
    if cmd==18:
        assert (r(A),r(D),r(B))==(0x5fa140,0,4096)
        cpu.mem_write(r(A),bytes(4096))
        return
    if cmd in (0,12):
        a,b = r(A),r(D)
        if cmd==0:
            assert r(B)==r(CX)==get(sp+4)==get(sp+8)==0
    if cmd in (1,3,8,11,15,16):
        a = r(A)
    if cmd==13:
        a,b = string(r(A)),string(r(D))
        cpu.reg_write(A,stream)
    if cmd==14:
        assert r(D)==1
        a,b,c = bytes(cpu.mem_read(r(A),r(B))),r(B),r(CX)
    if cmd==6:
        a = tuple(get(sp+4*j) for j in range(1,7))
    active = get(state['active'])
    reference.append((cmd,a,b,c,active,get(0x486844+160*active)))
    if cmd==2:
        put(0x486844+160*active,222)

@Call
def callback(user,cmd,a,b,c):
    if cmd==13:
        a,b = C.string_at(a),C.string_at(b)
    if cmd==14:
        a = C.string_at(a,b)
    p = pages[s.active]
    if cmd==6:
        a = (0,0,p.w,p.h,p.bg,s.fb)
    actual.append((cmd,a,b,c,s.active,p.counter))
    if cmd==2:
        p.counter = 222
    return stream if cmd==13 else 0

sites = [0x417b68,0x41ede4,0x41fc68,0x416034,0x414e88,0x425b54,0x4103dc,
         0x4214a0,0x41a644,0x424e68,0x425180,0x4254d4,0x41e270,0x42d1c0,
         0x42d9b9,0x42d4ab,0x42dce7,0x433a41,0x42dd80]
for cmd,addr in enumerate(sites):
    u.mem_write(addr,b'\xc2\x08\x00' if not cmd else b'\xc3')
    u.hook_add(UC_HOOK_CODE,hook,cmd,begin=addr,end=addr)

load_fields = dict(kind=0x486810,started=0x486838,last=0x5f9bfc,f18=0x5f9c18,
    fd0=0x5f9cd0,f24=0x5f9c24,border=0x5f9f0c,lights=0x5f9f1c,pieces=0x5f9f14,
    changed=0x5f9c54,garage=0x48545c,cue=0x5f9c48,ready=0x5fa13c,model=0x485908,
    obj=0x485900,src_model=0x480f34,src_obj=0x480f40,rotation=0x48590c,phase=0x5fa12c,
    x=0x485910,y=0x485914,z=0x485918)

class Loader(C.Structure):
    _fields_ = [('directory',C.c_char_p)] + [(k,U) for k in load_fields]

def loader_hook(cpu,addr,size,cmd):
    r = cpu.reg_read
    if addr==0x41ede4 and loading: return
    sp = r(SP)
    a=b=c=0
    if cmd==17:
        a = 500+len(reference)
        cpu.reg_write(A,a)
        a = 0
    if cmd in (19,20):
        a = string(r(A))
        cpu.reg_write(A,asset)
    if cmd==21:
        a,b = string(get(sp+4)),string(get(sp+8))
    if cmd in (25,28,29,30,31,35):
        a = r(A)
        if 29<=cmd<=31:
            cpu.reg_write(A,cmd*3)
    if cmd==26:
        a,b = r(A),bytes(cpu.mem_read(sp+4,12))
    if cmd in (27,32,33):
        a,b,c = r(A),r(D),r(B)
    if cmd==34:
        b,c = r(D),r(B)
        row = next(original_rows,None)
        if row:
            cpu.mem_write(r(A),row+b'\0')
        else:
            cpu.reg_write(A,0)
    if cmd==36:
        cpu.reg_write(A,int(string(r(A))))
        return
    reference.append((cmd,a,b,c,0,get(0x486844)))

loader_sites = [0x760000,0x413ac0,0x4154c4,0x4157e8,0x426778,0x41f6fc,0x41f6d8,0x420758,
                0x41b8d0,0x42fb48,0x42fac4,0x4269c4,0x430c08,0x430c18,0x430c10,0x430f4c,
                0x42df24,0x433c1f,0x42189c,0x433a71]
put(0x6a0108,0x760000)
for cmd,addr in enumerate(loader_sites,17):
    u.mem_write(addr,b'\xc2\x0c\x00' if cmd==26 else b'\xc3')
    u.hook_add(UC_HOOK_CODE,loader_hook,cmd,begin=addr,end=addr)

@Call
def loader_callback(user,cmd,a,b,c):
    if cmd<17:
        return callback(user,cmd,a,b,c)
    value = 0
    if cmd==17:
        value = 500+len(actual)
    if cmd in (19,20):
        a = C.string_at(a)
        value = asset
    if cmd==21:
        a,b = C.string_at(a),C.string_at(b)
    if cmd==26:
        b = C.string_at(b,12)
    if 29<=cmd<=31:
        value = cmd*3
    if cmd==34:
        row = next(native_rows,None)
        if row:
            C.memmove(a,row+b'\0',len(row)+1)
            value = 1
        a = 0
    actual.append((cmd,a,b,c,0,pages[0].counter))
    return value

def test(code,t,kind=None):
    global asset,original_rows,native_rows
    global s,pages,actual,reference,stream
    actual,reference = [],[]
    stream = 0x6b0000 if t&1 else 0
    pages = (Page*9)()
    items = (U*(9*7*6))()
    rows = (U*14)(*range(14))
    wheels = (U*3)(12,24,36)
    choices = (U*16)(4,3,2,1,0)
    index = 2
    s = State(None,callback,*map(C.addressof,(pages,rows,wheels,choices)),
              0,7,42,1,1,1,1,5,3 if t&1 else 1,456,2,1,t&2,t&4,83,3,t&8,1,0,0,0,
              3,6,17,18,23,24,105,110,0x620000,3 if t&16 else 0,5,6)
    for k,a in state.items():
        put(a,getattr(s,k))
    for i in range(9):
        base = 0x48680c+160*i
        p = Page(C.addressof(items)+168*i,42 if t&4 else 0,640,480,200+i,77+i)
        pages[i] = p
        ptr = 0x630000+1024*i
        for offset,v in zip([0,16,20,24,36,56],[p.bg,p.w,p.h,ptr,p.palette,p.counter]):
            put(base+offset,v)
        for j in range(7):
            for k,(offset,v) in enumerate(zip([32,56,60,72,76,84],[t&8,3,4,code,5,t&2])):
                put(ptr+88*j+offset,v)
                items[42*i+6*j+k] = v
    for i in range(12):
        put(0x485870+24*(i//2)+4*(i%2),rows[i])
    for i in range(16):
        put(0x48786c+i*48,choices[i])
    put(0x48572c,0x670000)
    put(0x670000+20+16,wheels[1])
    for i in range(12):
        s.entries[i] = 100+i
    s.times[0] = 232
    blocks = [(s.times,0x5f9f30),(s.entries,0x5fa140),(s.available,0x5fa114),(s.unlocked,0x48591c)]
    for data,addr in blocks:
        u.mem_write(addr,bytes(data))
    put(0x710000,0x780000)
    u.reg_write(SP,0x710000)
    u.reg_write(A,index)
    if kind is not None:
        s.call = loader_callback
        asset = 91 if t&2 else 0
        l = Loader(b'data\\',kind,88,55,4,5,6,t&1,t&4,t&8,1,0,0,1,0,0,43,52,95,102,-13,32,71)
        s.available[6] = l.phase
        original_rows,native_rows = [iter([b'7\n',b'12\n']) for _ in range(2)]
        for k,a in load_fields.items():
            put(a,getattr(l,k))
        u.mem_write(0x5f9df4,l.directory+b'\0')
        for i in (2,5):
            s.unlocked[i] = t & (1 if i==2 else 2)
            put(0x48591c+i*4,s.unlocked[i])
            items[i*6+2] = 3 if t&4 else 4
            put(0x630000+88*i+60,items[i*6+2])
    u.emu_start(0x4240fc if kind is None else 0x41ede4,0x780000,count=10000)
    assert u.reg_read(IP)==0x780000 and u.reg_read(SP)==0x710004
    if kind is None:
        lib.activate_scene(C.byref(s),index)
    else:
        lib.enter_scene(C.byref(s),C.byref(l))
        for k,a in load_fields.items():
            assert getattr(l,k)==get(a),(kind,t,k,getattr(l,k),get(a))
    assert actual==reference,(code,t,actual,reference)
    for k,a in state.items():
        assert getattr(s,k)==get(a),(code,t,k,getattr(s,k),get(a))
    for data,addr in blocks:
        assert bytes(data)==u.mem_read(addr,C.sizeof(data)),(code,t,hex(addr))
    for i in range(9):
        assert pages[i].counter==get(0x486844+160*i)
        for j in range(7):
            for k,offset in enumerate([32,56,60,72,76,84]):
                assert items[42*i+6*j+k]==get(0x630000+1024*i+88*j+offset),(code,t,i,j,k)
    for i in range(12):
        assert rows[i]==get(0x485870+24*(i//2)+4*(i%2))
    for i in range(16):
        assert choices[i]==get(0x48786c+i*48)

with tempfile.TemporaryDirectory() as tmp:
    so = Path(tmp)/'scenes.so'
    subprocess.run(['cc','-std=c11','-pedantic','-Wall','-Wextra','-Werror','-O2','-fPIC','-shared',
                    str(Path(__file__).with_name('scenes.c')), '-o', str(so)],check=True)
    lib = C.CDLL(str(so))
    loading = False
    lib.activate_scene.restype = None
    lib.activate_scene.argtypes = [C.POINTER(State),C.c_int32]
    for code in (0,1,2,3,4,5,6,65,66,67,68,99,100,101,102,103,104,0xffffffff):
        for t in range(32):
            test(code,t)
    u.mem_write(0x41ede4,exe[0xf1e4:0xf1e5])
    u.ctl_remove_cache(0x41ede4,0x41ede5)
    loading = True
    lib.enter_scene.restype = None
    for kind in range(9):
        for t in range(32):
            test(2,t,kind)
print('576 scene transition and 288 loader comparisons passed')
