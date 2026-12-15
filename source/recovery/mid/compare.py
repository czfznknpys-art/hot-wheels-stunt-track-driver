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
def fmt():
    sp=cpu.reg_read(SP)
    what=text(get(sp+8))
    v=get(sp+12)
    if what==b'%s%s': line=what%(text(v),text(get(sp+16)))
    elif what==b'%d\n': line=what%v
    elif b'%02d' in what: line=what%(text(v),get(sp+16))
    else: line=what%text(v)
    cpu.mem_write(get(sp+4),line+b'\0')
replace(0x433a41,fmt)
record(0x413ac0)
def asset(kind):
    path=text(cpu.reg_read(AX))
    guest.append((kind,path))
    if kind=='sprite':
        put(cpu.reg_read(DX),17)
        put(0x730000,0x730100)
        put(0x73010c,24)
        put(0x730110,33)
    if kind=='image':
        put(cpu.reg_read(DX),640)
        put(cpu.reg_read(BX),480)
    cpu.reg_write(AX,0x730000)
replace(0x411000,lambda:asset('image'))
replace(0x4157e8,lambda:asset('sprite'))
replace(0x415598,lambda:asset('palette'))
replace(0x42d61b,lambda:cpu.reg_write(AX,0x720000))
Char=C.c_char_p
IP=C.POINTER(I)
class Button(C.Structure):
    _fields_=[('name',Char),('sprite',P),('preview',P),('count',I)]
class Page(C.Structure):
    _fields_=[('bg',Char),('mask',Char),('buttons',C.POINTER(Button)),('size',I),('count',I),
              ('colors',P),('map',P),('pixels',P),('w',I),('h',I)]
Img=CB(P,Char,IP,IP)
Pal=CB(None,Char,P)
Spr=CB(P,Char,IP,IP,IP)
Drop=CB(None,P)
class Resources(C.Structure):
    _fields_=[('pages',Page*9),('shared',P*16),('car_count',I),('car_bytes',I),('dims',I*4),
              ('frames',I*16),('dir',Char),('service',Void),('image',Img),('palette',Pal),('sprite',Spr),
              ('release',Drop),('error',CB(None,Char))]
def sprite(name,count,w,h):
    native.append(('sprite',name))
    count[0],w[0],h[0]=17,24,33
    return 0x730000
def img(name,w,h):
    native.append(('image',name))
    w[0],h[0]=640,480
    return 0x730000
