"""Compare the on-device menu adapter and recovered C to the English executable."""
from pathlib import Path
from struct import pack,unpack
import ctypes as c
import subprocess,sys,tempfile
from unicorn import Uc,UC_ARCH_X86,UC_MODE_32,UC_HOOK_CODE
from unicorn.x86_const import UC_X86_REG_EAX as AX,UC_X86_REG_ESP as SP,UC_X86_REG_FPCW
root=Path(__file__).resolve().parents[2]
with tempfile.TemporaryDirectory() as tmp:
    so=tmp+'/particles.so'
    subprocess.run(['cc','-Wall','-Wextra','-Werror','-std=c11','-fPIC','-O2','-shared','-x','c',
        root/'portable/tests/particles.inc',root/'times.c',root/'recovery/results/results.c','-o',so],check=True)
    lib=c.CDLL(so)
lib.particles.restype=lib.indices.restype=c.c_void_p
lib.state.restype=c.c_uint32

image=Path(sys.argv[1]).read_bytes()
u=Uc(UC_ARCH_X86,UC_MODE_32)
u.reg_write(UC_X86_REG_FPCW,0x37f)
u.mem_map(0x400000,0x600000)
u.mem_write(0x410000,image[1024:1024+177152])
u.mem_write(0x440000,image[0x2b800:0x75400])
def put(a,n):u.mem_write(a,pack('<I',n))
def get(a):return unpack('<I',u.mem_read(a,4))[0]

screen=0x610000
pool=0x700000
empty=bytes(640*480)
def clear(cpu,addr,size,data):
    cpu.mem_write(screen,empty)
def play(cpu,addr,size,data):
    cues.extend((cpu.reg_read(AX),get(cpu.reg_read(SP)+8)))
def stub(a,fn,pop=0):
    u.mem_write(a,b'\xc2'+pack('<H',pop))
    u.hook_add(UC_HOOK_CODE,fn,None,a,a)
stub(0x42dd80,clear)
stub(0x417b68,play,8)
# Replace thread-local seed lookup, GetTickCount and the reallocating backing
# store. The original RNG, particle creation, animation and removal all run.
u.mem_write(0x433ade,b'\xb8'+pack('<I',0x605000)+b'\xc3')
put(0x6a0108,0x606000)
u.mem_write(0x606000,b'\xa1'+pack('<I',0x605004)+b'\xc3')
u.mem_write(0x4339b4,b'\xb8'+pack('<I',pool)+b'\xc3')
put(0x5b44a0,screen)
put(0x5f9f2c,pool)
put(0x485428,60)
put(0x5f9c8c,0)
put(0x486838,0)
put(0x900000,0x400000)
def compare(seed,score,frames):
    lib.begin(seed)
    put(0x605000,seed)
    for a in [0x5f97bc,0x5f97c8,0x5f9cd0,0x5f9c24,0x5fb56c]:put(a,0)
    put(0x5f9be4,score//2)
    put(0x5f9be0,1)
    put(0x5f9c20,1)
    max_live=0
    for i in range(frames):
        ms=i*1000//60
        put(0x605004,ms)
        cues.clear()
        u.reg_write(SP,0x900000)
        u.emu_start(0x422ee4,0x400000)
        active=lib.frame(ms,score)
        n=get(0x5f9cd0)
        assert n==lib.records() and active==get(0x5f9bf8),(i,n,lib.records())
        assert get(0x605000)==lib.state(),(i,get(0x605000),lib.state())
        assert cues==[lib.cue(k) for k in range(lib.events())],(i,cues)
        original=bytes(u.mem_read(pool,n*40))
        actual=c.string_at(lib.particles(),n*40)
        if actual!=original:
            off=next(k for k in range(n*40) if original[k]!=actual[k])//40*40
            raise AssertionError((i,off//40,unpack('<ff6Iff',original[off:off+40]),unpack('<ff6Iff',actual[off:off+40])))
        pixels=bytes(u.mem_read(screen,len(empty)))
        assert pixels==c.string_at(lib.indices(),len(empty)),i
        if n:
            idx=next((j for j,b in enumerate(pixels) if b),None)
            if idx is not None:assert lib.sample(idx)==pixels[idx]
        max_live=max(max_live,n)
        if not active:break
    print('x86 match',score,'tricks,',i+1,'frames,',max_live,'peak particles',flush=True)
    return active
cues=[]
assert compare(1,50,210)
assert compare(1931,500,130)
assert lib.skip_fireworks() and not lib.skip_fireworks()
assert not lib.frame(3000,500)
lib.begin(1)
assert not lib.frame(0,49)
assert lib.frame(0,50)
assert lib.frame(0,50) and not lib.events()
assert not compare(777,50,1600)
print('Full drain, skip, threshold, duplicate draw and restart passed')
