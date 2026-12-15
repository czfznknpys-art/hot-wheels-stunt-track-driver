"""Run from this folder with an English game executable and optional DATA directory."""
import ctypes as C, sys, struct, subprocess, tempfile, random
from pathlib import Path
from unicorn import Uc,UC_ARCH_X86,UC_MODE_32
from unicorn.x86_const import UC_X86_REG_EAX as A,UC_X86_REG_ESP as SP,UC_X86_REG_EIP as IP
from unicorn.x86_const import UC_X86_REG_EDX as D,UC_X86_REG_EBX as B,UC_X86_REG_ECX as CX
tmp=tempfile.TemporaryDirectory()
out=Path(tmp.name)/'early.so'
subprocess.run(['cc','-std=c11','-Wall','-Wextra','-Werror','-O2','-shared','-fPIC','-x','c','camera.inc','../../models/models.c','../../models/raster.c','../../assets/assets.c','../../mathlib/mathlib.c','-lm','-o',out],cwd=Path(__file__).resolve().parent,check=True)
lib=C.CDLL(str(out))
exe=Path(sys.argv[1]).read_bytes()
u=Uc(UC_ARCH_X86,UC_MODE_32)
u.mem_map(0x400000,0x400000)
u.mem_write(0x410000,exe[1024:1024+0x2b400])
u.mem_write(0x440000,exe[0x2b800:0x75400])
src,dst=0x600000,0x630000
def put(addr,*vals):
    u.mem_write(addr,struct.pack('<'+'i'*len(vals),*vals))
def run(pc,*args,a=0,d=0,b=0,c=0):
    for reg,val in [(SP,0x740000),(A,a),(D,d),(B,b),(CX,c)]:
        u.reg_write(reg,val)
    put(0x740000,0x750000,*args)
    u.emu_start(pc,0x750000,count=4000000)
    assert u.reg_read(IP)==0x750000
class Bounds(C.Structure):
    _fields_=[(k,C.c_int) for k in ('left','right','top','bottom')]
class Canvas(C.Structure):
    _fields_=[('pixels',C.c_void_p),('w',C.c_int),('h',C.c_int),('x',C.c_int),('y',C.c_int),('clip',Bounds)]
rng=random.Random(98)
for i in range(256):
    ms=rng.randrange(-10000,1000000)
    run(0x4199c4,a=ms)
    digits=(C.c_int*3)()
    lib.early_digits(ms,digits)
    assert bytes(digits)==u.mem_read(0x5f730c,12)
    v=tuple(rng.randint(-30,30) for _ in range(4))
    can=Canvas()
    run(0x415fb4,a=v[0],d=v[1],b=v[2],c=v[3])
    lib.early_clip(C.byref(can),*v)
    assert bytes(can.clip)==u.mem_read(0x5b4490,16)
    raw=rng.randbytes(16384)
    initial=rng.randbytes(32768)
    buf=C.create_string_buffer(initial,len(initial))
    u.mem_write(src,raw)
    u.mem_write(dst,initial)
    x,y=rng.randint(-20,80),rng.randint(-20,80)
    w,h=rng.randint(1,50),rng.randint(1,42)
    put(0x4b4114,128)
    put(0x4b411c,4,2,95,55)
    run(0x41028e,x,y,w,h,src,dst)
    lib.early_expand(buf,raw,128,Bounds(4,95,2,55),x,y,w,h)
    assert buf.raw==u.mem_read(dst,len(initial)),i
    can=Canvas(C.addressof(buf),128,64,-10,10)
    put(0x5b4478,128,64)
    put(0x5b4500,-10,10)
    put(0x5b44a0,dst)
    run(0x415b30,a=x,d=y,b=i)
    lib.early_pixel(C.byref(can),x,y,i)
    assert buf.raw==u.mem_read(dst,len(initial))
print('256 each: timer, clip assignment, clipped expansion, pixel write PASS')
for small in [0,1]:
    srcdata=rng.randbytes(400*241)
    initial=rng.randbytes(640*480)
    palette=rng.randbytes(384)+bytes(384)
    u.mem_write(src,srcdata)
    u.mem_write(dst,initial)
    put(0x5f7478,small)
    put(0x5f74dc,0)
    put(0x5d3d5c,320)
    u.mem_write(0x4b412c,palette)
    run(0x419f68,a=src)
    buf=C.create_string_buffer(initial,len(initial))
    lib.early_overlay(buf,srcdata,palette,small,320)
    assert buf.raw==u.mem_read(dst,len(initial)),small
