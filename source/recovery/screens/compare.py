"""Check service boundaries against the retail executable. Invoked by check.py."""
import ctypes as C
from random import Random
import struct
from unicorn import Uc, UC_ARCH_X86, UC_MODE_32, UC_HOOK_CODE
from unicorn.x86_const import UC_X86_REG_EAX as AX, UC_X86_REG_EBX as BX, UC_X86_REG_ECX as CX, UC_X86_REG_EDX as DX, UC_X86_REG_ESP as SP

I=C.c_int
P=C.c_void_p
CB=C.CFUNCTYPE
Void=CB(None)
rng=Random(374)
cpu=Uc(UC_ARCH_X86,UC_MODE_32)
cpu.mem_map(0x400000,0x600000)
cpu.mem_write(0x410000,image[0x400:0x2b800])
cpu.mem_write(0x440000,image[0x2b800:0x75400])
def put(addr,v):
    cpu.mem_write(addr,struct.pack('<I',v & 0xffffffff))
def get(addr):
    return struct.unpack('<i',cpu.mem_read(addr,4))[0]
def text(addr):
    return bytes(cpu.mem_read(addr,192)).split(b'\0')[0]
def execute(addr,ax=0,dx=0):
    cpu.mem_write(0x900000,struct.pack('<I',0x400000))
    for reg,val in [(AX,ax),(DX,dx),(BX,0),(CX,0),(SP,0x900000)]:
        cpu.reg_write(reg,val)
    cpu.emu_start(addr,0x400000,count=200000)
    assert cpu.reg_read(SP)==0x900004
    return cpu.reg_read(AX)
def hook(u,addr,size,fn):
    fn()
def replace(addr,fn,pop=0):
    cpu.mem_write(addr, b'\xc2'+struct.pack('<H',pop))
    cpu.hook_add(UC_HOOK_CODE,hook,fn,addr,addr)
def record(addr,ret=None,pop=0):
    def emit():
        guest.append(addr)
        if ret is not None: cpu.reg_write(AX,ret)
    replace(addr,emit,pop)
def cb(addr):
    return Void(lambda: native.append(addr))
def init(fields,values):
    for addr,value in zip(fields,values): put(addr,value)
def compare(fields,values):
    assert [get(a) for a in fields]==list(values), (fields,[get(a) for a in fields],list(values))

native=[]
guest=[]
# Compare input edges including both wall toggle branches.
for addr in [0x4284bc,0x41c298,0x42f998,0x4337fc,0x42fb24,0x419a30]:
    record(addr)
record(0x430bf8,77)
record(0x42f894,19,16)
record(0x430c00,1)
record(0x43379c,None,16)
def pump():
    guest.append(0x415434)
    cpu.reg_write(AX,pumping)
replace(0x415434,pump)
class Wall(C.Structure):
    _fields_=[('data',I*12)]+[(name,P) for name in
      'load error object lamp shared set_shared group remove basis angles shade mode prepare'.split()]
wall=Wall()
keep=[]
def attach(name,addr,args,result=None,extra=None):
    def emit(*values):
        native.append(addr)
        return result
    ptr=CB(I if result is not None else None,*([I]*args))(emit)
    keep.append(ptr)
    setattr(wall,name,C.cast(ptr,P))
attach('object',0x42f894,5,19)
attach('shared',0x430c00,1,1)
attach('set_shared',0x4337fc,2)
attach('group',0x42fb24,2)
attach('remove',0x42f998,1)
attach('basis',0x43379c,8)
attach('prepare',0x419a30,0)
key_global=[0x5fb250,0x5fb170,0x5fb258,0x5fb204,0x5fb1b0,0x5fb480,0x5fb1d0]
flags=[0x5f7264,0x5f73d8,0x5f75b4,0x5d3d58,0x5f75bc,0x5f7268,0x5f760c,0x5f732c]
for case in range(512):
    state=(I*32)(*(rng.randrange(2) for _ in flags))
    init(flags,state)
    pumping=rng.randrange(2)
    keys=(I*14)(*(rng.randrange(2) for _ in range(14)))
    for i,addr in enumerate(key_global):
        put(addr,keys[2*i])
        if i>=2: put(addr+0x49c,keys[2*i+1])
    for idx,addr in [(0,0x480f64),(7,0x480f5c),(10,0x5f7278),(11,0x5d3c28)]:
        wall.data[idx]=rng.randrange(2)
        put(addr,wall.data[idx])
    guest.clear()
    native.clear()
    execute(0x41a374)
    lib.run_keys(state,keys,cb(0x4284bc),CB(I)(lambda: native.append(0x415434) or pumping),cb(0x41c298),C.byref(wall))
    compare(flags,state[:8])
    compare([a+0x49c for a in key_global[2:]],keys[5::2])
    compare([0x480f64,0x480f5c,0x5f7278,0x5d3c28],[wall.data[i] for i in (0,7,10,11)])
    assert [a for a in guest if a!=0x430bf8]==native
