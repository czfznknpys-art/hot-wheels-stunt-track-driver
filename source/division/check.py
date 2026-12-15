"""Exercise the complete Watcom x87 dispatcher including raw x87 fields."""
import ctypes as C,struct,sys,hashlib,math
from pathlib import Path
from unicorn import *
from unicorn.x86_const import *
exe=Path(sys.argv[1]).read_bytes()
assert hashlib.sha256(exe).hexdigest()=='a938949d705e2e06af80c22bdd76b10b52df811342e5a5b28bc23ba716903850'
if not __debug__: raise SystemExit("Assertions required")
if len(sys.argv)==4:
    sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'lift'))
    from layout import State,regnames
    step=C.CDLL(sys.argv[2]).step
    step.argtypes=[C.POINTER(State)]
    step.restype=None
class Division(C.Structure):
    _fields_=[('reg',C.c_longdouble*8),('top',C.c_uint)]
divide=C.CDLL(sys.argv[-1]).divide_registers
divide.argtypes=[C.POINTER(Division),C.c_uint]
origin=0x4394ef
stack=0x710000
done=0x780000
mem=C.create_string_buffer(0x800000)
u=Uc(UC_ARCH_X86,UC_MODE_32)
u.mem_map(0, len(mem))
def put(address,data):
    u.mem_write(address,data)
    C.memmove(C.addressof(mem)+address,data,len(data))
put(0x410000,exe[1024:1024+177152])
put(0x440000,exe[0x2b800:0x75400])
targets=struct.unpack('<64I',u.mem_read(0x489a5c,256))
if len(sys.argv)==4:
    registers=[globals()['UC_X86_REG_'+n.upper()] for n in regnames]
clean=u.context_save()
def test(index,seed):
    s=State()
    s.pc=origin;s.mem=C.addressof(mem);s.size=len(mem)
    s.esp=stack;s.eax=index;s.cw=895
    s.top=seed%8
    u.context_restore(clean)
    put(stack-256,bytes(256)+struct.pack('<I',done))
    u.reg_write(UC_X86_REG_FPCW,s.cw)
    u.reg_write(UC_X86_REG_FPSW,s.top<<11)
    for reg,n in zip(registers,regnames):
        if n not in ('eax','esp'):setattr(s,n,0x3400+seed*123)
        u.reg_write(reg,getattr(s,n))
    for j in range(8):
        s.fp[j]=(1+j+seed/8)*(-1 if seed&j&1 else 1)
        f,e=math.frexp(abs(s.fp[j]))
        u.reg_write(UC_X86_REG_FP0+j,(int(f*2**64),e+16382+(32768 if s.fp[j]<0 else 0)))
    portable=Division(s.fp,s.top)
    invalid=index%8 in (1,3)
    assert divide(C.byref(portable),index)==int(invalid)
    try:u.emu_start(origin,done,count=300)
    except UcError as e:
        assert invalid and e.errno==UC_ERR_INSN_INVALID,(index,e)
    for j in range(300):
        if s.stop or s.pc==done:break
        step(C.byref(s))
        if j==1:assert s.pc==targets[index]
    assert s.pc==u.reg_read(UC_X86_REG_EIP)==(targets[index]+3 if invalid else done),(index,hex(s.pc),s.stop)
    assert s.stop==(4 if invalid else 0)
    for reg,n in zip(registers,regnames):
        assert getattr(s,n)==u.reg_read(reg),(index,n,hex(getattr(s,n)),hex(u.reg_read(reg)))
    assert s.esp==stack+(0 if invalid else 4)
    assert u.mem_read(stack,4)==mem[stack:stack+4]==struct.pack('<I',done)
    assert s.top==(u.reg_read(UC_X86_REG_FPSW)>>11)&7
    for j in range(8):
        mant,exp=u.reg_read(UC_X86_REG_FP0+j)
        ref=math.ldexp(float(mant),(exp&32767)-16383-63)*(-1 if exp&32768 else 1)
        assert s.fp[j]==ref,(index,j,s.fp[j],ref)
    assert portable.top==s.top
    # A pop invalidates the original ST(0).
    for offset in range(7 if index%8 in (5,7) else 8):
        j=(s.top+offset)&7
        assert portable.reg[j]==s.fp[j],(index,j,portable.reg[j],s.fp[j])
    if invalid:
        assert mem[s.pc:s.pc+2]==bytes([205,6])
        assert mem[stack-44:stack]==u.mem_read(stack-44,44)==bytes(44)
