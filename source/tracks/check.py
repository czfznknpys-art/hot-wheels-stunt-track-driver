import ctypes as C,sys,struct,hashlib
from pathlib import Path
from unicorn import *
from unicorn.x86_const import *
class Config(C.Structure):
    _fields_=[(n,C.c_uint32) for n in 'requested selected garage target remaining parameter'.split()]+[('base',C.c_char*40),('video',C.c_char*120),('scene',C.c_char*120)]
lib=C.CDLL(sys.argv[2])
exe=Path(sys.argv[1]).read_bytes()
assert hashlib.sha256(exe).hexdigest()=='a938949d705e2e06af80c22bdd76b10b52df811342e5a5b28bc23ba716903850'
u=Uc(UC_ARCH_X86,UC_MODE_32)
u.mem_map(0x400000,0x400000)
u.mem_write(0x410000,exe[1024:1024+177152])
u.mem_write(0x440000,exe[0x2b800:0x75400])
def number(a):return struct.unpack('<I',u.mem_read(a,4))[0]
def string(a):return bytes(u.mem_read(a,120)).split(bytes(1))[0]
def service(cpu,a,size,unused):
    if a==0x411608:cpu.reg_write(UC_X86_REG_EAX,0x720000)
    elif a==0x433a41:
        sp=u.reg_read(UC_X86_REG_ESP)
        result=string(number(sp+8))%string(number(sp+12))
        u.mem_write(number(sp+4),result+bytes(1))
        cpu.reg_write(UC_X86_REG_EAX,len(result))
    else:ids.append(u.reg_read(UC_X86_REG_EAX))
for a in (0x411608,0x433a41,0x41a920):
    u.mem_write(a,b'\xc3')
    u.hook_add(UC_HOOK_CODE,service,begin=a,end=a)
for path in (b'',b'DATA',b'D:\\CDROM\\DATA',b'x'*34):
    for index in [*range(9),0xffffffff]:
        ids=[]
        c=Config(parameter=99)
        u.mem_write(0x5f73d0,struct.pack('<I',99))
        u.mem_write(0x720000,path+bytes(1))
        u.mem_write(0x710000,struct.pack('<I',0x780000))
        u.reg_write(UC_X86_REG_EAX,index)
        u.reg_write(UC_X86_REG_ESP,0x710000)
        u.emu_start(0x41a644,0x780000,count=4000)
        assert u.reg_read(UC_X86_REG_EIP)==0x780000
        assert lib.track_config(C.byref(c),index,path)
        assert ids==[c.selected]
        assert (c.requested,c.garage,c.target,c.remaining,c.parameter)==tuple(number(a) for a in [0x5f73d4,0x5f760c,0x5f7318,0x5f731c,0x5f73d0]),index
        assert (c.base,c.video,c.scene)==tuple(string(a) for a in [0x5f7614,0x5f763c,0x5f76b4])
assert not lib.track_config(C.byref(c),0,b'x'*35)
assert not lib.track_records(None,b'',0)
print('40 track configuration and path comparisons passed')

# Verify signed little-endian fields even when the source is unaligned.
fields = (-2**31, -1, 0, 1, 2**31-1, 0x12345678) * 6000
payload = C.create_string_buffer(b'x' + struct.pack('<36000i', *fields))
rows = (C.c_int32 * 36000)()
assert not lib.track_records(rows, C.byref(payload, 1), 143999)
assert lib.track_records(rows, C.byref(payload, 1), 144000)
assert tuple(rows) == fields
print('3000 unaligned track records decoded correctly')
