"""Isolated comparisons to the retail executable, using its register convention."""
from pathlib import Path
import ctypes as C, random, struct, sys, subprocess, tempfile, hashlib
from unicorn import Uc, UC_ARCH_X86, UC_MODE_32
from unicorn.x86_const import UC_X86_REG_EAX as AX, UC_X86_REG_EDX as DX, UC_X86_REG_EBX as BX, UC_X86_REG_ESP as SP, UC_X86_REG_EIP as IP, UC_X86_REG_FPCW as CW
if not __debug__: raise RuntimeError("Enable assertions")
root=Path(__file__).resolve().parent
exe=Path(sys.argv[1]).read_bytes()
assert hashlib.sha256(exe).hexdigest()=='a938949d705e2e06af80c22bdd76b10b52df811342e5a5b28bc23ba716903850'
with tempfile.TemporaryDirectory() as d:
    so=d+'/late.so'
    subprocess.run(['cc','-std=c11','-Wall','-Wextra','-Werror','-pedantic','-shared','-fPIC','-O2',
                    str(root/'late.c'),'-lm','-o',so],check=True)
    lib=C.CDLL(so)
u=Uc(UC_ARCH_X86,UC_MODE_32)
u.mem_map(0x400000,0x400000)
u.mem_write(0x410000,exe[1024:1024+177152])
u.mem_write(0x440000,exe[0x2b800:0x75400])
u.reg_write(CW,0x37f)
A,B,F=0x720000,0x721000,0x722000
u.mem_write(0x780000,b'\xdd\x1d'+struct.pack('<I',F))
counts={}
def run(addr,a=0,d=0,b=0,args=b''):
    for reg,v in [(AX,a),(DX,d),(BX,b),(SP,0x710000)]:u.reg_write(reg,v)
    u.mem_write(0x710000,struct.pack('<I',0x780000)+args)
    u.emu_start(addr,0x780000,count=10000)
    assert u.reg_read(IP)==0x780000 and u.reg_read(SP)==0x710004+len(args),hex(addr)
    counts[addr]=counts.get(addr,0)+1
    if args:
        u.emu_start(0x780000,0x780006)
        return struct.unpack('<d',u.mem_read(F,8))[0]
    return C.c_int(u.reg_read(AX)).value
r=random.Random(7)
lib.round_unsigned.restype=C.c_uint64
lib.extract_exponent.restype=lib.fraction_part.restype=C.c_double
lib.scan_class.restype=C.c_void_p
for i in range(256):
    spec=C.create_string_buffer(bytes([i])+b'ab]tail')
    bits=C.create_string_buffer(32)
    u.mem_write(A,bytes(spec))
    assert run(0x43606a,A,B)-A==lib.scan_class(spec,bits)-C.addressof(spec)
    assert bytes(u.mem_read(B,32))==bytes(bits)
    counter=C.c_uint32(i**3)
    u.mem_write(0x488270,struct.pack('<I',counter.value))
    assert run(0x436d18)==lib.increment_serial(C.byref(counter))
    u.mem_write(0x69631c,struct.pack('<II',4,A))
    u.mem_write(0x488278,struct.pack('<I',i%6))
    handles=(C.c_uint32*4)(i%2,i%3,i%4,i%5)
    u.mem_write(A,bytes(handles))
    class Files(C.Structure):
        _fields_=[('g',C.c_void_p),('handles',C.c_void_p),('mode',C.c_void_p),
                  ('count',C.c_uint32),('capacity',C.c_uint32),('type',C.c_void_p)]
    files=Files(None,C.addressof(handles),None,4,i%6,None)
    assert run(0x436b5b)==lib.descriptors_full(C.byref(files))
    u.mem_write(0x4882cc,struct.pack('<I',B))
    modes=(C.c_uint32*4)()
    files.mode=C.addressof(modes)
    files.capacity=4
    u.mem_write(0x488278,struct.pack("<I",4))
    x=i*65537
    lib.set_file_mode(C.byref(files),i%4,x)
    run(0x436e8f,i%4,x)
    assert struct.unpack('<I',u.mem_read(B+i%4*4,4))[0]==modes[i%4]
    lib.file_mode.restype=C.c_uint32
    assert (run(0x436e3a,i%4)&0xffffffff)==lib.file_mode(C.byref(files),i%4)
    assert run(0x4366ae,i)==lib.hex_digit(i)
    assert run(0x437f8a,i)==lib.upper_ascii(i)
    for fn,va in [(lib.create_access,0x436d2a),(lib.open_access,0x436d57)]:
        x,y=C.c_uint32(),C.c_uint32()
        fn(i,C.byref(x),C.byref(y))
        run(va,i,A,B)
        assert struct.unpack('<I',u.mem_read(A,4))[0]==x.value
        assert struct.unpack('<I',u.mem_read(B,4))[0]==y.value
    run(0x436d83,i,A)
    assert struct.unpack('<I',u.mem_read(A,4))[0]==lib.share_access(i)
    x=r.getrandbits(32)
    u.mem_write(A-4,struct.pack('<I',x))
    assert run(0x4366fb,A)==lib.allocation_payload(x)
    s,t=b'Test'+bytes([i,0]),b'tEsT'+bytes([i%80,0])
    u.mem_write(A,s)
    u.mem_write(B,t)
    assert run(0x436db2,A,B)==lib.compare_folded(s,t)
    out=C.create_string_buffer(64)
    radix=i%35+2
    for fn,va in [(lib.format_unsigned,0x437e89),(lib.format_unsigned,0x437f25),
                  (lib.format_signed,0x437ed3),(lib.format_signed,0x437f6f)]:
        fn(x,out,radix)
        assert run(va,x,A,radix)==A
        assert bytes(u.mem_read(A,len(out.value)+1))==out.value+b'\0'
    n=r.getrandbits(64)
    u.mem_write(A,struct.pack('<Q',n))
    width=i%25+1
    lib.fixed_digits(C.c_uint64(n),out,width)
    run(0x4392b5,A,B,width)
    assert bytes(u.mem_read(B,width+1))==out.value+b'\0'
    guess=i%20+1
    assert run(0x439210,guess,A)==lib.digit_correction(guess,C.c_uint64(n))
    x=i+0.5 if i%2 else r.random()*(2**(i%64))
    u.mem_write(A,struct.pack('<d',x))
    run(0x43924a,A,B)
    assert struct.unpack('<Q',u.mem_read(B,8))[0]==lib.round_unsigned(C.c_double(x))
    x=-x if i&4 else x
    args=struct.pack('<dI',x,B)
    e=C.c_int()
    assert run(0x439af4,args=args)==lib.extract_exponent(C.c_double(x),C.byref(e))
    assert struct.unpack('<i',u.mem_read(B,4))[0]==e.value
    v=C.c_double()
    assert run(0x4391f6,args=args)==lib.fraction_part(C.c_double(x),C.byref(v))
    assert struct.unpack('<d',u.mem_read(B,8))[0]==v.value
    assert run(0x439d1f,i)==(0x487f68+26*i if i<4 else 0)
    assert run(0x439d1a,i)==run(0x439dcb,i)==lib.default_handler(None)
print(len(counts),'entries,',sum(counts.values()),'retail calls agree')
with tempfile.TemporaryDirectory() as d:
    subprocess.run(['cc','-std=c11','-Wall','-Wextra','-Werror','-pedantic','-O2','-x','c',
                    str(root/'exercise.inc'),'-lm','-o',d+'/test'],check=True)
    subprocess.run([d+'/test'],check=True)
print('Scanner, startup, signal, heap, gates, files, thread, log and division checks passed')
