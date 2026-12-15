import ctypes as C, hashlib, random, struct, sys
from pathlib import Path
from unicorn import Uc, UC_ARCH_X86, UC_MODE_32, UC_HOOK_CODE
from unicorn.x86_const import UC_X86_REG_ESP as SP, UC_X86_REG_EAX as A, UC_X86_REG_EIP as IP, UC_X86_REG_FPCW as CW
class Sound(C.Structure):
    _fields_=[('value',C.c_uint32),('index',C.c_uint32),('changed',C.c_uint32),('path',C.c_char*256)]
class Obj(C.Structure):
    _fields_=[('frames',C.c_void_p)]+[(k,C.c_int32) for k in ('x','y','frame','kind','action')]
class Selection(C.Structure):
    _fields_=[(k,C.c_uint32) for k in ('dragged','active','frame','pending','pressed')]+[('x',C.c_float),('y',C.c_float)]
lib=C.CDLL(sys.argv[2])
exe=Path(sys.argv[1]).read_bytes()
assert hashlib.sha256(exe).hexdigest()=='a938949d705e2e06af80c22bdd76b10b52df811342e5a5b28bc23ba716903850'
u=Uc(UC_ARCH_X86,UC_MODE_32)
u.mem_map(0x400000,0x400000)
u.mem_write(0x410000,exe[1024:1024+177152])
u.mem_write(0x440000,exe[0x2b800:0x75400])
def put(a,*v):u.mem_write(a,struct.pack('<'+'I'*len(v),*[x&0xffffffff for x in v]))
def invoke(a):
    u.reg_write(SP,0x710000)
    put(0x710000,0x780000)
    u.reg_write(CW,0x37f)
    u.emu_start(a,0x780000,count=10000)
    assert u.reg_read(IP)==0x780000
for i in [*range(8),10]:
    for previous in (i,12):
        for reduced in (0,1):
            s=Sound(0,previous,0)
            put(0x5f725c,reduced)
            put(0x5f74d0,0,previous,0)
            u.reg_write(A,i)
            invoke(0x41a920)
            assert lib.select_sound(C.byref(s),i,reduced)
            assert u.mem_read(0x5f74d0,12)==bytes(s)[:12]
            assert bytes(u.mem_read(0x5f768c,256)).split(b'\0')[0]==s.path
print('36 sound selection comparisons passed')
def record(cpu,a,size,arg):
    original.append(struct.unpack('<iiII',cpu.mem_read(cpu.reg_read(SP)+4,16)))
u.mem_write(0x410544,b'\xc3')
u.hook_add(UC_HOOK_CODE,record,begin=0x410544,end=0x410544)
cb=C.CFUNCTYPE(None,C.c_int,C.c_int,C.c_uint,C.c_uint)(lambda *args: recovered.append(args))
rng=random.Random(98)
r=rng.randrange
put(0x5f9c8c,0)
put(0x486824,0x610000)
frames=(C.c_uint32*6)(*range(100,106))
u.mem_write(0x620000,bytes(frames))
for trial in range(512):
    count=r(1,16)
    put(0x48682c,count)
    objects=(Obj*count)()
    for i in range(count):
        p=0x610000+88*i
        o=objects[i]
        if r(4):o.frames=C.addressof(frames)
        o.x,o.y,o.frame,o.kind,o.action=r(-10,640),r(-10,480),r(6),r(2,4),r(2,4)
        put(p+0x20,0x620000 if o.frames else 0)
        put(p+0x28,o.x,o.y)
        put(p+0x3c,o.frame)
        put(p+0x44,o.kind)
        put(p+0x50,o.action)
    s=Selection(r(count),r(2),r(6),r(2),r(count),r(640)+0.75,r(480)+0.5)
    for a,v in [(0x5f9cbc,s.dragged),(0x5f9c60,s.active),(0x5f9cc8,s.frame),
                (0x5f9c40,s.pending),(0x5f9c34,s.pressed)]:put(a,v)
    u.mem_write(0x48544c,struct.pack('<ff',s.x,s.y))
    original=[]; recovered=[]
    invoke(0x4214a0)
    lib.draw_menu_objects(objects,count,C.byref(s),cb)
    assert recovered==original,(trial,recovered,original)
print('512 menu draw-list comparisons passed')