print('Palette-keyed overlays PASS')
lib.early_bounds.restype=Bounds
for i in range(64):
    raw=bytearray(4+3*128)
    struct.pack_into('<I',raw,0,3)
    for j in range(3):
        raw[4+128*j]=5
        for k in (72,104):
            struct.pack_into('<5f',raw,k+128*j,*(rng.uniform(-100,100) for _ in range(5)))
    u.mem_write(src,bytes(raw))
    run(0x419ae0,a=src)
    bounds=lib.early_bounds(bytes(raw))
    got=struct.unpack('<4i',bytes(bounds))
    ref=struct.unpack('<4f',u.mem_read(0x5d3d38,16))
    assert got==ref,(got,ref)
    x,z=rng.randint(-500000,500000),rng.randint(-500000,500000)
    cam=(C.c_int*10)(0,0,0,x,0,z,*got)
    put(0x5d3c18,x,0,z)
    run(0x419cbc)
    lib.early_clamp(cam)
    assert tuple(cam[3:6])==struct.unpack('<3i',u.mem_read(0x5d3c18,12))
print('64 polygon bounds, 64 camera clamps PASS')
if len(sys.argv)>2:
    data=Path(sys.argv[2])
    class Banks(C.Structure):
        _fields_=[('groups',C.c_void_p),('capacity',C.c_int),('base',C.c_int),('last',C.c_int)]
    group=(C.c_int*(243*1000))()
    banks=Banks(C.addressof(group),1000,0,0)
    records=[]
    @C.CFUNCTYPE(None,C.c_char_p,C.c_int,C.c_int)
    def load(path,base,n):
        records.append((path,base,n))
    for path in sorted(data.glob('*.TID')):
        blob=path.read_bytes()
        n=struct.unpack_from('<I',blob,124)[0]
        start=banks.base
        assert lib.early_bank(C.byref(banks),1,bytes(path),load),path
        assert records[-1]==(bytes(path),start,n)
        assert banks.base==start+n
        expected={}
        for i in range(n):
            pos=struct.unpack_from('<I',blob,128+4*i)[0]
            code=int(blob[pos+20:pos+24])
            g,v=divmod(code,10)
            expected[243*g+5*v]=start+i
            expected[243*g+240]=v+1
        assert all(group[k]==v for k,v in expected.items())
    assert records
    print(len(records),'TID banks,',banks.base,'sample entries PASS')
    class Movie(C.Structure):
        _fields_=[('file',C.c_void_p),('payload',C.c_void_p)]+[(k,C.c_uint) for k in ('width','height','frames','position','index','indexed')]
    lib.early_open.restype=C.c_void_p
    jams=sorted(data.glob('*.JAM'))
    assert jams
    for p in jams:
        with p.open('rb') as f:
            _,w,h,n=struct.unpack('<4I',f.read(16))
        movie=Movie()
        other=C.c_void_p()
        first=lib.early_open(C.byref(movie),bytes(p),C.byref(other))
        assert first and other.value==first+w*h
        assert (movie.width,movie.height,movie.frames,movie.position)==(w,h,n,16)
        lib.early_close(C.byref(movie))
        C.CDLL(None).free(C.c_void_p(first))
    print(len(jams),'JAM frame slabs PASS')

# 004180d4: compare all camera words and object records, event order and images.
# Keep guest renderer, transforms, palette-keyed overlay and sorting. Substitute
# only the caller-owned palette, non-backdrop copy, effects, HUD and OS present.
from unicorn import UC_HOOK_CODE
from unicorn.x86_const import UC_X86_REG_GDTR,UC_X86_REG_DS,UC_X86_REG_ES,UC_X86_REG_SS
u.mem_write(0x400008,struct.pack('<Q',0x00cf93000000ffff))
u.reg_write(UC_X86_REG_GDTR,(0,0x400000,15,0))
for reg in (UC_X86_REG_DS,UC_X86_REG_ES,UC_X86_REG_SS): u.reg_write(reg,8)
from unicorn.x86_const import UC_X86_REG_FPCW
u.reg_write(UC_X86_REG_FPCW,0x37f)
services=[0x41bea8,0x432618,0x41a0cc,0x41c850,0x41c938,0x41929c,0x414e88]
def service(uc,pc,size,data):
    global sequence
    sequence=sequence*8+services.index(pc)+1
    stack=uc.reg_read(SP)
    ret,=struct.unpack('<I',uc.mem_read(stack,4))
    uc.reg_write(SP,stack+4)
    uc.reg_write(IP,ret)