libc=C.CDLL(None)
libc.free.argtypes=[P]
for prefix in (b'menudata\\',b'.\\menudata\\'):
    guest.clear()
    native.clear()
    cpu.mem_write(0x5f9df4,prefix+b'\0')
    m=Resources()
    m.car_bytes=get(0x485734)
    m.dir=prefix
    m.service=cb(0x413ac0)
    m.image=Img(img)
    m.palette=Pal(lambda name,p:native.append(('palette',name)))
    m.sprite=Spr(sprite)
    m.release=Drop(lambda p:libc.free(p) if p!=0x730000 else None)
    for i,page in enumerate(m.pages):
        base=0x4867a8+160*i
        page.bg=text(base)
        page.mask=text(base+64)
        page.size=get(base+128)
        page.buttons=(Button*(page.size//88))()
        for j in range(page.size//88):
            page.buttons[j].name=text(get(base+124)+j*88)
    execute(0x426cc8)
    assert lib.load_menu_set(C.byref(m))
    assert guest==native,[(i,x,y) for i,(x,y) in enumerate(zip(guest,native)) if x!=y][:6]
    compare([0x48548c,0x485490,0x4854c4,0x4854c8],m.dims)
    assert m.car_count==get(0x485730)
    for i,page in enumerate(m.pages):
        base=0x4867a8+160*i
        compare([base+132,base+116,base+120],[page.count,page.w,page.h])
        for j in range(page.count):
            assert get(get(base+124)+j*88+64)==page.buttons[j].count
    lib.release_menu_set(C.byref(m))
    assert not any(m.shared)
print('Menu loading matched x86 for all nine retail pages with two directory prefixes')

def open_file():
    global handle,lines,file_bytes
    path=text(cpu.reg_read(AX))
    mode=text(cpu.reg_read(DX))
    if path==b'saves\\wheel.dat':
        assert mode==b'wb'
        cpu.reg_write(AX,opened)
        return
    assert path==b'saves\\config.dat'
    if mode==b'rt':
        lines=[] if file_bytes is None else file_bytes.splitlines(keepends=True)
        handle=0 if file_bytes is None else 1
    else:
        assert mode==b'wt'
        file_bytes=b''
        handle=2
    cpu.reg_write(AX,handle)
def write_file():
    global file_bytes
    assert cpu.reg_read(DX)==1
    data=bytes(cpu.mem_read(cpu.reg_read(AX),cpu.reg_read(BX)))
    if cpu.reg_read(CX)==77:
        guest.append(data)
    else:
        assert cpu.reg_read(CX)==2
        file_bytes+=data
def read_line():
    if lines:
        cpu.mem_write(cpu.reg_read(AX),lines.pop(0)+b'\0')
    else:
        cpu.reg_write(AX,0)
replace(0x42d1c0,open_file)
replace(0x42d9b9,write_file)
replace(0x42d4ab,lambda:None)
replace(0x433c1f,read_line)
Open=CB(P,Char,Char)
class Bench(C.Structure):
    _fields_=[('disc',I),('display',I),('small',I),('crop',I),('open',Open)]
libc.fopen.argtypes=[Char,Char]
libc.fopen.restype=P
def local_file(name,mode):
    assert name==b'saves\\config.dat'
    return libc.fopen(bytes(path),mode)
for i in range(40):
    path=Path(tmp)/('case%d.dat'%i)
    disc=300+i
    speed=3+i
    small=i%2
    crop=i//2%2
    file_bytes=[None,b'-1\n3\n1\n0\n',b'500\n55\n0\n1\n',b'990\n8\n1\n0\n',b'420\n11\n1\n'][i%5]
    if file_bytes is not None: path.write_bytes(file_bytes)
    init([0x5f9c1c,0x5f7478,0x5f747c],[disc,small,crop])
    execute(0x4260dc,disc,speed)
    b=Bench(disc,speed,small,crop,Open(local_file))
    assert lib.config_scores(C.byref(b),0)
    compare([0x5f9c1c,0x5f7478,0x5f747c],[b.disc,b.small,b.crop])
    assert path.read_bytes()==file_bytes and b.display==speed
print('40 configuration read, creation and repair states and files matched x86')

Pair=CB(None,I,I)
Single=CB(None,I)
Bank=CB(None,Char)
Save=CB(None,P,C.c_size_t)
class Transition(C.Structure):
    _fields_=[('state',I*10),('wheel',P),('extra',I*8),('music',C.c_char*256),
              ('backup',C.c_char*256),('root',Char),('wheel_image',P),('race',P),
              ('drop',Drop),('save',Save),('setup',Single),('services',Void*5),
              ('run',Pair),('acquire',Void),('reload',Void),('frame',P),('wheel_id',I),
              ('center',Pair),('bank',Bank),('menu',Bank)]
def blank():
    if cpu.reg_read(BX)==307200: guest.append('blank')
    cpu.mem_write(cpu.reg_read(AX),bytes(cpu.reg_read(BX)))
replace(0x42dd80,blank)
for addr in (0x4117e8,0x415694,0x414e88,0x427418,0x42835c):
    record(addr)
replace(0x42dce7,lambda:guest.append(('free',cpu.reg_read(AX))))
replace(0x41a644,lambda:guest.append(('setup',cpu.reg_read(AX))))
replace(0x417364,lambda:guest.append(('bank',text(cpu.reg_read(AX)))))
replace(0x4165bc,lambda:guest.append(('menu',text(cpu.reg_read(AX)))))
replace(0x41ab78,lambda:guest.append(('race',cpu.reg_read(AX),cpu.reg_read(DX))))
put(0x6a0190,0x6b0000)
replace(0x6b0000,lambda:guest.append(('center',get(cpu.reg_read(SP)+4),get(cpu.reg_read(SP)+8))),8)
# The menu loader has already run above. Stub the call for the transition tests.
record(0x426cc8)
cpu.ctl_remove_cache(0x426cc8,0x427418)
rw=[0x5f9c2c,0x5f9be4,0x5f9be0,0x5f9c20,0x5f9c84,0x5f9c48,0x5f9bf8,0x5f9c7c,0x485444,0x485730]
extra=[0x5f9ca0,0x5f9ca4,0x5f9ca8,0x5f725c,0x5f9c28,0x5f9cd8,0x48542c,0x5f74d8]
for i in range(96):
    opened=77 if i%2 else 0
    tight=i//2%2
    id=i%7
    power=(-1,0,49,50,51,499,500,501)[i//4%8]
    seconds=(-1,0,598,599,600)[i%5]
    race=(I*1024)(0,0,power,seconds)
    wheel=(I*15)(*range(15))
    t=Transition()
    t.state=(I*10)(*([4]*8),i%3,3)
    t.extra=(I*8)(1,2,3,tight,i%12,i%4,99,0)
    t.music=b'MENU'
    t.root=b'data'
    t.wheel_image=555
    t.wheel_id=i%12+1
    t.wheel=C.addressof(wheel)
    t.race=C.addressof(race)
    t.drop=Drop(lambda a:native.append(('free',a)))
    t.save=Save(lambda a,n:native.append(C.string_at(a,n)) if opened else None)
    t.setup=Single(lambda a:native.append(('setup',a)))
    t.services=(Void*5)(*(cb(addr) for addr in (0x4117e8,0x413ac0,0x415694,0x414e88,0x427418)))
    t.run=Pair(lambda a,b:native.append(('race',a,b)))
    t.acquire=cb(0x42835c)
    t.reload=cb(0x426cc8)
    t.center=Pair(lambda x,y:native.append(('center',x,y)))
    t.bank=Bank(lambda path:native.append(('bank',path)))
    t.menu=Bank(lambda path:native.append(('menu',path)))
    guest.clear()
    native.clear()
    init(rw,t.state)
    init(extra,t.extra)
    cpu.mem_write(0x5f768c,b'MENU\0')
    cpu.mem_write(0x5f9cf4,b'data\0')
    track=b'data\\hous' if id else b'data\\garage'
    lib.fixture_track(race,track)
    cpu.mem_write(0x5f7614,track+b'\0')
    cpu.mem_write(0x740000,bytes(wheel))
    init([0x48572c,0x485734,0x5f9f28,0x48543c,0x5d3d50,0x5d3d54,0x5b44a0],
         [0x740000,60,555,t.wheel_id,power,seconds,0])
    execute(0x4254d4,id)
    lib.menu_to_race(C.byref(t),id)
    compare(rw,t.state)
    compare(extra,t.extra)
    compare([0x5d3d50,0x5d3d54],race[2:4])
    assert t.music==text(0x5f768c) and t.backup==text(0x5fb144)
    assert guest==native,(guest,native)
print('96 race transitions matched x86 including wheel saves, banks, menu reload and result clamps')
