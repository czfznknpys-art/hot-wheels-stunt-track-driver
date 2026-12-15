"""Compare the full frame driver to the supplied PE with scripted host calls."""
import ctypes as C
import hashlib
import os
from pathlib import Path
import re
import struct
import subprocess
import sys
import tempfile

from unicorn import Uc, UC_ARCH_X86, UC_MODE_32, UC_HOOK_CODE
from unicorn.x86_const import (UC_X86_REG_EAX, UC_X86_REG_EBX, UC_X86_REG_ECX,
                               UC_X86_REG_EDX, UC_X86_REG_ESP, UC_X86_REG_EIP)

if not __debug__:
    raise SystemExit('Assertions must be enabled')
root = Path(__file__).resolve().parent
pe = Path(sys.argv[1]).read_bytes()
assert hashlib.sha256(pe).hexdigest() == 'a938949d705e2e06af80c22bdd76b10b52df811342e5a5b28bc23ba716903850'
header = (root/'driver.h').read_text()
services = {int(v,16):k for k,v in re.findall(r'(\w+)=0x([0-9a-f]+)',header)}
fields = {k:int(v,16) for k,v in re.findall(r'int32_t (\w+); // ([0-9a-f]{8})',header)}
I = C.c_int32
B = C.c_uint8

class Driver(C.Structure):
    pass

Callback = C.CFUNCTYPE(I,C.POINTER(Driver),I,I)
Driver._fields_ = [(key,I) for key in fields] + [
    ('name',C.c_char*24),('message',C.c_char*32),('palette',B*144),('saved_palette',B*144),
    ('jam_width',I),('jam_height',I),('jam_frames',I),('codes',C.POINTER(I)),
    ('pieces',C.POINTER(B)),('call',Callback)]
u = Uc(UC_ARCH_X86,UC_MODE_32)
u.mem_map(0x400000,0x400000)
u.mem_write(0x410000,pe[1024:1024+177152])
u.mem_write(0x440000,pe[0x2b800:0x75400])
def put(addr,x):
    u.mem_write(addr,struct.pack('<I',x & 0xffffffff))
def get(addr):
    return struct.unpack('<i',u.mem_read(addr,4))[0]

