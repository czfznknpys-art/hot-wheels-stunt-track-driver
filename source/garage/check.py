"""Compare garage editing, scan and SCN playback with retail x86."""
import ctypes as C
import hashlib
import random
import struct
import subprocess
import sys
import tempfile
from pathlib import Path

from unicorn import Uc,UC_ARCH_X86,UC_MODE_32,UC_HOOK_CODE
from unicorn.x86_const import (UC_X86_REG_EAX as A,UC_X86_REG_EBX as B,
    UC_X86_REG_ECX as CX,UC_X86_REG_EDX as D,UC_X86_REG_ESP as SP,UC_X86_REG_EIP as IP)

I,U,P,S=C.c_int32,C.c_uint32,C.c_void_p,C.c_size_t


class State(C.Structure):
    _fields_=[('data',P),('length',S),('cursor',S),
              ('width',U),('height',U),('frames',U),
              ('offsets',U*4096),('slot',P*2),
              ('rgb',C.c_ubyte*768),('lookup',C.c_ubyte*4096),('mask',C.c_ubyte*256),
              ('reserved',U),('floor',U)]


class Garage(C.Structure):
    _fields_=[('items',(I*55)*16),('course',(I*4)*256)]+[(field,I) for field in
               'start_x start_y x y orientation count dirty scroll_x scroll_y'.split()]+[
               ('mask',P),('mask_length',S)]


class Scan(C.Structure):
    _fields_=[('frame',U),('ready',U),('message',C.c_char*32)]


assert __debug__
root=Path(__file__).resolve().parent
with tempfile.TemporaryDirectory() as tmp:
    so=tmp+'/garage.so'
    subprocess.run(['cc','-std=c11','-Wall','-Wextra','-Werror','-pedantic','-shared',
                    '-fPIC','-O2','garage.c','../jam.c','-o',so],cwd=root,check=True)
    lib=C.CDLL(so)
lib.garage_init.argtypes=[P,P,S]
lib.garage_load.argtypes=[P,P,S]
lib.garage_save.argtypes=lib.garage_save_clear.argtypes=[P,P,S]
lib.garage_save.restype=lib.garage_save_clear.restype=S
lib.jam_open.argtypes=[P,P,S,P,S]
lib.garage_scan.argtypes=[P,P,P,S,P,P]
if len(sys.argv) == 2:
    import pycdlib
    iso = pycdlib.PyCdlib()
    iso.open(sys.argv[1])
elif len(sys.argv) != 3:
    sys.exit('Usage: check.py DISC.iso or check.py STUNT.EXE EXTRACTED_ROOT')



def read(path):
    if len(sys.argv) == 3:
        return (Path(sys.argv[1]) if path == 'STUNT.EXE' else Path(sys.argv[2]) / path).read_bytes()
    with iso.open_file_from_iso(iso_path='/SETUP/HOT98/'+path+';1') as f:
        return f.read()


exe=read('STUNT.EXE')
assert hashlib.sha256(exe).hexdigest()=='a938949d705e2e06af80c22bdd76b10b52df811342e5a5b28bc23ba716903850'
jam=read('DATA/GARG.JAM')
scn=read('DATA/GARG.SCN')
mask=read('MENUDATA/GARAGE.MAP')
u=Uc(UC_ARCH_X86,UC_MODE_32)
u.mem_map(0x400000,0x600000)
u.mem_write(0x410000,exe[1024:0x2b800])
u.mem_write(0x440000,exe[0x2b800:0x75400])
stack,stop,heap=0x7f0000,0x7ff000,0x810000
slots,raw,pixels=0x700000,0x710000,0x740000
trace=[]
writes=bytearray()
lines=[]
events={0x41a374:0,0x416088:1,0x4180d4:2}


def get(address):
    return struct.unpack('<i',u.mem_read(address,4))[0]


def put(address,value):
    u.mem_write(address,struct.pack('<I',value))


def call(pc,a=0,d=0,b=0):
    for reg,val in [(SP,stack),(A,a),(D,d),(B,b)]:
        u.reg_write(reg,val)
    put(stack,stop)
    u.emu_start(pc,stop)
    assert u.reg_read(IP)==stop and u.reg_read(SP)==stack+4
    return u.reg_read(A)


def hook(cpu,pc,size,context):
    global heap,pos
    a,d,b,c,sp=map(cpu.reg_read,(A,D,B,CX,SP))
    out=0
    if pc==0x42d61b:
        out=heap
        heap+=a
    elif pc==0x42dd80:
        u.mem_write(a,bytes([d&255])*b)
        out=a
    elif pc==0x433a41:
        value=get(sp+12)
        result=(str(value)+'\n') if get(sp+8)==0x488bac else 'saves/track%d.dat'%value
        u.mem_write(get(sp+4),result.encode()+b'\0')
        out=len(result)
    elif pc==0x433c1f and lines:
        u.mem_write(a,lines.pop(0)+b'\n\0')
        out=a
    elif pc==0x433a71:
        out=int(bytes(u.mem_read(a,32)).split(b'\0')[0])
    elif pc==0x42d1c0:
        out=0 if d==0x488800 and not cache else 55
    elif pc==0x42d2ac:
        if c==55:
            block=cache[:d*b]
        else:
            block=jam[pos:pos+d*b]
            pos+=len(block)
        if block: u.mem_write(a,block)
        out=len(block)//d
    elif pc==0x42d74c:
        assert b==0
        pos=d
    elif pc==0x42d9b9:
        if d==4:
            writes.extend(u.mem_read(a,d*b))
            trace.append(3)
        else:
            writes.extend(u.mem_read(a,d*b).replace(b'\n',b'\r\n'))
        out=b
    elif pc in events:
        trace.append(events[pc])
    cpu.reg_write(A,out)


