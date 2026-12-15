"""Differential model loader and projection checks on a supplied disc."""
import ctypes as c
from pathlib import Path
from hashlib import sha256
from struct import pack, pack_into, unpack_from
from random import Random
import sys
import subprocess
import tempfile

import pycdlib
from unicorn import Uc, UC_ARCH_X86, UC_MODE_32, UC_HOOK_CODE
from unicorn.x86_const import (UC_X86_REG_EAX as A, UC_X86_REG_EBX as B,
    UC_X86_REG_ECX as C, UC_X86_REG_EDX as D, UC_X86_REG_ESP as SP, UC_X86_REG_EIP as IP)


class Asset(c.Structure):
    _fields_ = [('data',c.c_char_p),('size',c.c_size_t)]


class Model(c.Structure):
    _fields_ = [('count',c.c_uint32),('faces',c.c_void_p),('pixels',c.c_void_p),
                ('palette',c.c_void_p),('shared',c.c_void_p),('shared_size',c.c_size_t),
                ('length',c.c_uint32)]


def read(path):
    with iso.open_file_from_iso(iso_path=path) as f:
        return f.read()


def host(u,pc,size,ctx):
    global heap
    a=u.reg_read(A)
    result=0
    if pc==0x42d61b:
        result=heap
        heap+=a
        assert heap<0xb00000
    elif pc!=0x42dce7:
        name=bytes(u.mem_read(a,64)).split(b'\0')[0].decode()
        payload=files.get(name,b'')
        if pc==0x430d9c:
            u.mem_write(u.reg_read(D),payload)
            result=1
        else:
            result=len(payload)
    u.reg_write(A,result)


def call(pc,a=0,d=0,b=0,cx=0,args=b''):
    for reg,val in zip((A,D,B,C,SP),(a,d,b,cx,0x700000)):
        u.reg_write(reg,val)
    u.mem_write(0x700000,pack('<I',0x780000)+args)
    try: u.emu_start(pc,0x780000)
    except Exception:
        print(hex(u.reg_read(IP)))
        raise
    assert u.reg_read(IP)==0x780000
    return u.reg_read(A)


def word(address):
    return int.from_bytes(u.mem_read(address,4),'little')


def compare(expected,actual,label):
    if expected!=actual:
        for i,(a,b) in enumerate(zip(expected,actual)):
            if a!=b:
                raise AssertionError((name,label,i,expected[i:i+8].hex(),actual[i:i+8].hex()))
        raise AssertionError(label)


assert __debug__
base=Path(__file__).resolve().parent
with tempfile.TemporaryDirectory() as tmp:
    so=tmp+'/test.so'
    subprocess.run(['cc','-Wall','-Wextra','-Werror','-pedantic','-std=c11','-O2',
                    '-shared','-fPIC','models.c','raster.c','live.c','fixture.c','../assets/assets.c','-lm','-o',so],
                   cwd=base,check=True)
    lib=c.CDLL(so)
lib.load_fixture.argtypes=[Asset]*3
lib.load_fixture.restype=c.POINTER(Model)
lib.get_scene.restype=c.c_void_p
lib.instance_add.argtypes=[c.c_void_p,c.c_uint]+[c.c_float]*3+[c.c_int]
scene=lib.get_scene()
iso=pycdlib.PyCdlib()
iso.open(sys.argv[1])
root='/SETUP/HOT98'
exe=read(root+'/STUNT.EXE;1')
assert sha256(exe).hexdigest()=='a938949d705e2e06af80c22bdd76b10b52df811342e5a5b28bc23ba716903850'
u=Uc(UC_ARCH_X86,UC_MODE_32)
from unicorn.x86_const import UC_X86_REG_FPCW
u.reg_write(UC_X86_REG_FPCW,0x37f)
u.mem_map(0x400000,0x800000)
u.mem_write(0x410000,exe[1024:0x2b800])
u.mem_write(0x440000,exe[0x2b800:0x75400])
for addr in (0x42d61b,0x42dce7,0x430d58,0x430d9c):
    u.mem_write(addr,b'\xc3')
    u.hook_add(UC_HOOK_CODE,host,begin=addr,end=addr)
u.mem_write(0x720000,b'test.MMD\0')
u.mem_write(0x696300,pack('<I',640))
u.mem_write(0x6962c8,pack('<I',480))
call(0x430684,300)
def memset(u,pc,size,ctx):
    u.mem_write(u.reg_read(A),bytes([u.reg_read(D)&255])*u.reg_read(B))

u.mem_write(0x42dd80,b"\xc3")
u.hook_add(UC_HOOK_CODE,memset,begin=0x42dd80,end=0x42dd80)

def raster(u,pc,size,ctx):
    f=u.mem_read(u.reg_read(A),128)
    f[124:]=bytes(4)
    original.append((f,pc!=0x42eb98,word(0x487f08),word(0x487f0c)))


