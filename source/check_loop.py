"""Compare loop event order and timing with the original body for scripted inputs."""
import ctypes as C, hashlib, struct, sys
from pathlib import Path
from unicorn import Uc, UC_ARCH_X86, UC_MODE_32, UC_HOOK_CODE
from unicorn.x86_const import UC_X86_REG_ESP as SP, UC_X86_REG_EAX as A, UC_X86_REG_EBX as B, UC_X86_REG_ECX as CX, UC_X86_REG_EDX as D, UC_X86_REG_EIP as IP, UC_X86_REG_FPCW as CW
class Menu(C.Structure):
    _fields_=[('x',C.c_float),('y',C.c_float)]+[(k,C.c_int32) for k in
        ('dx','dy','rate')]+[(k,C.c_uint32) for k in
        ('keyboard','pad','down','latched','blocked','changing','primary','secondary','exit','tick')]
class Loop(C.Structure):
    _fields_=[('menu',Menu)]+[(k,C.c_uint32) for k in
        'started previous deadline frames last pending sampled due event visible present transient width height'.split()]+[('screen',C.c_void_p)]
lib=C.CDLL(sys.argv[2])
u=Uc(UC_ARCH_X86,UC_MODE_32)
u.mem_map(0x400000,0x400000)
exe=Path(sys.argv[1]).read_bytes()
assert hashlib.sha256(exe).hexdigest()=='a938949d705e2e06af80c22bdd76b10b52df811342e5a5b28bc23ba716903850'
u.mem_write(0x410000,exe[1024:1024+177152])
u.mem_write(0x440000,exe[0x2b800:0x75400])
def put(a,n):u.mem_write(a,struct.pack('<I',n&0xffffffff))
def get(a):return struct.unpack('<I',u.mem_read(a,4))[0]
def ticks():
    global now
    now+=step
    trace.append(('tick',now))
    return now
def pump():
    global remaining
    remaining-=1
    trace.append(('pump',))
    return int(remaining>=0)
def hook(cpu,site,size,name):
    r=cpu.reg_read
    sp=r(SP)
    if name=='tick':cpu.reg_write(A,ticks())
    elif name=='pump':cpu.reg_write(A,pump())
    elif name=='format':
        t=f'{get(sp+12)}x{get(sp+16)}'
        cpu.mem_write(get(sp+4),t.encode()+bytes(1))
        cpu.reg_write(A,len(t))
    elif name=='glyph':trace.append((name,r(A),r(D),r(B),r(CX)))
    elif name=='cursor':trace.append((name,get(sp+4),get(sp+8),get(sp+12)))
    elif name in ('begin','delayed'):trace.append((name,r(A)))
    else:trace.append((name,))
callbacks={'tick':0x760000,'begin':0x41a920,'pump':0x415434,'input':0x41e5cc,
'audio':0x41b7ac,'service':0x413ac0,'dispatch':0x41fc68,'delayed':0x4240fc,
'glyph':0x426c24,'cursor':0x410544,'present':0x414e88,'black':0x415694,'format':0x433a41}
put(0x6a0108,callbacks['tick'])
for name,addr in callbacks.items():
    u.mem_write(addr,b'\xc2\x08\x00' if name=='glyph' else b'\xc3')
    u.hook_add(UC_HOOK_CODE,hook,name,begin=addr,end=addr)
fns=[]
for name in list(callbacks)[:-1]:
    if name in ('tick','pump'):
        fn=C.CFUNCTYPE(C.c_uint32)(ticks if name=='tick' else pump)
    elif name in ('input','dispatch'):
        fn=C.CFUNCTYPE(None,C.c_void_p)(lambda g,n=name: trace.append((n,)))
    else:
        nargs={'begin':1,'delayed':1,'glyph':4,'cursor':3}.get(name,0)
        fn=C.CFUNCTYPE(None,*([C.c_uint32]*nargs))(lambda *a,n=name:trace.append((n,*a)))
    fns.append(fn)
services=(C.c_void_p*len(fns))(*(C.cast(fn,C.c_void_p) for fn in fns))
state={'started':0x5f74cc,'previous':0x5f9bfc,'deadline':0x5fb140,'frames':0x5f9bf0,
       'last':0x5f9c00,'pending':0x5f9c40,'sampled':0x5f979c,'due':0x5f9c38,'event':0x5f9c34,
       'visible':0x485434,'present':0x5f9efc,'transient':0x5f9c30,'width':0x5f9c04,'height':0x5f9c08}
menu={'rate':0x485428,'changing':0x5f9cb0,'tick':0x5f9cac,'exit':0x5f9c50,
      'primary':0x5f9c4c,'secondary':0x5f9c94,'blocked':0x5f9bf8}
for trial in range(256):
    step=1+trial%17
    g=Loop()
    g.menu.x=13.875
    g.menu.y=44.75
    g.menu.rate=60
    g.menu.primary=g.menu.secondary=g.transient=1
    g.menu.blocked=(trial>>1)&1
    g.menu.changing=(trial>>2)&1
    g.menu.tick=300 if trial&8 else 1000
    g.pending=(trial>>4)&1
    g.due=1060
    g.event=123
    g.width,g.height=640,480
    g.visible=trial&1
    g.present=0x600000 if trial&32 else 0
    g.menu.exit=int(trial%19==0)
    for addr,field in [(state,g),(menu,g.menu)]:
        for key,loc in addr.items():put(loc,getattr(field,key))
    u.mem_write(0x48544c,struct.pack('<ff',g.menu.x,g.menu.y))
    put(0x5b44a0,0)
    put(0x710000,0x780000)
    u.reg_write(SP,0x710000)
    u.reg_write(CW,0x37f)
    trace=[]; now=1000; remaining=trial//64+1
    u.emu_start(0x41d21c,0x780000,count=20000)
    assert u.reg_read(IP)==0x780000
    expected=trace
    trace=[]; now=1000; remaining=trial//64+1
    lib.game_loop(C.byref(g),services)
    assert trace==expected,(trial,trace[:24],expected[:24])
    for addr,field in [(state,g),(menu,g.menu)]:
        for key,loc in addr.items():
            assert get(loc)==getattr(field,key),(trial,key,get(loc),getattr(field,key))
print('256 game loop comparisons passed')