for pc in services: u.hook_add(UC_HOOK_CODE,service,begin=pc,end=pc)
screen,jam_addr,geo=0x6b0000,0x720000,0x710000
model=bytearray(132)
struct.pack_into('<IB',model,0,1,4)
struct.pack_into('<4f',model,72,-100,100,-100,100)
struct.pack_into('<4f',model,104,-100,-100,100,100)
u.mem_write(geo,bytes(model))
put(0x5fd660,geo)
put(0x480f34,0)
put(0x480f40,0,1)
put(0x480f50,2,3,0,4)
put(0x5b44a0,screen)
put(0x5d3d5c,320)
put(0x5f74dc,7)
put(0x5fc750,8)
put(0x601b8c,0)
jam=rng.randbytes(241*400)
palette=bytes(384)+rng.randbytes(384)
u.mem_write(jam_addr,jam)
u.mem_write(0x4b412c,palette)
for i in range(66):
    motion=b''.join(struct.pack('<i8x6h24x',kind,*(rng.randint(-910,910) for j in range(6)))
                    for kind in [0,26,1,27,24,0,26,27])
    u.mem_write(0x5d3d80,motion)
    last,rebuild,previous,initialized=(i%8 if i%5==0 else -1),i%3==0,i%2,[-1,0,1,1][i%4]
    backdrop,enabled,extras,visible,flip,small=(int(i%7!=0),i//3%2,i//4%2,i//2%2,i//5%2,i%2)
    frame,speed,rate=i%8,rng.randint(-8000,8000),i%3
    angles=(0 if i%2 else rng.randint(-500,500),350,-900)
    position=tuple(rng.randint(10,500) for _ in range(6))
    if i>=64:
        # Force a visible solid triangle on both viewports, with no JAM copy.
        backdrop,visible,small,speed=0,1,i-64,0
        angles=(1,0,0)
        position=(130,90,280,135,110,290)
        model[4:6]=bytes([3,71])
        struct.pack_into('<4f',model,72,-22,0,22,0)
        struct.pack_into('<4f',model,88,-22,22,-22,0)
        struct.pack_into('<4f',model,104,0,0,0,0)
        u.mem_write(geo,bytes(model))
    saved=(13,21,-42)
    camera=(5,1024,95,5000,-20,-3333)
    limits=(-70000,70000,-60000,60000)
    args=(last,rebuild,previous,initialized,backdrop,enabled,extras,visible,flip,small,
          frame,speed,rate,*angles,*position,*saved,*camera,*limits)
    put(0x5d3c00,*saved,*camera,last,rebuild,previous,initialized)
    put(0x5d3be8,0,*angles)
    u.mem_write(0x5d3d38,struct.pack('<4f',*limits))
    put(0x5f760c,backdrop)
    put(0x480f60,extras,enabled)
    put(0x5f7360,visible)
    put(0x5f72a0,flip)
    put(0x5f7478,small)
    put(0x5f75c0,frame)
    put(0x5f7344,speed)
    put(0x5f7468,rate)
    put(0x4804f0,*position)
    put(0x6962f4,280)
    put(0x487ef8,13)
    inst=C.create_string_buffer(1280)
    if i>=64: inst[0]=1
    u.mem_write(0x5fcc60,inst.raw)
    buf=C.create_string_buffer(640*480)
    buf.raw=bytes([29])*len(buf)
    u.mem_write(screen,buf.raw)
    sequence=0
    run(0x4180d4,a=jam_addr)
    result=(C.c_int*22)()
    lib.compare_frame((C.c_int*len(args))(*args),motion,bytes(model),jam,palette,buf,inst,result)
    def word(addr): return struct.unpack('<i',u.mem_read(addr,4))[0]
    ref=(*struct.unpack('<13i',u.mem_read(0x5d3c00,52)),word(0x5f7468),word(0x5f735c),
         word(0x6962f4),word(0x487ef8),sequence,int(word(0x5d3be8)!=0),word(0x696300),
         word(0x6962c8),word(0x487ef4))
    assert tuple(result)==ref,(i,tuple(result),ref)
    original=u.mem_read(0x5fcc60,1280)
    original[4:8]=bytes(4) # host model index 0 versus raw geometry pointer
    assert original==inst.raw,(i,[(j,a,b) for j,(a,b) in enumerate(zip(original,inst.raw)) if a!=b][:20])
    assert buf.raw==u.mem_read(screen,len(buf)),i
    if i>=64: assert buf.raw.count(b'G')>500
print('66 complete frame dispatcher comparisons PASS')

from display_cases import check_display
check_display(u,lib,put,run)
