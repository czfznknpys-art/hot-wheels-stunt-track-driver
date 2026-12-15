"""Compare wheel routines and campaign branches against the supplied STUNT.EXE."""
import ctypes as C
import hashlib
from itertools import product
from pathlib import Path
import struct
import subprocess
import sys
import tempfile

from unicorn import Uc, UC_ARCH_X86, UC_MODE_32, UC_HOOK_CODE
from unicorn.x86_const import (UC_X86_REG_ESP as SP, UC_X86_REG_EAX as A,
    UC_X86_REG_EBX as B, UC_X86_REG_ECX as CX, UC_X86_REG_EDX as D,
    UC_X86_REG_EIP as IP, UC_X86_REG_EBP as BP, UC_X86_REG_FPCW as CW)

if not __debug__:
    raise SystemExit("Enable assertions")
exe = Path(sys.argv[1]).read_bytes()
assert hashlib.sha256(exe).hexdigest() == 'a938949d705e2e06af80c22bdd76b10b52df811342e5a5b28bc23ba716903850'
u = Uc(UC_ARCH_X86, UC_MODE_32)
u.mem_map(0x400000, 0x400000)
u.mem_write(0x410000, exe[1024:1024+177152])
u.mem_write(0x440000, exe[0x2b800:0x75400])
u.reg_write(CW,0x37f)

U,W,P = C.c_uint32,C.c_size_t,C.c_void_p
Call = C.CFUNCTYPE(W,P,C.c_int,W,W,W)
class IO(C.Structure):
    _fields_ = [('context',P),('call',Call)]

def put(a,n):
    u.mem_write(a,struct.pack('<I',n&0xffffffff))

def get(a):
    return struct.unpack('<I',u.mem_read(a,4))[0]

def string(a):
    return bytes(u.mem_read(a,64)).split(b'\0')[0]

count = 0
def run(addr,stop=0x780000,a=0,b=0):
    global count
    put(0x710000,0x780000)
    u.reg_write(SP,0x710000)
    u.reg_write(A,a)
    u.reg_write(B,b)
    u.reg_write(BP,1)
    u.emu_start(addr,stop,count=5000)
    assert u.reg_read(IP)==stop
    if stop==0x780000:
        assert u.reg_read(SP)==0x710004
    count += 1
    return u.reg_read(A)

def hook(cpu,addr,size,cmd):
    r = cpu.reg_read
    args = ()
    if cmd==0:
        cpu.reg_write(A,next(times))
    elif cmd==1:
        assert r(D)==r(B)==r(CX)==get(r(SP)+4)==get(r(SP)+8)==0
        args = (r(A),)
    elif cmd in (5,8):
        args = (r(A),)
    elif cmd==6:
        args = (string(r(A)),string(r(D)))
        cpu.reg_write(A,stream)
    elif cmd==7:
        assert r(D)==1
        args = (bytes(cpu.mem_read(r(A),r(B))),r(CX))
    reference.append((cmd,*args))

@Call
def callback(user,cmd,a,b,c):
    args = ()
    if cmd in (1,5,8):
        args = (a,)
    if cmd==6:
        args = (C.string_at(a),C.string_at(b))
    if cmd==7:
        args = (C.string_at(a,b),c)
    actual.append((cmd,*args))
    return next(times) if cmd==0 else stream if cmd==6 else 0

io = IO(None,callback)
put(0x6a0108,0x760000)
for cmd,addr in enumerate([0x760000,0x417b68,0x426534,0x426620,0x4266b0,0x42dce7,
                           0x42d1c0,0x42d9b9,0x42d4ab,0x41e270,0x41a644]):
    u.mem_write(addr,b'\xc2\x08\x00' if cmd==1 else b'\xc3')
    u.hook_add(UC_HOOK_CODE,hook,cmd,begin=addr,end=addr)

fields = [0x485444,0x5f9c84,0x5f9f28,0x5f9c7c,0x5f9c48,0x486838,0x48111c,
          0x5f75d8,0x5f72bc,0x5f72c0,0x5f7350,0x5f7354,0x5f7590,0x5f7594,
          0x5f7598,0x5f759c] + [0x620000+4*i for i in range(60)]
put(0x48572c,0x620000)
put(0x485734,240)
put(0x5f9c8c,0)

