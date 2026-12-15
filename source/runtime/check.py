"""Compare Watcom library helpers against retail code in isolation."""
import ctypes as C
import hashlib, math, random, struct, subprocess, sys, tempfile
from pathlib import Path
from unicorn import Uc, UC_ARCH_X86, UC_MODE_32, UC_HOOK_CODE
from unicorn.x86_const import UC_X86_REG_EAX as AX, UC_X86_REG_EDX as DX, UC_X86_REG_EBX as BX, UC_X86_REG_ECX as CX, UC_X86_REG_ESP as SP, UC_X86_REG_EIP as IP, UC_X86_REG_EDI as DI, UC_X86_REG_FPCW as CW
if not __debug__: raise SystemExit('Enable assertions')
root=Path(__file__).resolve().parent
with tempfile.TemporaryDirectory() as d:
    so=d+'/runtime.so'
    subprocess.run(['cc','-std=c11','-Wall','-Wextra','-Werror','-pedantic','-shared','-fPIC','-O2',
                    str(root/'runtime.c'),'-lm','-o',so],check=True)
    lib=C.CDLL(so)
exe=Path(sys.argv[1]).read_bytes()
assert hashlib.sha256(exe).hexdigest()=='a938949d705e2e06af80c22bdd76b10b52df811342e5a5b28bc23ba716903850'
u=Uc(UC_ARCH_X86,UC_MODE_32)
u.mem_map(0x400000,0x400000)
u.mem_write(0x410000,exe[1024:1024+177152])
u.mem_write(0x440000,exe[0x2b800:0x75400])
u.reg_write(CW,0x37f)
def put(a,v):u.mem_write(a,struct.pack('<I',v&0xffffffff))
def get(a):return struct.unpack('<I',u.mem_read(a,4))[0]
A,B=0x720000,0x721000
def run(addr,a=0,d=0,b=0,c=0,args=b'',fp=False):
    for reg,v in [(AX,a),(DX,d),(BX,b),(CX,c),(SP,0x710000)]:u.reg_write(reg,v)
    put(0x710000,0x780000)
    if args:u.mem_write(0x710004,args)
    u.emu_start(addr,0x780000,count=10000)
    assert u.reg_read(IP)==0x780000 and u.reg_read(SP)==0x710004+len(args),hex(addr)
    if fp:
        u.emu_start(0x780000,0x780006)
        return struct.unpack('<d',u.mem_read(B,8))[0]
    return u.reg_read(AX)
u.mem_write(0x780000,b'\xdd\x1d'+struct.pack('<I',B))
r=random.Random(123)
U,Q,D,P=C.c_uint32,C.c_uint64,C.c_double,C.c_void_p
lib.narrow_double.restype=U
lib.normalize_significand.restype=Q
lib.parse_digits.restype=D
def buf(data=b''):
    out=C.create_string_buffer(data,64)
    u.mem_write(A,bytes(out))
    return out
for trial in range(512):
    n=r.getrandbits(64)
    assert run(0x438012,n&0xffffffff,n>>32)==lib.narrow_double(Q(n))
    u.reg_write(DI,0x43300000)
    value=run(0x438fbf,n&0xffffffff,n>>32)|(u.reg_read(DX)<<32)
    assert value==lib.normalize_significand(Q(n),1075)
    digits=str(n).encode()
    buf(digits)
    run(0x438f74,A,B)
    assert struct.pack('<d',lib.parse_digits(digits))==u.mem_read(B,8)
    x=struct.unpack('<d',struct.pack('<Q',n))[0]
    u.mem_write(A,struct.pack('<d',x))
    run(0x438ee4,A,B)
    f,i=D(x),D()
    lib.split_double(C.byref(f),C.byref(i))
    assert bytes(f)==u.mem_read(A,8) and bytes(i)==u.mem_read(B,8)
    x=r.choice([x,math.inf,-math.inf,math.nan,-math.nan])
    out=buf()
    assert run(0x438a6b,args=struct.pack('<dI',x,A))==lib.special_number(D(x),out)
    assert bytes(out)==u.mem_read(A,64)
    out=buf()
    e,w,size=r.randint(-308,308),r.randrange(6),r.randrange(8)
    assert run(0x438470,A,e,w,size)==lib.write_exponent(out,e,w,size)
    assert bytes(out)==u.mem_read(A,64)
    out=buf()
    point,frac=r.randrange(-8,12),r.randrange(20)
    u.mem_write(B,digits+b'\0')
    assert run(0x438513,A,B,point,frac)-A==lib.write_decimal(out,digits,point,frac)
    assert bytes(out)==u.mem_read(A,64)
    text=r.choice([b'.001',b'+.001',b'-.034',b'-51.00',b'390.000e+00',b'7.E-02'])
    out=buf(text)
    width=r.randrange(len(text),30)
    run(0x438576,A,len(text),width)
    lib.right_align(out,len(text),width)
    assert bytes(out)==u.mem_read(A,64)
    out=buf(text)
    flag,conv=trial%2,r.choice(b'eEgGf')
    u.mem_write(B+20,bytes([flag,conv]))
    run(0x438148,A,B)
    lib.trim_decimal(out,flag,conv)
    assert bytes(out)==u.mem_read(A,64)
    out=buf(struct.pack('<HHIHH',r.randrange(3),0,r.randrange(2),1,trial%32))
    assert run(0x438297,A)==lib.console_key(out)
    size=U(trial)
    put(0x48836c,trial)
    assert run(0x4381dd,99)==lib.reserve_thread_data(C.byref(size),99)
    assert size.value==get(0x48836c)
    run(0x438221)
    lib.reset_heap_block_size(C.byref(size))
    assert size.value==get(0x48834c)