print('512 menu and race input traces matched, including pause edges and wall transitions')

# Direct writes from the retail functions are captured at fopen/fwrite/fclose.
def file_open():
    global target
    target=text(cpu.reg_read(AX))
    assert text(cpu.reg_read(DX))==b'wb'
    cpu.reg_write(AX,opened)
def write():
    assert cpu.reg_read(CX)==opened and cpu.reg_read(DX)==1
    guest.append((target,bytes(cpu.mem_read(cpu.reg_read(AX),cpu.reg_read(BX)))))
def close():
    assert opened and cpu.reg_read(AX)==opened
replace(0x42d1c0,file_open)
replace(0x42d9b9,write)
replace(0x42d4ab,close)
def writer(name):
    def save(data,n):
        if opened: native.append((name,C.string_at(data,n)))
    return CB(None,P,C.c_size_t)(save)
class Item(C.Structure):
    _fields_=[('values',I*7),('pixels',P)]
for case in range(140):
    opened=case%2
    scene=case%9
    id=case%7+1
    items=(Item*7)()
    enabled=(I*8)(*(rng.randrange(2) for _ in range(8)))
    saved=(I*8)(*(rng.randrange(2) for _ in range(8)))
    put(0x486824+scene*160,0x700000)
    put(0x5f9c8c,scene)
    put(0x5f9bd4,7)
    cpu.mem_write(0x5fa110,bytes(enabled))
    cpu.mem_write(0x485918,bytes(saved))
    for i,it in enumerate(items):
        for k,off in enumerate([60,56,84]):
            it.values[k]=rng.randrange(1,200)
            put(0x700000+88*i+off,it.values[k])
    guest.clear()
    native.clear()
    execute(0x41ec2c,scene,id)
    lib.unlock_course(items,id,enabled,saved,writer(b'saves\\onoff.dat'))
    assert guest==native
    for clear in [False,True]:
        if clear:
            execute(0x41f584)
            lib.clear_special(items,7,enabled)
        assert bytes(saved)==cpu.mem_read(0x485918,32)
        assert bytes(enabled)==cpu.mem_read(0x5fa110,32)
        for i,it in enumerate(items):
            compare([0x700000+88*i+off for off in [60,56,84]],it.values[:3])
print('140 course unlock writes and special track resets matched x86')

def format_text():
    sp=cpu.reg_read(SP)
    fmt=text(get(sp+8))
    params=tuple(get(sp+12+4*i) for i in range(fmt.count(b'%d')))
    cpu.mem_write(get(sp+4),fmt%params+b'\0')
def glyph():
    guest.append(tuple(cpu.reg_read(a) for a in [AX,DX,CX,BX]))
replace(0x433a41,format_text)
replace(0x426c24,glyph,8)
pen=CB(None,I,I,I,I)(lambda x,y,color,ch:native.append((x,y,color,ch)))
for case in range(156):
    opened=case%2
    fields=[0x5f9bdc,0x5d3d54]+[0x5f9f30+i*4 for i in range(130)]
    for a in [0x5fb1f4,0x5fb1e8,0x5fb22c,0x5fb214,0x5fb498,0x5fb4a0]:
        fields+= [a,a+0x49c]
    fields+=[0x5fb48c,0x5fb4ac]
    values=(I*len(fields))(case%13,rng.randrange(600),*(rng.randrange(400) for i in range(130)),*(rng.randrange(2) for i in range(14)))
    init(fields,values)
    guest.clear()
    native.clear()
    execute(0x41d590)
    lib.tune_times(values,pen,writer(b'saves\\times.dat'))
    compare(fields,values)
    assert guest==native,(guest[:10],native[:10])
print('156 times editor cases matched x86, including text and successive 480-byte writes')

def display():
    guest.append((cpu.reg_read(AX),cpu.reg_read(DX)))
    cpu.reg_write(AX,video_ok)
def audio():
    guest.append(0x4172c4)
    cpu.reg_write(AX,audio_ok)
def setup():
    guest.append(0x425bd4)
    put(0x5f7478,small)
def setup_native():
    native.append(0x425bd4)
    state[13]=small
def load():
    guest.append(text(cpu.reg_read(AX)))
    cpu.reg_write(AX,99)