if len(sys.argv)==4:
    for seed in range(8):
        for index in range(64):test(index,seed)
    print("512 dispatcher paths passed, including 128 INT 6 paths through all 16 reserved selectors")

# Use explicit x87 fields for the portable interface. Unlike the legacy
# ctypes adapter, these comparisons preserve all 64 significand bits.
class Extended80(C.Structure):
    _fields_=[('m',C.c_uint64),('se',C.c_uint16)]
class Stack80(C.Structure):
    _fields_=[('reg',Extended80*8),('top',C.c_uint)]
raw_divide=C.CDLL(sys.argv[-1]).divide_registers80
raw_divide.argtypes=[C.POINTER(Stack80),C.c_uint]
def raw_test(selector,top,numerator,denominator):
    s=Stack80()
    s.top=top
    for j in range(8):s.reg[j]=Extended80(1<<63,16383)
    other=(top+selector//8)&7
    s.reg[top]=Extended80(*numerator)
    s.reg[other]=Extended80(*denominator)
    u.context_restore(clean)
    put(stack-256,bytes(256)+struct.pack('<I',done))
    u.reg_write(UC_X86_REG_FPCW,0x37f)
    u.reg_write(UC_X86_REG_FPSW,top<<11)
    u.reg_write(UC_X86_REG_ESP,stack)
    u.reg_write(UC_X86_REG_EAX,selector)
    for j,x in enumerate(s.reg):
        u.reg_write(UC_X86_REG_FP0+j,(x.m,x.se))
    status=raw_divide(C.byref(s),selector)
    try:u.emu_start(origin,done,count=300)
    except UcError as err:
        assert err.errno==UC_ERR_INSN_INVALID and status==1
    assert status==int(selector%8 in (1,3))
    assert u.reg_read(UC_X86_REG_EIP)==(targets[selector]+3 if status else done)
    assert s.top==(u.reg_read(UC_X86_REG_FPSW)>>11)&7
    for i in range(7 if selector%8 in (5,7) else 8):
        j=(s.top+i)&7
        expected=u.reg_read(UC_X86_REG_FP0+j)
        got=(s.reg[j].m,s.reg[j].se)
        assert got==expected,(selector,top,numerator,denominator,j,expected,got)

import random
rng=random.Random(394)
unit=1<<63
for selector in range(64):
    for top in range(8):
        for _ in range(4):
            raw_test(selector,top,(rng.getrandbits(63)|unit,rng.randint(1,32766)),
                     (rng.getrandbits(63)|unit,rng.randint(1,32766)|32768))
for pattern in range(16):
    for exp in (1,16383):
        for i in range(16):
            raw_test(8,i&7,(unit|rng.getrandbits(63),exp),
                     (unit|(pattern<<59)|(7<<56)|rng.getrandbits(56),16383))
for x in [(0,0),(0,32768),(unit,32767),(unit,16383),(1,0),(unit-1,0)]:
    for y in [(0,0),(0,32768),(unit,32767),(unit,16383),(1,0),(unit-1,0)]:
        raw_test(8,0,x,y)
for i in range(512):
    raw_test(8,i&7,(unit|rng.getrandbits(63),rng.choice([1,2,16400,32766])),
             (rng.randint(1,unit-1),0))
print('3108 binary80 dispatcher paths passed at full precision')
