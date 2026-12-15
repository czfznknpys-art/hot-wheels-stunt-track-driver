"""Run with STUNT.EXE and a prepared STUNT root containing DATA/."""
import ctypes as C
import hashlib
from pathlib import Path
import struct
import subprocess
import sys
import tempfile

from unicorn import Uc, UC_ARCH_X86, UC_MODE_32
from unicorn.x86_const import UC_X86_REG_ESP, UC_X86_REG_EIP, UC_X86_REG_FPCW

if not __debug__:
    raise SystemExit("Assertions must be enabled")
root=Path(__file__).resolve().parents[2]
exe=Path(sys.argv[1]).read_bytes()
assert hashlib.sha256(exe).hexdigest()=='a938949d705e2e06af80c22bdd76b10b52df811342e5a5b28bc23ba716903850'
disc=Path(sys.argv[2]).resolve()
fixture="""
#include "desktop/game.c"
#include "models/live.c"
void test_pose(int *args,int *pose) {
    camera=(Camera){.count=1,.x=args[0],.y=args[1],.z=args[2],.pitch=args[3],
                    .heading=2048,.roll=args[4]};
    Race r={.yaw=args[5],.start_flag=args[6],.limit=410};
    display_pose(&r,pose);
}
int test_finish(void) {
    while (frame<finish-1) {
        ++frame;
        if(!jam_read(&video,JAM_INDEX,frame))return -1;
    }
    car.frame=finish;
    car.end=car.finished=1;
    car.interval=35;
    track_row(&car,finish);
    return finish;
}
int test_instance(int *pose) {
    const Instance *o=&view.objects[0];
    return view.focal==1000 && !o->scale && !o->offset[0] && !o->offset[1] && !o->offset[2]
        && o->position[0]==pose[0] && o->position[1]==pose[1] && o->position[2]==pose[5]
        && o->angles[0]==pose[2] && o->angles[1]==pose[4] && o->angles[2]==pose[3];
}
"""
units='portable/engine/bridge driver/camera models/models models/raster assets/assets tracks/tracks jam race/race audio/audio stream/stream stream/live tuning/tuning mathlib/mathlib'.split()
with tempfile.TemporaryDirectory() as tmp:
    src=Path(tmp)/'fixture.c'
    src.write_text(fixture)
    so=Path(tmp)/'pose.so'
    subprocess.run(['cc','-std=c11','-O2','-fPIC','-shared','-I.',src,
                    *(f'{unit}.c' for unit in units),'-Wl,-z,defs','-lm','-o',so],
                   check=True,cwd=root)
    lib=C.CDLL(str(so))

# Use the original model placement and angle routines, stopping the actual
# polygon renderer, camera update, JAM blit, audio and OS service calls.
u=Uc(UC_ARCH_X86,UC_MODE_32)
u.mem_map(0x400000,0x400000)
u.mem_write(0x410000,exe[1024:1024+177152])
u.mem_write(0x440000,exe[0x2b800:0x75400])
u.reg_write(UC_X86_REG_FPCW,0x37f)
def put(addr,*words):
    u.mem_write(addr,struct.pack('<'+'i'*len(words),*words))
for addr in (0x41a0cc,0x41c850,0x41c938,0x41929c,0x414e88,0x42fc7c,0x42f6bc,0x430bf8):
    u.mem_write(addr,b'\xc3')
put(0x480f40,0,1)
put(0x5d3c30,1)
put(0x5f760c,0)
put(0x5f7478,0)
put(0x5b44a0,0x6b0000)
A=C.c_int
pose=(A*6)()
for i in range(128):
    x,y,z=320-3*i,300-i*2,410+40*i
    pitch,roll,yaw=-140*i,17*i,(-2049,-101,-33,-32,-1,0,31,2049)[i%8]
    visible=i%7!=6
    put(0x5d3bec,pitch,2048,roll)
    put(0x4804f0,x,y,z,320,350,411)
    put(0x5f7344,yaw)
    put(0x5f7360,visible)
    put(0x710000,0x780000)
    u.reg_write(UC_X86_REG_ESP,0x710000)
    u.emu_start(0x4180d4,0x780000,count=20000)
    assert u.reg_read(UC_X86_REG_EIP)==0x780000
    px,py,pz=struct.unpack('<3f',u.mem_read(0x5fcc68,12))
    ax,ay,az=struct.unpack('<3i',u.mem_read(0x5fcc80,12))
    lib.test_pose((A*7)(x,y,z,pitch,roll,yaw,visible),pose)
    assert list(pose)==[px,py,ax,az,ay,pz if visible else 0],(i,list(pose),px,py,pz,ax,ay,az)
print('128 x86 pose comparisons passed')

pixels=(C.c_ubyte*(640*480*4))()
for model in range(1,13):
    assert lib.preview_load(bytes(disc),model)
    for depth in (410,1210):
        C.memset(pixels,0,len(pixels))
        p=(A*6)(320,350,100,0,2048,depth)
        lib.car_draw_pose(pixels,p)
        assert lib.test_instance(p)
        area=bytes(pixels)[3::4].count(255)
        if depth==410:
            near=area
        else:
            assert 0<area<near,(model,area,near)
print('12 original cars projected at two depths')

rgb=(C.c_ubyte*(320*240*3))()
for track in range(1,8):
    assert lib.race_begin(bytes(disc),track,1)
    assert lib.test_finish()>0
    info=(A*15)()
    lib.game_view(rgb,info)
    count=0
    depths=[]
    delays=[]
    while True:
        wait=lib.game_outro_delay()
        status=lib.game_outro_frame(rgb,pose)
        assert status>=0
        if not status:
            assert wait==0
            break
        assert wait in (26,31,36),wait
        count+=1
        delays.append(wait)
        depths.append(pose[5])
    assert count==(215,83,52,74,124,77,25)[track-1]
    assert delays.count(31)==int(track in (1,4,6))
    assert delays.count(26)==(212,0,0,45,0,29,0)[track-1]
    if 31 in delays:
        assert max(depths)>1000
    print(track,count,delays.count(31),delays.count(26),max(depths,default=0))
    lib.race_close()