def check_rewards():
    global actual,reference,stream,times
    for t in range(336):
        slot = t%12
        timed,success,custom = t&1,t&2,t&4
        stream = 0x650000 if t&8 else 0
        ticks = [(1,2),(1000,3499),(1000,3500),(5999,6000),(6000,6001),
                 (6001,6002),(1,0xffffffff)][t%7]
        base = [slot,t&2,0x667788,1,t&8,1000,5000,t&16,t%13,t&32,1234,4321,0,0,0,0]
        for i in range(12):
            base.extend([2*i,3*i,int((i+t//12)%3==0),i,i+1])
        rolls,points,flips,spins = t&8,11+t%4,t&16,t&64
        timer = t%10
        for addr,value in zip((0x5f7608,0x5d3d58,0x5f73d0,0x5f760c,0x5f7414,
                               0x5f7418,0x5f7410,0x5f72ec),
                              (timed,success,slot,custom,rolls,flips,spins,timer)):
            put(addr,value)
        for address,stop,name,args in [
            (0x41ecc0,0x780000,'request_wheel',(slot,)),
            (0x41ecf4,0x780000,'toggle_wheel',(slot,C.byref(io))),
            (0x426394,0x780000,'update_reward',(C.byref(io),)),
            (0x4264b0,0x780000,'finish_reward',(C.byref(io),)),
            (0x42cf8c,0x780000,'stunt_marker',()),
            (0x41ad85,0x41ada8,'race_reward',(timed,success,slot)),
            (0x42a91a,0x42a973,'stunt_reward',(custom,timed,rolls,points,flips,spins)),
            (0x42afa8,0x42afcd,'two_wheel_reward',(timed,timer))]:
            actual,reference = [],[]
            r = (U*len(base))(*base)
            for key,val in zip(fields,r):
                put(key,val)
            times = iter(ticks)
            expected = run(address,stop,slot,points if name=='stunt_reward' else 0)
            times = iter(ticks)
            result = getattr(lib,name)(r,*args)
            if name=='request_wheel':
                assert expected==result
            assert actual==reference,(name,t,actual,reference)
            for key,val in zip(fields,r):
                assert get(key)==val,(name,t,hex(key),get(key),val)

def check_progress():
    global reference,stream
    put(0x5f9bd4,6)
    addresses = [0x485430]
    for base,stride in [(0x485870,24),(0x485874,24),(get(0x4868c4)+56,88),
                        (get(0x4868c4)+60,88),(get(0x486aa4)+84,88),(get(0x486aa4)+56,88),
                        (get(0x486aa4)+60,88),(0x5fa114,4),(0x48591c,4)]:
        addresses.extend(base+i*stride for i in range(6))
    addresses.append(0x485934)
    for stage,success,locked,stream in product(range(1,7),range(2),range(2),[0,0x650000]):
        reference = []
        data = [stage]+list(range(1,25))+[locked]*6+[3]*12+[0]*13
        p = (U*len(data))(*data)
        for addr,val in zip(addresses,p):
            put(addr,val)
        put(0x5d3d58,success)
        put(0x5d3d54,47)
        run(0x4249fa,0x424b3f)
        changed = lib.championship_result_state(p,success,47)
        assert changed==any(e[0]==6 and e[1]==b'saves\\onoff.dat' for e in reference)
        assert list(p)==list(map(get,addresses))
    for stage in [0,1,5,6,7,8,0xffffffff]:
        put(0x485430,stage)
        u.emu_start(0x41fe57,0,count=2)
        assert u.reg_read(IP) in (0x41fe64,0x4200df)
        assert lib.championship_won(U(stage))==(u.reg_read(IP)==0x41fe64)

def check_wire():
    global reference
    # Use the original item record, including its null sprite pointer.
    # Only its first six neighbors need neutralizing to isolate this hit.
    put(0x5f9c8c,4)
    put(0x48682c+4*160,7)
    start = get(0x486aa4)
    u.mem_write(start,bytes(6*88))
    put(0x5f9c4c,0)
    for x,y,secondary,base,pending in product((229,230,230.5,270,309.5,310,311),
            (64,65,65.5,100,134.5,135,136),range(2),range(2),range(2)):
        reference = []
        put(0x5f9c94,secondary)
        put(0x485930,base)
        put(0x5f9c40,pending)
        put(0x485448,1)
        put(0x5f9c80,1)
        u.mem_write(0x48544c,struct.pack('<ff',x,y))
        run(0x420e7c)
        selected = lib.wire_selected(C.c_float(x),C.c_float(y),secondary,base,pending)
        assert get(0x485448)==(7 if selected else 1),(x,y,secondary,base,pending)
        assert get(0x5f9c80)==get(0x485448)

with tempfile.TemporaryDirectory() as tmp:
    so = Path(tmp)/'championship.so'
    subprocess.run(['cc','-std=c11','-pedantic','-Wall','-Wextra','-Werror','-O2','-fPIC','-shared',
                    str(Path(__file__).with_name('championship.c')), '-o', str(so)],check=True)
    lib = C.CDLL(str(so))
    for name in ('race_reward','stunt_reward','two_wheel_reward','stunt_marker',
                 'finish_reward','update_reward','toggle_wheel'):
        getattr(lib,name).restype = None
    check_rewards()
    check_progress()
    check_wire()
print(f'{count} comparisons of wheel routines and campaign branches plus 7 victory conditions passed')