for addr in [*events,0x42d61b,0x42dce7,0x42dd80,0x433a41,0x433c1f,0x433a71,
             0x42d1c0,0x42d2ac,0x42d74c,0x42d9b9,0x42d4ab]:
    u.mem_write(addr,bytes([195]))
    u.hook_add(UC_HOOK_CODE,hook,begin=addr,end=addr)
cache=b''
g=Garage()
p=C.byref(g)
put(0x5f9ce8,16)
put(0x5f9c8c,0)
assert lib.garage_init(p,exe,len(exe))


def compare():
    assert (g.x,g.y,g.orientation,g.count,g.dirty)==tuple(get(i) for i in
        [0x5f9c98,0x5f9c9c,0x5f9ce4,0x5f9ce0,0x5f9c54])
    for i in range(g.count):
        offset=0x5fa140+16*i
        assert tuple(g.course[i])==(get(offset+12),get(offset+4),get(offset+8),get(get(offset)+36))
    for i in range(16):
        assert g.items[i][9]==get(0x48786c+48*i)


def load(text):
    lines[:]=text.splitlines()
    call(0x4210f8)
    assert lib.garage_load(p,text,len(text))
    compare()


rng=random.Random(7)
for i in range(4):
    load(read('SAVES/TRACK%d.DAT'%i))
load(b'')
# Decode the single plane of the original editor endpoint map.
def unpack_map(data):
    out=bytearray()
    i=128
    while len(out)<640*480:
        n=data[i]
        i+=1
        if n>=192:
            out.extend(data[i:i+1]*(n&63))
            i+=1
        else:
            out.append(n)
    return bytes(out)


bitmap=unpack_map(mask)
u.mem_write(0x900000,bitmap)
for masked in (False,True):
    put(0x486808,0x900000 if masked else 0)
    g.mask=C.cast(C.c_char_p(bitmap),P).value if masked else 0
    g.mask_length=len(bitmap)
    for i in range(512):
        if g.count and rng.random()<0.18:
            call(0x424e68)
            lib.garage_undo(p)
        else:
            kind=rng.randrange(16)
            call(0x42189c,kind)
            lib.garage_add(p,kind)
        compare()
    for pc,method in [(0x421218,lib.garage_save),(0x424f84,lib.garage_save_clear)]:
        writes.clear()
        call(pc)
        text=C.create_string_buffer(2048)
        size=method(p,text,len(text))
        assert text[:size]==writes
        compare()
print('1024 edit operations, four saves loaded and both serialization paths matched',flush=True)

@C.CFUNCTYPE(None,P,I,P)
def event(context,code,stream):
    received.append(code)


area=400*240
for cache in (scn,b''):
    trace.clear()
    writes.clear()
    received=[]
    pos=16
    put(0x5f7610,slots)
    put(0x4b4430,raw)
    put(0x494014,16)
    put(0x494024,0)
    put(slots,pixels)
    put(slots+4,pixels+area)
    u.mem_write(0x490014,bytes(8192))
    u.mem_write(0x4b412c,bytes(768))
    j=State()
    sj=C.byref(j)
    buf=C.create_string_buffer(area*2)
    assert lib.jam_open(sj,jam,len(jam),buf,len(buf))
    report=Scan()
    assert lib.garage_scan(C.byref(report),sj,cache,len(cache),event,None)
    call(0x41c450)
    assert received==trace
    assert report.frame==get(0x5f75c0) and report.ready==get(0x5f75cc)
    assert report.message==bytes(u.mem_read(0x5f777c,32)).split(b'\0')[0]
    packed = struct.pack('<2048I', *j.offsets[:2048])
    assert packed==u.mem_read(0x490014,8192)
    assert not writes if cache else writes==packed
    assert buf[:area]==u.mem_read(pixels,area)
    assert bytes(j.rgb)==u.mem_read(0x4b412c,768)
    assert pos==j.cursor
    if cache:
        for mode in [0,2,1]:
            put(0x5f760c,mode)
            selection=list(range(1,5)) if mode==0 else list(range(5,9))
            if mode==1:
                selection=list(range(1252))
                rng.shuffle(selection)
            for i in selection:
                assert call(0x4296b8,i)==lib.garage_frame(sj,mode,i)==1
                assert pos==j.cursor
                assert buf[:area]==u.mem_read(pixels,area)
                assert bytes(j.rgb)==u.mem_read(0x4b412c,768)
    print('Cached scan and 1252 random seeks plus 8 sequential reads matched' if cache
          else 'Full rebuild and serialized 2048 offsets matched',flush=True)
if len(sys.argv) == 2:
    iso.close()