record(0x4150f0)
replace(0x41450c,display)
replace(0x4172c4,audio)
record(0x426778)
replace(0x425bd4,setup)
replace(0x4157e8,load)
replace(0x417364,load)
record(0x41b7ac)
for case in range(16):
    video_ok=case&1
    audio_ok=(case>>1)&1
    small=(case>>2)&1
    tight=case>>3
    fields=[0x5f7264,0x5f73d8,0x5f75b4,0x5d3d58,0x5f75bc,0x5f7268,0x5f760c,0x5f732c,
            0x5f729c,0x5f72a8,0x5f72a0,0x5f72a4,0x5f75cc,0x5f7478,0x5f747c,0x5f7308,0x5d3d5c,0x5d3d60,0x5f725c]
    state=(I*19)(*([17]*18),tight)
    init(fields,state)
    guest.clear()
    native.clear()
    art=(P*8)()
    result=execute(0x41b2fc)
    ret=lib.start_screens(state,art,cb(0x4150f0),
        CB(I,I,I)(lambda x,y:native.append((x,y)) or video_ok),
        CB(I)(lambda:native.append(0x4172c4) or audio_ok),cb(0x426778),Void(setup_native),
        CB(P,C.c_char_p)(lambda path:native.append(path) or 99),
        CB(None,C.c_char_p)(lambda path:native.append(path)),cb(0x41b7ac))
    assert result==ret and guest==native,(result,ret,guest,native)
    compare(fields,state)
    if video_ok:
        compare([0x5f7564,0x5f7570,0x5f7588,0x5f7578,0x5f7580,0x5f7584,0x5f758c,0x5f757c],
                [a or 0 for a in art])
print('16 startup traces matched x86 including asset paths, display failure and audio fallback')

Tick=CB(C.c_uint)
Pen=CB(None,I,I,I,I)
Cue=CB(None,I)
class Wheel(C.Structure):
    _fields_=[('entries',P),('data',I*7),('events',Void*9),('cue',Cue),('image',I),('icon',Pen),('now',Tick)]
class Session(C.Structure):
    _fields_=[('data',I*4),('counter',P),('kind',P),('events',Void*8)]
events=[0x4103dc,0x4214a0,0x4205ec,0x426534,0x426620,0x4266b0,0x42dce7,0x41fbd0,0x420acc]
session=[0x41ede4,0x41fc68,0x416034,0x414e88,0x415434,0x41e5cc,0x41b7ac,0x413ac0]
for addr in set(events+session)-{0x415434,0x41b7ac}: record(addr)
def clock():
    global ticks
    ticks+=100
    return ticks
def icon():
    sp=cpu.reg_read(SP)
    guest.append(tuple(get(sp+i) for i in [4,8,12,16]))
put(0x6a0108,0x6b0020)
replace(0x6b0020,lambda:cpu.reg_write(AX,clock()))
replace(0x410544,icon)
replace(0x417b68,lambda:guest.append(cpu.reg_read(AX)),8)
put(0x485724,0x720000)
put(0x48572c,0x710000)
put(0x485734,60)
put(0x485730,3)
for i in range(3): put(0x720000+4*i,i)
for case in range(64):
    opened=case%2
    timed=case%4<2
    scene=2
    duration=[0,300,500,3200][case//4%4]
    entries=(I*15)(2,3,1,0,7,4,5,0,1,9,6,7,case//32,2,4)
    cpu.mem_write(0x710000,bytes(entries))
    fields=[0x485730,0x5f9c84,0x48111c,0x486838+scene*160,0x5f9c48,0x5f9c7c,0x485444]
    data=(I*7)(3,case//16%2,0,duration,1,1,1)
    init(fields,data)
    put(0x5f9f28,55)
    put(0x48680c+scene*160,1)
    put(0x486810+scene*160,6)
    kind=(I*9)()
    kind[scene]=6
    counter=(I*9)()
    page=(I*4)(0 if timed else scene,1,1,1)
    page_fields=[0x5f9c8c,0x5f9c4c,0x5f9c30,0x5f9c94]
    init(page_fields,page)
    guest.clear()
    native.clear()
    ticks=0
    execute(0x41da8c if timed else 0x41dcfc,scene,900)
    ticks=0
    callbacks=(Void*9)(*(cb(a) for a in events))
    if not timed:
        def save():
            if opened: native.append((b'saves\\wheel.dat',bytes(entries)))
        callbacks[7]=Void(save)
    wheel=Wheel(C.addressof(entries),data,callbacks,Cue(native.append),55,Pen(lambda *a:native.append(a)),Tick(clock))
    if timed:
        p=Session(page,C.addressof(counter),C.addressof(kind),(Void*8)(*(cb(a) for a in session)))
        lib.timed_wheel(C.byref(wheel),C.byref(p),scene,900)
        compare(page_fields,p.data)
        assert counter[scene]==get(0x486844+160*scene)
    else:
        lib.show_wheel(C.byref(wheel),6)
    compare(fields,wheel.data)
    assert bytes(entries)==cpu.mem_read(0x710000,60)
    assert guest==native,(case,guest,native)
    assert wheel.image==get(0x5f9f28)
print('64 wheel and timed wheel traces matched x86 including unlock persistence')