class Script:
    def __init__(self,case):
        self.case = case
        self.events = []
        self.time = 1000
        self.polls = self.reads = self.steps = 0

    def service(self,state,addr,arg):
        name = services[addr]
        def load(k):
            return getattr(state,k) if state is not None else get(fields[k])
        def save(k,v):
            if state is not None:
                setattr(state,k,v)
            else:
                put(fields[k],v)
        self.events.append((name,arg,load('frame'),load('advance'),load('clock_ms')))
        case = self.case
        if name == 'OPEN_JAM':
            return 0 if case%16 == 0 else 0x600000
        if name == 'TICK':
            # Alternate short polls, large jumps, and exact deadline hits.
            self.time += (1,0,1,30,30,1,33,60,1,1,100,5,30,60,2000)[len(self.events)%15]
            return self.time
        if name in ('READ_INDEXED','READ_CUSTOM'):
            self.reads += 1
            if self.reads == 1 and case%16 == 1:
                return 0
            return int(case%16 != 2 or self.reads < 6)
        if name == 'SOUND_SLOT':
            return self.polls+21
        if name == 'INPUT':
            if load('advance'):
                save('award',1 + (case+self.steps)%12)
        if name == 'AWARD':
            return case%2
        if name == 'CRASH':
            save('crashed',0)
        if name == 'MOTION':
            self.steps += 1
            save('elapsed',load('elapsed')+load('interval'))
            save('interval',(25,35,45,60,1000)[self.steps%5])
            save('lane',self.steps%81)
            save('speed',self.steps+1)
            save('tricks',self.steps)
            save('crashes',self.steps//4)
            if case%16 == 3:
                save('discard',1)
            if case%16 == 4 and self.steps==2:
                save('paused',1)
        if name == 'PUMP':
            self.polls += 1
            if self.polls == 8:
                save('paused',0)
            if self.polls == 5 + case%9 or self.steps >= (55 if case%16==6 else 12):
                if case%16 != 6 or self.steps >= 55:
                    save('expired' if case%2 else 'abort',1)
        return 0

def hook(cpu,addr,size,unused):
    name = services[addr]
    if name == 'OPEN_JAM':
        put(cpu.reg_read(UC_X86_REG_EDX),d.jam_width)
        put(cpu.reg_read(UC_X86_REG_EBX),d.jam_height)
        put(cpu.reg_read(UC_X86_REG_ECX),d.jam_frames)
    arg = 0
    if name in ('READ_INDEXED','READ_CUSTOM','AWARD','FREE_FRAME','PALETTE_RANGE','LOOKUP'):
        arg = cpu.reg_read(UC_X86_REG_EAX)
    if name == 'PRESENT':
        arg = cpu.reg_read(UC_X86_REG_EDX)
    if name == 'FADE':
        arg = get(cpu.reg_read(UC_X86_REG_ESP)+12)
    result = native.service(None,addr,arg)
    cpu.reg_write(UC_X86_REG_EAX,result)

for addr,name in services.items():
    u.mem_write(addr,b'\xc2\x0c\0' if name=='FADE' else b'\xc3')
    u.hook_add(UC_HOOK_CODE,hook,None,addr,addr)

def test(case):
    global native,d
    d = Driver()
    native = Script(case)
    portable = Script(case)
    d.call = Callback(lambda p,a,x: portable.service(p.contents,a,x))
    for i,key in enumerate(fields):
        setattr(d,key,(case+i)%2)
    d.mode = (case//16)%3
    d.expired = d.abort = d.advance = 0
    d.gear = 1
    d.crashed = case%2
    d.light = 1
    d.light_index = case%17
    d.seed = 0x74322222
    if case % 8 == 1: d.parity = 2**31 - 1
    d.target = (case%4)*5000
    d.jam_width,d.jam_height = 640,480
    d.jam_frames = 1252 if case%16!=7 else 10
    d.name = b'1.JAM'
    d.palette[:] = [(case+i)%256 for i in range(144)]
    codes = (I*1300)()
    pieces = (B*4)(case%18,0x82,0,0)
    if case%16==6:
        pieces[0] = 1
    if case%16==8:
        pieces[0] |= 128
    if case%16==5:
        codes[2] = codes[3] = -1
    if case%16==9:
        codes[5] = -1
    if case%16==10:
        codes[4] = 17
    d.codes,d.pieces = codes,pieces
    u.mem_write(0x5f7000,bytes(4096))
    u.mem_write(0x5f7614,d.name+b'\0')
    u.mem_write(0x4b421c,bytes(d.palette))
    put(0x5f7acc,0x604000)
    u.mem_write(0x604000,bytes(pieces))
    track = bytearray(48*1300)
    for i,v in enumerate(codes):
        if v: struct.pack_into('<i',track,i*48,v)
    u.mem_write(0x5d3d80,bytes(track))
    for k,va in fields.items():
        put(va,getattr(d,k))
    put(0x710000,0x780000)
    u.reg_write(UC_X86_REG_ESP,0x710000)
    u.emu_start(0x42974c,0x780000,count=250000)
    assert u.reg_read(UC_X86_REG_EIP)==0x780000, (case,hex(u.reg_read(UC_X86_REG_EIP)))
    result = run(C.byref(d))
    assert result == u.reg_read(UC_X86_REG_EAX),case
    if native.events != portable.events:
        for j,(x,y) in enumerate(zip(native.events,portable.events)):
            assert x==y,(case,j,x,y)
        raise AssertionError((case,len(native.events),len(portable.events)))
    for k,va in fields.items():
        assert get(va)==getattr(d,k),(case,k,get(va),getattr(d,k))
    assert bytes(u.mem_read(0x5f79cc,32)).split(b'\0')[0]==d.message
    assert bytes(u.mem_read(0x5f7cd0,144))==bytes(d.saved_palette)
    return len(native.events),native.steps

with tempfile.TemporaryDirectory() as tmp:
    lib = Path(tmp)/'driver.so'
    subprocess.run([os.environ.get('CC','cc'),'-std=c11','-Wall','-Wextra','-Werror',
                    '-pedantic','-O2','-fPIC','-shared',root/'driver.c','-o',lib],check=True)
    run = C.CDLL(str(lib)).driver_run
    run.argtypes = [C.POINTER(Driver)]
    samples = [test(i) for i in range(96)]
    print('driver',len(samples),'matched,',sum(x for x,y in samples),'events,',
          sum(y for x,y in samples),'motion calls')

# Execute the camera code up to the first instruction after the screen
# coordinates have been stored. No 3-D model or renderer services run.
import random
race_fields = []
for name, n in re.findall(r'int32_t (\w+)(?:\[(\d+)\])?; // [0-9a-f]{8}',(root.parent/'race/race.h').read_text()):
    race_fields.append((name,I*int(n) if n else I))
class Race(C.Structure):
    _fields_ = race_fields+[('track_name',B*24),('message',B*32),('track',I*9),('unused',B*256)]

with tempfile.TemporaryDirectory() as tmp:
    lib = Path(tmp)/'camera.so'
    subprocess.run([os.environ.get('CC','cc'),'-std=c11','-Wall','-Wextra','-Werror',
                    '-pedantic','-O2','-fPIC','-shared',root/'camera.c','-o',lib],check=True)
    camera = C.CDLL(str(lib))
    cam = camera.car_camera
    cam.restype = None
    rng = random.Random(497)
    put(0x5f7290,0)
    put(0x5f7288,0)
    for i in range(512):
        s = Race()
        s.y,s.lateral = rng.randrange(-5000,140000),rng.randrange(-5000,180000)
        s.limit,s.display_speed = rng.randrange(350,500),rng.randrange(180)
        s.bias_enabled,s.bias = rng.choice([0,0,1,-159,259]),rng.choice([-4,6])
        s.advance,s.seed,s.lane = i%2,i,i%81
        width = rng.choice([188,360,376,400,416])
        for off,key in ((0x7354,'y'),(0x7350,'lateral'),(0x737c,'limit'),(0x7468,'display_speed'),
                        (0x7370,'bias_enabled'),(0x7374,'bias'),(0x75c4,'advance'),(0x7294,'seed'),
                        (0x74dc,'lane'),(0x7478,'inhibit4')):
            put(0x5f0000+off,getattr(s,key))
        put(0x5f7244,width)
        u.reg_write(UC_X86_REG_ESP,0x710000)
        u.emu_start(0x41a0cc,0x41a177,count=100)
        expected_crop = get(u.reg_read(UC_X86_REG_ESP)+4)
        u.reg_write(UC_X86_REG_ESP,0x710000)
        u.emu_start(0x41929c,0x4192fd,count=500)
        crop,x,y = I(),I(),I()
        cam(C.byref(s),width,C.byref(crop),C.byref(x),C.byref(y))
        want = [expected_crop,get(0x4804f0),get(0x4804f4),get(0x5f737c),get(0x5f7370),get(0x5f7378)]
        got = [crop.value,x.value,y.value,s.limit,s.bias_enabled,s.trail_y]
        assert got == want,(i,got,want)
    print('camera 512 gameplay projections matched')

# Compare all three complete entries. Rendering services return immediately,
# leaving transforms and HUD calls visible to the harness.
from unicorn.x86_const import UC_X86_REG_FPCW
u.reg_write(UC_X86_REG_FPCW,0x37f)
cam_fields = {k:int(v,16) for k,v in re.findall(
    r'int32_t (\w+); // ([0-9a-f]{8})',(root/'camera.h').read_text())}
race_layout = [(k,int(v,16),4*int(n or 1)) for k,n,v in re.findall(
    r'int32_t (\w+)(?:\[(\d+)\])?; // ([0-9a-f]{8})',(root.parent/'race/race.h').read_text())]

class Camera(C.Structure):
    pass
Render = C.CFUNCTYPE(None,C.POINTER(Camera),I,I,I,I)
Camera._fields_ = [(k,I) for k in cam_fields]+[(k,C.POINTER(I)) for k in
                   ('hud','small_hud','cursor')]+[('call',Render)]
banks = [(I*68)(*range(k,k+68)) for k in (100,200,300)]
for i,bank in enumerate(banks):
    u.mem_write(0x600000+i*0x200,bytes(bank))

def renderer(cpu,addr,size,unused):
    handle=x=y=0
    if addr==0x410544:
        x,y,mask,handle,page=struct.unpack('<5i',cpu.mem_read(cpu.reg_read(UC_X86_REG_ESP)+4,20))
        assert mask==15 and page==0x640000
    if addr==0x42fc1c:
        handle=cpu.reg_read(UC_X86_REG_EAX)
        x=I(cpu.reg_read(UC_X86_REG_EDX)).value
    expected.append((addr,handle,x,y,tuple(get(p) for p in cam_fields.values())))

@Render
def render(c,addr,handle,x,y):
    actual.append((addr,handle,x,y,tuple(getattr(c.contents,k) for k in cam_fields)))

for addr in (0x41c724,0x41902c,0x42fc1c,0x410544,0x419d48):
    u.mem_write(addr,b'\xc3')
    u.hook_add(UC_HOOK_CODE,renderer,None,addr,addr)

def invoke(addr,arg=0):
    put(0x710000,0x780000)
    u.reg_write(UC_X86_REG_ESP,0x710000)
    u.reg_write(UC_X86_REG_EAX,arg)
    u.emu_start(addr,0x780000,count=3000000)
    assert u.reg_read(UC_X86_REG_EIP)==0x780000
    return I(u.reg_read(UC_X86_REG_EAX)).value

put(0x5b44a0,0x640000)
camera.camera_frame.restype=None
event_count=0
for addr in (0x418e8c,0x41929c):
    for i in range(512):
        s=Race()
        s.y,s.lateral=rng.randrange(-5000,140000),rng.randrange(-5000,180000)
        s.display_speed=rng.choice([0,86,87,95,96,100,101,125])
        s.limit=rng.randrange(350,520)
        s.bias_enabled=rng.choice([0,0,1,-159,259])
        s.bias=rng.choice([-4,6])
        s.seed,s.frame=i,i%16
        if i < 32:
            s.seed = 2**31-1
            s.y,s.lateral = -1-i, -257-i
        s.advance,s.inhibit4,s.timed=i&1,i>>1&1,i>>2&1
        s.crashed,s.start_flag=i%3==1,i>>3&1
        s.combo,s.tricks=i>>4&1,rng.choice([49,50,74,75,99,100])
        s.elapsed_ms=rng.choice([0,999,1000,59000,599999,600000,784123])
        s.target_ms=rng.choice([61000,700000])
        s.remaining=123
        s.pitch,s.roll=rng.randrange(-2000,2000),rng.randrange(-2000,2000)
        s.impact[:]=[3,5,-7,0,0,0]
        s.analog,s.axis,s.axis_y=i%3!=1,-7,201
        s.track[3],s.track[5]=rng.randrange(-14,15),rng.randrange(300,490)
        c=Camera(launch=i>>5&1,wobble=i>>6&1,target=37,count=10,
                 overlay=i%5==0,marker=8 if i%3 else 0,model=44,shadow=45,
                 shadow_x=39,shadow_y=41,shadow_z=43,crash_count=7,call=render)
        for j,key in enumerate(('hud','small_hud','cursor')):
            present=i%7!=j
            if present: setattr(c,key,banks[j])
            put(0x5f7580+4*j,0x600000+0x200*j if present else 0)
        for key,p in cam_fields.items():
            put(p,getattr(c,key))
        raw=bytes(s)
        for key,p,n in race_layout:
            off=getattr(Race,key).offset
            u.mem_write(p,raw[off:off+n])
        u.mem_write(0x5d3d68+s.frame*48,bytes(s.track))
        expected,actual=[],[]
        result=invoke(addr)
        if addr==0x418e8c:
            assert result==camera.camera_height(C.byref(c),C.byref(s))
        else:
            camera.camera_frame(C.byref(c),C.byref(s))
        for k,p in cam_fields.items():
            assert get(p)==getattr(c,k),(hex(addr),i,k,get(p),getattr(c,k))
        for k,p,n in race_layout:
            off=getattr(Race,k).offset
            assert u.mem_read(p,n)==bytes(s)[off:off+n],(hex(addr),i,k)
        assert expected==actual,(i,expected[:2],actual[:2],
                                 [a[:4] for a in expected],[a[:4] for a in actual])
        event_count+=len(actual)
print('camera 512 height and 512 frame calls matched,',event_count,'render events')

for width,low,pitch in [(188,1,320),(360,1,319),(400,1,320),
                        (360,0,640),(376,0,640),(400,0,640)]:
    image=rng.randbytes(width*241)
    u.mem_write(0x610000,image)
    for lane in (0,12,40,68,80):
        s=Race(inhibit4=low,lane=lane)
        put(0x5f7244,width)
        put(0x5f74dc,lane)
        put(0x5f7478,low)
        put(0x5d3d5c,pitch)
        size=pitch*(241 if low else 480)
        page=(B*(size+16))()
        u.mem_write(0x640000,bytes(page))
        invoke(0x41a0cc,0x610000)
        rows=camera.camera_viewport(C.byref(s),width,image,C.c_size_t(len(image)),page,
                                    C.c_size_t(size),pitch)
        assert rows==(241 if low else 240)
        assert bytes(page)==u.mem_read(0x640000,len(page)),(width,low,lane)
        # A short destination or source must leave the following row untouched.
        for src_len,dst_len in ((width*239,size),(len(image),pitch*(239 if low else 478))):
            C.memset(page,0,len(page))
            rows=camera.camera_viewport(C.byref(s),width,image,C.c_size_t(src_len),page,
                                        C.c_size_t(dst_len),pitch)
            assert rows==239
            assert not any(bytes(page)[pitch*(239 if low else 478):])
print('camera 30 complete viewport buffers matched, 60 bounds checks passed')