@c.CFUNCTYPE(None,c.c_void_p,c.c_void_p,c.c_int,c.c_void_p,c.c_int)
def emit(ctx,f,texture,shade,mode):
    output.append((c.string_at(f,128),texture,shade or 0,mode))


for pc in (0x42dfd8,0x42eb98,0x432ccc):

    u.hook_add(UC_HOOK_CODE,raster,begin=pc,end=pc)
u.mem_write(0x487f04,pack('<I',0x740000))
lib.reset_pixels.restype=c.c_void_p
frame_size=640*480
u.mem_write(0x487eec,pack('<I',0xb00000))
u.mem_write(0x6962f0,pack('<I',0xb00000+frame_size))
u.mem_write(0x740000,bytes((17*i+3)%256 for i in range(256)))
name='settings'
obj=c.c_void_p(scene)
u.mem_write(0x487ef8,bytes(4))
call(0x42f7d0)
lib.instances_clear(obj)
compare(u.mem_read(0x5fcc60,1280),c.string_at(scene,1280),'clear')
for pc,func,args in [
    (0x42fa58,lib.instance_model,[53]),
    (0x42fa64,lib.instance_rate,[14]),
    (0x42fac4,lib.instance_angles,[-4096,43,-80]),
    (0x42fb18,lib.instance_pitch,[-50]),
    (0x42fb24,lib.instance_group,[7]),
    (0x42fb30,lib.instance_yaw,[3]),
    (0x42fb3c,lib.instance_roll,[-17]),
    (0x42fc10,lib.instance_scale,[380]),
    (0x42f998,lib.instance_reset,[])]:
    call(pc,0,*args)
    func(obj,*args,0)
    compare(u.mem_read(0x5fcc60,128),c.string_at(scene,128),func.__name__)
for pc,func in [(0x42fb48,lib.instance_position),(0x42fbac,lib.instance_offset)]:
    call(pc,args=pack('<3f',-1,2.5,-7.5))
    func(obj,c.c_float(-1),c.c_float(2.5),c.c_float(-7.5))
    compare(u.mem_read(0x5fcc60,128),c.string_at(scene,128),func.__name__)
# Exercise frame flags, UV tile offsets, wrapping and the six-bit boundary.
for flags in (0,64,128,192):
    for frame,count in ((0,1),(5,8),(7,8),(63,64),(63,65)):
        for advance in (0,1):
            face=bytearray(128)
            face[0]=4
            pack_into('<4h8HBB',face,42,10,20,30,40,0,63,63,0,0,0,31,31,
                      flags|frame,count)
            face[122:124]=bytes((32,64))
            data=c.create_string_buffer(bytes(face),128)
            call(0x42fc70)
            lib.scene_clear(obj)
            u.mem_write(0x730000,bytes(face))
            assert call(0x42f404,0x730000,7,2,1,pack('<I',advance))==0
            assert lib.polygon_push(obj,data,7,2,1,advance)==0
            compare(u.mem_read(0x730000,128),data.raw,'animation state')
            compare(u.mem_read(0x601b90,152),c.string_at(scene+1308,152),'animated polygon')
