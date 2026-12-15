import ctypes as C, hashlib, random, struct, sys
from pathlib import Path
from unicorn import Uc,UC_ARCH_X86,UC_MODE_32
from unicorn.x86_const import UC_X86_REG_EAX as A, UC_X86_REG_EDX as D, UC_X86_REG_EBX as B, UC_X86_REG_ESP as SP, UC_X86_REG_EIP as IP

class Clip(C.Structure):
    _fields_=[(f,C.c_int) for f in ('left','top','right','bottom')]
class Clock(C.Structure):
    _fields_=[(f,C.c_uint32) for f in ('deadline','rate','last','samples','elapsed','measured')]
lib=C.CDLL(sys.argv[2])
cbuf=C.c_void_p
lib.clip_copy.argtypes=[cbuf,cbuf]+[C.c_int]*5+[Clip]
lib.copy_rows.argtypes=[cbuf,cbuf]+[C.c_uint]*4
lib.palette_entries.argtypes=[cbuf,cbuf]
lib.expand_rows.argtypes=[cbuf,cbuf]+[C.c_uint]*3
lib.movie_due.argtypes=[C.POINTER(Clock),C.c_uint32,C.c_uint32]
exe=Path(sys.argv[1]).read_bytes()
assert hashlib.sha256(exe).hexdigest()=='a938949d705e2e06af80c22bdd76b10b52df811342e5a5b28bc23ba716903850'
u=Uc(UC_ARCH_X86,UC_MODE_32)
u.mem_map(0x400000,0x400000)
# Flat 32-bit data and stack segments for the original MOV ES prologues.
from unicorn.x86_const import UC_X86_REG_GDTR,UC_X86_REG_DS,UC_X86_REG_ES,UC_X86_REG_SS
u.mem_write(0x400008,struct.pack("<Q",0x00cf93000000ffff))
u.reg_write(UC_X86_REG_GDTR,(0,0x400000,15,0))
for reg in (UC_X86_REG_DS,UC_X86_REG_ES,UC_X86_REG_SS): u.reg_write(reg,8)
u.mem_write(0x410000,exe[1024:1024+177152])
src,dst,sp,stop=0x600000,0x620000,0x710000,0x780000
rng=random.Random(98)
def store(address,*args):
    u.mem_write(address,b''.join(struct.pack('<I',i&0xffffffff) for i in args))
def invoke(pc,*args,end=stop):
    store(sp,stop,*args)
    u.reg_write(SP,sp)
    u.emu_start(pc,end,count=1000000)
    assert u.reg_read(IP)==end

for trial in range(512):
    w,h=rng.randrange(4,81),rng.randrange(1,41)
    source=rng.randbytes(8192)
    u.mem_write(src,source)
    initial=rng.randbytes(16384)
    x,y=rng.randint(-w,100),rng.randint(-h,64)
    bounds=Clip(4,2,95,55)
    # Avoid the original aligned-copy precondition for very narrow strips.
    if 0<min(x+w,96)-max(x,4)<4:x=4
    store(0x4b4114,128)
    store(0x4b411c,4,2,95,55)
    store(0x5b4478,128)
    store(0x5b4490,4,95,2,55)
    target=C.create_string_buffer(initial,len(initial))
    lib.clip_copy(source,target,x,y,w,h,128,bounds)
    for pc in (0x410129,0x4103dc):
        u.mem_write(dst,initial)
        invoke(pc,x,y,w,h,src,dst)
        assert target.raw==u.mem_read(dst,len(initial)),(pc,trial)
    for pc,skip in [(0x410f8c,0),(0x410fc4,rng.randrange(32))]:
        target.raw=initial
        lib.copy_rows(source,target,w,112,h,skip)
        u.mem_write(dst,initial)
        invoke(pc,src,dst,w,112,h,skip)
        assert target.raw==u.mem_read(dst,len(initial)),(pc,trial)
    u.reg_write(A,src)
    invoke(0x416088,end=0x415604)
    entries=C.create_string_buffer(1024)
    lib.palette_entries(source,entries)
    assert entries.raw==u.mem_read(u.reg_read(A),1024)
    u.mem_write(dst,initial)
    store(0x5b44a0,dst)
    gap=rng.randrange(128)
    store(0x5b4480,gap)
    for reg,value in [(A,src),(D,w),(B,h)]: u.reg_write(reg,value)
    invoke(0x4160cc,end=0x414e88)
    target.raw=initial
    lib.expand_rows(source,target,w,h,gap)
    assert target.raw==u.mem_read(dst,len(initial))
print('3072 video comparisons passed')
for start in [0,0xfffffff0,214748360]:
    c=Clock(start*20,20,start,0,0,0)
    for i in range(1,1001):
        assert lib.movie_due(c,start+i,start+i)==int(i%50==0)
    assert c.measured==20
print('3000 clock checks passed')