print('512 samples per conversion, formatting, key event and storage helper.')
for name in ['runtime_floor','runtime_log2','runtime_log10','runtime_ln','scale_decimal']:
    getattr(lib,name).restype=D
for trial in range(256):
    x=r.uniform(1e-4,1000)
    for addr,fn in [(0x438b49,lib.runtime_ln),(0x438b55,lib.runtime_log10),(0x438b61,lib.runtime_log2),(0x438b6d,lib.runtime_floor)]:
        y=-x if addr==0x438b6d and trial%2 else x
        original=run(addr,args=struct.pack('<d',y),fp=True)
        actual=fn(D(y),None)
        assert abs(actual-original)<=2*math.ulp(original),(hex(addr),actual,original)
    e=r.randint(-320,310)
    expected=run(0x438bea,args=struct.pack('<di',x,e),fp=True)
    actual=lib.scale_decimal(D(x),e)
    assert actual==expected or abs(actual-expected)<=math.ulp(expected),(e,actual,expected)
print('256 samples per logarithm, floor and power scaling function.')

for e in (-2147483648,-1200,-1000,999,1000,1200):
    out=buf()
    assert run(0x438470,A,e,4,8)==lib.write_exponent(out,e,4,8)
    assert bytes(out)==u.mem_read(A,64)
for x in (1e300,1e-300,math.inf,math.nan):
    for e in (-524,-309,-250,250,309,524):
        original=run(0x438bea,args=struct.pack('<di',x,e),fp=True)
        actual=lib.scale_decimal(D(x),e)
        assert actual==original or (math.isfinite(original) and abs(actual-original)<=math.ulp(original)),(x,e,actual,original)
print('Matched boundary exponent fields and extreme decimal scales.')

def stub(addr,pop,fn):
    u.mem_write(addr,struct.pack('<BH',194,pop))
    def call(cpu,pc,size,data):
        result=fn(*(get(cpu.reg_read(SP)+4+i) for i in range(0,pop,4)))
        if result is not None:cpu.reg_write(AX,result)
    u.hook_add(UC_HOOK_CODE,call,begin=addr,end=addr)
def open_device(name,mode,share):
    trace.append((name,mode,share))
    return 33+share
def create(name,mode,share,sec,disp,flags,template):
    assert (sec,disp,flags,template)==(0,3,128,0)
    return open_device(bytes(u.mem_read(name,8)).split(b'\0')[0],mode,share)
stub(0x43b2f0,28,create)
for i in range(2):
    put(0x488184+i*4,0x750000+i*4)
    stub(0x750000+i*4,0,lambda k=i:trace.append((k,u.reg_read(AX))))
lock=C.CFUNCTYPE(None,U)(lambda arg:trace.append((0,arg)))
unlock=C.CFUNCTYPE(None,U)(lambda arg:trace.append((1,arg)))
opener=C.CFUNCTYPE(U,C.c_char_p,U,U)(open_device)
class Console(C.Structure):
    _fields_=[('input',U),('output',U),('lock',type(lock)),('unlock',type(unlock)),('open',type(opener))]
for addr,fn in [(0x4382c3,lib.open_console),(0x43832c,lib.console_input),(0x438337,lib.console_output)]:
    for i in range(4):
        state=Console(1 if i&1 else -1,2 if i&2 else -1,lock,unlock,opener)
        put(0x488374,state.input)
        put(0x488378,state.output)
        trace=[]
        result=run(addr)
        expected,trace=trace,[]
        actual=fn(C.byref(state))
        if addr!=0x4382c3:assert result==actual
        assert trace==expected and (state.input,state.output)==(get(0x488374),get(0x488378))
u.mem_map(0,4096)
put(0x488180,0x750010)
stub(0x750010,0,lambda:A)
for limit in [0x700000,0x708000,0x701000]:
    put(8,limit)
    put(A,0x701000)
    stored=U(0x701000)
    assert run(0x4381f2)==lib.stack_available(0x70fffc,limit,C.byref(stored))
    assert stored.value==get(A)
stub(0x42d61b,0,lambda:A if success else 0)
allocator=C.CFUNCTYPE(P,U)(lambda n:C.addressof(block) if success else 0)
lib.allocate_zeroed.restype=P
for success in [0,1]:
    for count in [0,1,4,15]:
        block=buf(b'X'*63)
        assert bool(run(0x43844d,count,4))==bool(lib.allocate_zeroed(count,4,allocator))
        assert bytes(block)==u.mem_read(A,64)
word=C.c_uint16
read=C.CFUNCTYPE(word)(lambda:u.reg_read(CW))
write=C.CFUNCTYPE(None,word)(lambda v:u.reg_write(CW,v))
for present in [0,1]:
    put(0x487f64,present)
    for mask in [0,0xc00,0x300,0xf00]:
        u.reg_write(CW,0x37f)
        result=run(0x438244,0x87f,mask)
        u.reg_write(CW,0x37f)
        assert result==lib.control_fp(present,0x87f,mask,read,write)
print('12 console traces, 3 stack limits, 8 allocations and 8 FP control cases.')