print('40 animated polygon comparisons')
models=faces=polygons=draws=0
for folder,_,entries in iso.walk(iso_path=root+'/DATA'):
    for name in entries:
        if not name.endswith('MMD;1'):
            continue
        path=folder+'/'+name[:-5]
        mmd=read(path+'MMD;1')
        bmp=read(path+'BMP;1')
        files={'test.MMD':mmd,'test.BMP':bmp}
        heap=0x800000
        assert call(0x4307fc,0x720000)==0
        m=lib.load_fixture(Asset(bmp,len(bmp)),Asset(mmd,len(mmd)),Asset()).contents
        addr=call(0x430bf8)
        texture=call(0x430c10)
        assert call(0x430c00)==0 and call(0x430c18)==m.length and word(addr)==m.count
        compare(u.mem_read(texture,m.length),c.string_at(m.pixels,m.length),'texture')
        compare(u.mem_read(call(0x430c08),768),c.string_at(m.palette,768),'palette')
        def verify_faces():
            raw=u.mem_read(addr+4,m.count*128)
            for i in range(124,len(raw),128):
                assert unpack_from('<I',raw,i)[0]==texture
                raw[i:i+4]=bytes(4)
            compare(raw,c.string_at(m.faces,len(raw)),'geometry')
        verify_faces()
        u.mem_write(0x487ef8,bytes(4))
        u.mem_write(0x5fcc60,bytes(1280))
        assert call(0x42f894,addr,args=pack('<3fi',320,240,270,35))==0
        assert lib.instance_add(scene,0,320,240,270,35)==0
        for cull in (0,1,-1):
            obj=c.c_void_p(scene)
            angles=(127*cull,-314*cull,923*cull)
            call(0x42fb00,0,*angles)
            lib.instance_set_angles(obj,*angles)
            for pc,func,value in [(0x42fc1c,lib.instance_shade,-9 if cull>=0 else 0),(0x42fc3c,lib.instance_light,321 if cull else 71),
                                  (0x42fc5c,lib.instance_mode,3 if cull<=0 else 0)]:
                call(pc,0,value)
                func(obj,value)
            u.mem_write(0x487ef4,pack('<i',cull))
            u.mem_write(0x601b90,bytes(152*2000))
            c.memset(scene+1308,0,152*2000)
            call(0x42fc70)
            call(0x42fc7c)
            lib.render_fixture(cull)
            verify_faces()
            record=u.mem_read(0x5fcc60,128)
            record[4:8]=bytes(4)
            compare(record,c.string_at(scene,128),'instance')
            n=word(0x601b8c)
            assert n==c.c_int.from_address(scene+1304).value,(name,cull,n,c.c_int.from_address(scene+1304).value)
            raw=u.mem_read(0x601b90,n*152)
            for i in range(124,len(raw),152):
                assert unpack_from('<I',raw,i)[0]==texture
                raw[i:i+4]=bytes(4)
            compare(raw,c.string_at(scene+1308,len(raw)),'queue')
            polygons+=n
            output,original=[],[]
            buf=lib.reset_pixels()
            u.mem_write(0xb00000,bytes([29])*frame_size)
            call(0x42f6bc)
            lib.scene_draw(obj,c.c_void_p(0x740000),emit,None)
            c.c_int.from_address(scene+1304).value=n
            lib.draw_fixture()
            assert word(0x601b8c)==0 and len(original)==len(output)
            for before,after in zip(original,output):
                compare(before[0],after[0],'dispatch')
                assert before[1:]==after[1:],(before[1:],after[1:])

            expected=u.mem_read(0xb00000,frame_size)
            actual=c.string_at(buf,frame_size)
            compare(expected,actual,'indexed framebuffer')
            draws+=len(output)
        if models==0:
            rng=Random(41)
            for trial in range(768):
                quad=trial>=384
                textured=trial<576 if quad else trial%2
                treatment=(trial//2)%3
                face=bytearray(128)
                face[:2]=bytes((3,255 if textured else 125))
                ox,oy=rng.choice((10,320,630)),rng.choice((10,240,470))
                x=[ox+rng.randrange(-45,46) for j in range(3)]
                y=[oy+rng.randrange(-45,46) for j in range(3)]
                if trial%5==0:
                    y[0]=y[1]
                if trial%11==0:
                    x[0]=x[1]
                pack_into('<3h',face,26,*x)
                pack_into('<3h',face,34,*y)
                pack_into('<3h',face,50,10,60,119)
                pack_into('<3h',face,58,35,76,145)
                if quad:
                    face[0]=4
                    x=[ox-9,ox+20,ox+19,ox-10]
                    y=[oy-15,oy-15,oy+14,oy+14] if trial%2 else [oy-19,oy-12,oy+16,oy+9]
                    pack_into('<4h4h4h',face,26,*x,*y,11,22,33,44)
                    pack_into('<4h4h',face,50,10,65,65,10,30,30,95,95)
                buf=lib.reset_pixels()
                u.mem_write(0xb00000,bytes([29])*frame_size)
                lib.draw_face(bytes(face),textured,treatment)
                pack_into('<I',face,124,texture)
                u.mem_write(0x730000,bytes(face))
                u.mem_write(0x487f08,pack('<I',0x740000 if treatment else 0))
                u.mem_write(0x487f0c,pack('<I',int(treatment==2)))
                original=[]
                if quad:
                    call(0x432ccc if textured else 0x42f364,0x730000)
                    if not textured:
                        output=[]
                        lib.solid_draw(bytes(face[:124])+bytes(4),emit,None,None,0)
                        assert len(original)==len(output)==2
                        for before,after in zip(original,output):
                            compare(before[0],after[0],'solid quad split')
                else:
                    call(0x42dfd8 if textured else 0x42eb98,0x730000)
                a=u.mem_read(0xb00000,frame_size)
                b=c.string_at(buf,frame_size)
                compare(a,b,'clipped raster %d'%trial)
        models+=1
        faces+=m.count
        call(0x430be0)
        assert not call(0x430bf8) and not call(0x430c10)
        lib.release_fixture()
for number in range(13):
    car='CAR%02d'%number
    bmp=read(root+'/DATA/'+car+'.BMP;1')
    mmd=read(root+'/DATA/'+car+'.MMD;1')
    assert lib.car_load(car.encode(),bmp,len(bmp),mmd,len(mmd))==1
    for scale in (1,2):
        background=bytes((30,50,90,0))*(320*240*scale**2)
        screen=c.create_string_buffer(background)
        lib.car_draw(screen,320*scale,240*scale,160*scale,120*scale,210,0,2048,164*scale)
        assert screen.raw[3:-1:4].count(255)>200*scale**2
        assert screen.raw[:128]==background[:128]
lib.car_unload()
iso.close()
print('13 cars rendered in both desktop resolutions')
print(models,'models',faces,'faces',polygons,'queued polygons',draws,'raster calls, 96 scene buffers and 768 synthetic buffers')
