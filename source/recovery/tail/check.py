"""Test tail CRT routines against the English PC executable."""
import ctypes as C
import hashlib,random,struct,subprocess,sys,tempfile
from pathlib import Path
from unicorn import Uc, UC_ARCH_X86, UC_MODE_32
from unicorn.x86_const import UC_X86_REG_EAX as A, UC_X86_REG_EBX as B, UC_X86_REG_ECX as CX
from unicorn.x86_const import UC_X86_REG_EDX as D, UC_X86_REG_EDI as DI, UC_X86_REG_ESP as SP
from unicorn.x86_const import UC_X86_REG_EIP as IP, UC_X86_REG_FPCW as CW
if not __debug__: raise RuntimeError("Enable assertions")
root=Path(__file__).resolve().parent
exe=Path(sys.argv[1]).read_bytes()
assert hashlib.sha256(exe).hexdigest()=='a938949d705e2e06af80c22bdd76b10b52df811342e5a5b28bc23ba716903850'
with tempfile.TemporaryDirectory() as tmp:
    so=tmp+'/tail.so'
    subprocess.run(['cc','-std=c11','-O2','-Wall','-Wextra','-Werror','-pedantic','-shared','-fPIC',
                    'tail.c','../late/late.c','../../runtime/runtime.c','-lm','-o',so],cwd=root,check=True)
    lib=C.CDLL(so)
u=Uc(UC_ARCH_X86,UC_MODE_32)
u.mem_map(0x400000,0x400000)
u.mem_write(0x410000,exe[1024:1024+177152])
u.mem_write(0x440000,exe[0x2b800:0x75400])
u.reg_write(CW,0x37f)
src,dst,spec,sp,stop=0x720000,0x721000,0x722000,0x710000,0x780000
u.mem_write(stop,b'\xdd\x1d'+struct.pack('<I',dst+8))
def run(addr,a=0,d=0,b=0,c=0,args=b''):
    for reg,v in [(A,a),(D,d),(B,b),(CX,c),(SP,sp)]: u.reg_write(reg,v)
    u.mem_write(sp,struct.pack('<I',stop)+args)
    u.emu_start(addr,stop,count=100000)
    assert u.reg_read(IP)==stop and u.reg_read(SP)==sp+4+len(args),hex(addr)
    return u.reg_read(A)
lib.tail_thresholds.restype=C.POINTER(C.c_uint64)
run(0x43931f)
table=lib.tail_thresholds()
for i in range(22):
    hi,lo=struct.unpack('<II',u.mem_read(u.reg_read(DI)+8*i,8))
    assert table[i]==hi<<32|lo
print('22 thresholds PASS')
rng=random.Random(392)
lib.tail_strtod.restype=C.c_double
cases=['','+','-0.0','..5','1.2.3','0.e+','  -23.5E+02x','0.0000000000000000000000001','0000.0000','77e-','0E-33.']
cases+=[f'{rng.uniform(-1,1):.19f}E{rng.randint(-180,180)}tail' for _ in range(256)]
for text in cases:
    raw=text.encode()+b'\0'
    u.mem_write(src,raw)
    run(0x438821,src,dst)
    u.emu_start(stop,stop+6)
    result=bytes(u.mem_read(dst+8,8))
    pos=struct.unpack('<I',u.mem_read(dst,4))[0]-src
    end=C.c_void_p()
    buf=C.create_string_buffer(raw)
    x=lib.tail_strtod(buf,C.byref(end),None)
    assert pos==end.value-C.addressof(buf),(text,pos,end.value-C.addressof(buf))
    assert result==struct.pack('<d',x),(text,struct.unpack('<d',result),x)
    run(0x4381a7,src,dst)
    v=C.c_double()
    lib.tail_scan_double(raw,C.byref(v),None)
    assert result==bytes(v)==u.mem_read(dst,8)
print(len(cases),'parses and scanned doubles PASS')
for i in range(256):
    x=rng.getrandbits(32)
    run(0x43846a,x)
    slot=C.c_uint32()
    lib.tail_set_hook(C.byref(slot),x)
    assert bytes(slot)==u.mem_read(0x48837c,4)
    point=rng.randint(-8,8)
    value=rng.uniform(.1,.999)*10**point
    precision=rng.randint(1,15)
    n=C.c_uint64()
    ref=run(0x438ba9,point,args=struct.pack('<diI',value,precision,dst))
    shift=lib.tail_scale_round(point,C.c_double(value),precision,C.byref(n))
    assert shift==C.c_int(ref).value and bytes(n)==u.mem_read(dst,8)
print('256 hooks and scaled digit corrections PASS')
class Spec(C.Structure):
    _fields_=[('precision',C.c_int),('remaining',C.c_int),('flags',C.c_ubyte),
              ('conversion',C.c_ubyte),('pad',C.c_ubyte)]
lib.tail_format.restype=C.c_char_p
inputs=[0.,1.,-1.,1.25,-0.5,0.000081,0.000001,1e10,1e-5,1.23,0.1,995.,1234567.5]
inputs+=[rng.uniform(-100,100)*10**rng.randint(-9,9) for _ in range(100)]
for val in inputs:
    for mode in b'eEfFgG':
        precision=rng.randint(0,10)
        flags=rng.randint(0,1)
        u.mem_write(src,struct.pack('<d',val))
        u.mem_write(src+16,struct.pack('<I',src))
        u.mem_write(spec,struct.pack('<iiiiiBBB',0,0,precision,1,0,flags,mode,32))
        addr=run(0x43805e,dst,src+16,spec)
        actual=bytes(u.mem_read(addr,dst+256-addr)).split(b'\0')[0]
        n=Spec(precision,1,flags,mode,32)
        buf=C.create_string_buffer(256)
        data=C.pointer(C.c_double(val))
        got=lib.tail_format(buf,C.byref(data),C.byref(n))
        assert got==actual,(val,chr(mode),precision,flags,actual,got)
        assert n.precision==-1 and n.remaining==0
print(len(inputs)*6,'printf fields PASS')
with tempfile.TemporaryDirectory() as tmp:
    binary=tmp+'/host'
    subprocess.run(['cc','-std=c11','-O2','-Wall','-Wextra','-Werror','-pedantic','-x','c',
                    'exercise.inc','../late/late.c','../../runtime/runtime.c','-lm','-o',binary],cwd=root,check=True)
    subprocess.run([binary],check=True)
