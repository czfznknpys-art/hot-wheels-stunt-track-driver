"""Check the state changes between device polling and external callback effects."""
import ctypes as C, hashlib, random, struct, sys
from pathlib import Path
from unicorn import Uc,UC_ARCH_X86,UC_MODE_32,UC_HOOK_CODE
from unicorn.x86_const import UC_X86_REG_ESP as SP, UC_X86_REG_EIP as IP
class Menu(C.Structure):
    _fields_=[('x',C.c_float),('y',C.c_float)]+[(k,C.c_int32) for k in
        ('dx','dy','rate')]+[(k,C.c_uint32) for k in
        ('keyboard','pad','down','latched','blocked','changing','primary','secondary','exit','tick')]
lib=C.CDLL(sys.argv[2])
lib.update_menu_input.argtypes=[C.POINTER(Menu),C.c_uint32]
exe=Path(sys.argv[1]).read_bytes()
assert hashlib.sha256(exe).hexdigest()=='a938949d705e2e06af80c22bdd76b10b52df811342e5a5b28bc23ba716903850'
u=Uc(UC_ARCH_X86,UC_MODE_32)
u.mem_map(0x400000,0x400000)
u.mem_write(0x410000,exe[1024:1024+177152])
u.mem_write(0x440000,exe[0x2b800:0x75400])
def write(a,v):u.mem_write(a,struct.pack('<I',v&0xffffffff))
def read(a):return struct.unpack('<I',u.mem_read(a,4))[0]
actions={0x41d8c4:1,0x42921c:2,0x417b68:4}
def called(cpu,a,size,x): trace.append(actions[a])
for addr in [0x4284bc,0x42835c,0x425854,0x41b274,0x41aea0,0x4260dc,*actions]:
    u.mem_write(addr,b'\xc2\x08\x00' if addr==0x417b68 else b'\xc3')
    if addr in actions:u.hook_add(UC_HOOK_CODE,called,begin=addr,end=addr)
write(0x6a0108,0x750000)
u.mem_write(0x750000,b'\xb8'+struct.pack('<I',24681357)+b'\xc3')
write(0x710000,0x780000)
downs=[0xb56c,0xb1e0,0xb250,0xb588,0xb570,0xb24c,0xb58c,0xb170,0xb258,0xb1e8,0xb204,0xb1b4]
edges=[0xba08,0xb67c,0xb6ec,0xba24,0xba0c,0xb6e8,0xba28,0xb60c,0xb6f4,0xb684,0xb6a0,0xb650]
randomizer=random.Random(1998)
for trial in range(4096):
    r=randomizer.randrange
    s=Menu(r(641)+0.25,r(481)+0.5,r(-70,71),r(-70,71),r(1,121),r(16),r(16),
           trial,r(4096) if trial%2 else 4095,r(2),r(2),r(2),r(2),r(2),r(50000))
    for bits,locations in [(s.down,downs),(s.latched,edges),(s.keyboard,[0xb48c,0xb4ac,0xb498,0xb4a0]),
                           (s.pad,[0xb578,0xb57c,0xb580,0xb584])]:
        for bit,loc in enumerate(locations):write(0x5f0000+loc,(bits>>bit)&1)
    u.mem_write(0x48544c,struct.pack('<ff',s.x,s.y))
    fields={0x5fc410:'dx',0x5fc414:'dy',0x485428:'rate',0x5f9bf8:'blocked',0x5f9cb0:'changing',
            0x5f9c4c:'primary',0x5f9c94:'secondary',0x5f9c50:'exit',0x5f9cac:'tick'}
    for addr,k in fields.items():write(addr,getattr(s,k))
    trace=[]
    u.reg_write(SP,0x710000)
    u.emu_start(0x41e5cc,0x780000,count=1000)
    assert u.reg_read(IP)==0x780000 and u.reg_read(SP)==0x710004
    events=lib.update_menu_input(C.byref(s),24681357)
    assert sum(trace)==events,(trial,trace,events)
    assert u.mem_read(0x48544c,8)==struct.pack('<ff',s.x,s.y),(trial,s.x,s.y)
    for addr,k in fields.items():assert read(addr)==getattr(s,k),(trial,k)
    assert sum(read(0x5f0000+loc)<<bit for bit,loc in enumerate(edges))==s.latched,trial
print('4096 input comparisons passed')
