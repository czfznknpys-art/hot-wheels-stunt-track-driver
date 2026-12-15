"""Compare typed C with the retail x86 readers. No Windows application is run."""
import ctypes as C, hashlib, struct, sys, csv
from pathlib import Path
import pycdlib
from unicorn import Uc, UC_ARCH_X86, UC_MODE_32, UC_HOOK_CODE
from unicorn.x86_const import UC_X86_REG_EAX as A, UC_X86_REG_EDX as D, UC_X86_REG_EBX as B, UC_X86_REG_ESP as SP, UC_X86_REG_EIP as IP

class State(C.Structure):
    _fields_=[('data',C.c_void_p),('length',C.c_size_t),('cursor',C.c_size_t),
              ('width',C.c_uint32),('height',C.c_uint32),('frames',C.c_uint32),
              ('offsets',C.c_uint32*4096),('slot',C.c_void_p*2),
              ('rgb',C.c_ubyte*768),('lookup',C.c_ubyte*4096),('mask',C.c_ubyte*256),
              ('reserved',C.c_uint),('floor',C.c_uint)]

lib=C.CDLL(sys.argv[2])
ptr=C.POINTER(State)
lib.jam_open.argtypes=[ptr,C.c_void_p,C.c_size_t,C.c_void_p,C.c_size_t]
lib.jam_read.argtypes=[ptr,C.c_int,C.c_uint]
lib.jam_set_reservation.argtypes=[ptr,C.c_uint]
def pack(x): return struct.pack('<I',x)
def get(a): return struct.unpack('<I',u.mem_read(a,4))[0]
def put(a,x): u.mem_write(a,pack(x))

disc=pycdlib.PyCdlib()
disc.open(sys.argv[1])
def read_file(path):
    with disc.open_file_from_iso(iso_path=path) as f: return f.read()
exe=read_file('/SETUP/HOT98/STUNT.EXE;1')
assert hashlib.sha256(exe).hexdigest()=='a938949d705e2e06af80c22bdd76b10b52df811342e5a5b28bc23ba716903850'
slots,raw,pixels,table,stack,stop=0x700000,0x710000,0x740000,0x780000,0x7f0000,0x7ff000

def io_hook(cpu,addr,size,unused):
    global pos
    if addr==0x42d2ac:
        assert cpu.reg_read(D)==1
        piece=data[pos:pos+cpu.reg_read(B)]
        if piece:cpu.mem_write(cpu.reg_read(A),piece)
        pos+=len(piece)
        cpu.reg_write(A,len(piece))
    else:
        assert cpu.reg_read(B)==0
        pos=cpu.reg_read(D)
        cpu.reg_write(A,0)

def call(addr,a,d=0):
    put(stack,stop)
    for r,v in [(SP,stack),(A,a),(D,d)]:u.reg_write(r,v)
    u.emu_start(addr,stop)
    assert u.reg_read(IP)==stop and u.reg_read(SP)==stack+4
    return u.reg_read(A)

def setup():
    global u,pos
    pos=16
    u=Uc(UC_ARCH_X86,UC_MODE_32)
    u.mem_map(0x400000,0x400000)
    u.mem_write(0x410000,exe[1024:1024+177152])
    for a in (0x42d2ac,0x42d74c):
        u.mem_write(a,b'\xc3')
        u.hook_add(UC_HOOK_CODE,io_hook,begin=a,end=a)
    put(0x4b4430,raw)
    put(0x494014,16)
    put(0x487f04,table)
    put(slots,pixels)
    put(slots+4,pixels+area)
    put(0x494024,reserve)
    put(0x487efc,0)
    if reserve>=80:
        put(0x487f20,1)
        u.mem_write(0x5fca60+reserve-32,bytes([1])*31)

print('file\tframes\tseeks\tpixels_sha256\tpalette_sha256\tlookup_sha256',flush=True)
for row in csv.DictReader(open('frames.tsv'),delimiter='\t'):
    name=row['file'].split('/')[-1].split('.')[0]
    if len(sys.argv)>3 and name not in sys.argv[3:]: continue
    data=read_file(row['file'])
    area=int(row['width'])*int(row['height'])
    alternate=name in ('INTRO','WIN')
    reserve=0 if alternate else 80
    buf=C.create_string_buffer(area*2)
    j=State()
    assert lib.jam_open(j,data,len(data),buf,len(buf))
    assert lib.jam_set_reservation(j,reserve)
    setup()
    hashes=[hashlib.sha256() for _ in range(3)]
    def compare(i,mode):
        ok=lib.jam_read(j,mode,i)
        assert ok,(name,i,'C',j.cursor)
        assert call([0x413480,0x41361c,0x413874][mode],i,slots)==1
        assert pos==j.cursor,(name,i,pos,j.cursor)
        if mode!=0:
            assert get(0x494014)==pos and get(0x490014+4*i)==j.offsets[i]
        offset=area*(i&1) if mode==0 else 0
        for label,digest,addr,expected in zip(['pixels','palette','lookup'],hashes,
                [pixels+offset,0x4b412c,table],[buf[offset:offset+area],bytes(j.rgb),bytes(j.lookup)]):
            actual=u.mem_read(addr,len(expected))
            assert actual==expected,(name,i,label,mode)
            if mode!=2:digest.update(actual)
    for i in range(j.frames): compare(i,0 if alternate else 1)
    assert hashes[0].hexdigest()==row['decoded_sha256']
    if j.cursor!=len(data):
        # WIN has a palette after the last frame. The reader consumes it and rewinds.
        assert name=='WIN' and struct.unpack_from('<I',data,j.cursor)[0]==2
        assert lib.jam_read(j,0,0)==0 and call(0x413480,0,slots)==0
        assert pos==j.cursor==16 and u.mem_read(0x4b412c,768)==bytes(j.rgb)
    seeks=0
    if not alternate:
        for i in range(j.frames-1,-1,-1):
            compare(i,2)
            seeks+=1
    print(name,j.frames,seeks,*[h.hexdigest() for h in hashes],sep='\t',flush=True)
disc.close()
