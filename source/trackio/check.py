"""Behavioral comparison with the English retail executable. No Windows startup."""
import ctypes as C
import hashlib
from pathlib import Path
from random import Random
import struct
import subprocess
import sys
import tempfile

from unicorn import Uc, UC_ARCH_X86, UC_MODE_32, UC_HOOK_CODE
from unicorn.x86_const import (UC_X86_REG_EAX as A, UC_X86_REG_EBX as B,
    UC_X86_REG_ECX as CX, UC_X86_REG_EDX as D, UC_X86_REG_ESP as SP, UC_X86_REG_EIP as IP)

assert __debug__
root = Path(__file__).resolve().parent
with tempfile.TemporaryDirectory() as tmp:
    so = tmp + '/trackio.so'
    subprocess.run(['cc','-O2','-Wall','-Wextra','-Werror','-pedantic','-std=c11',
                    '-fPIC','-shared','trackio.c','fixture.c','../devices/devices.c',
                    '../models/models.c','../assets/assets.c','-lm','-o',so],cwd=root,check=True)
    lib = C.CDLL(so)
exe = Path(sys.argv[1]).read_bytes()
assert hashlib.sha256(exe).hexdigest() == 'a938949d705e2e06af80c22bdd76b10b52df811342e5a5b28bc23ba716903850'
u = Uc(UC_ARCH_X86,UC_MODE_32)
u.mem_map(0x400000,0x400000)
u.mem_write(0x410000,exe[1024:0x2b800])
u.mem_write(0x440000,exe[0x2b800:0x75400])
I,U,P = C.c_int32,C.c_uint32,C.c_void_p
rng = Random(917)
stack,stop = 0x710000,0x720000


def put(a,v):
    u.mem_write(a,struct.pack('<I',v&0xffffffff))


def get(a):
    return struct.unpack('<i',u.mem_read(a,4))[0]


def run(pc,a=0,d=0,b=0,args=b''):
    for reg,v in [(SP,stack),(A,a),(D,d),(B,b)]:
        u.reg_write(reg,v)
    u.mem_write(stack,struct.pack('<I',stop)+args)
    u.emu_start(pc,stop)
    assert u.reg_read(IP)==stop and u.reg_read(SP)==stack+4+len(args)
    return u.reg_read(A)


def hook(cpu,pc,size,ctx):
    a,d,b,cx,sp = map(cpu.reg_read,(A,D,B,CX,SP))
    if pc==0x700000:
        cpu.reg_write(A,now)
    elif pc==0x42dd80:
        cpu.mem_write(a,bytes([d&255])*b)
    elif pc==0x4180b0:
        original.append((a,I(d).value,I(b).value,I(cx).value,get(sp+4)))
    elif pc==0x429558:
        original.append((a,))
    elif pc==0x411550:
        original.append(pc)
        cpu.reg_write(A,0x741000)
    elif pc==0x433b3a:
        original.append(bytes(cpu.mem_read(a,8)))
    elif pc in (0x430684,0x431698):
        original.append((pc,a))
    else:
        original.append(pc)
        if pc==0x41b2fc:
            cpu.reg_write(A,success)


startup = (0x411550,0x433b3a,0x42ddf0,0x430684,0x431698,0x41b2fc,
           0x41d21c,0x42dea8,0x42676c,0x417250,0x41438c)
put(0x6a0108,0x700000)
for addr in (*startup,0x700000,0x42dd80,0x4180b0,0x429558,0x419a30):
    u.mem_write(addr,b'\xc2\x04\x00' if addr==0x4180b0 else b'\xc3')
    u.hook_add(UC_HOOK_CODE,hook,begin=addr,end=addr)


def global_pointer(name):
    return C.byref(C.c_char.in_dll(lib,name))


class Bindings(C.Structure):
    _fields_=[('devices',P),('clock',P),('notify',P),('mapping',U*295),
              ('actions',I*1280),('first',P),('next',P),('limit',P),('at',U)]


state=Bindings.in_dll(lib,'action_input')
clock=C.CFUNCTYPE(U)(lambda:now)
lib.setup_actions(clock)
devices=global_pointer('devices')
for fn in [lib.levels,lib.latches,lib.stamps,lib.sparks,lib.trails]:
    fn.restype=C.POINTER(U)
levels,latches,stamps=lib.levels(),lib.latches(),lib.stamps()
log=(U*48)()
now=123
C.memset(C.addressof(state.mapping),1,C.sizeof(state.mapping))
C.memset(C.addressof(state.actions),1,C.sizeof(state.actions))
u.mem_write(0x5f7ee0,bytes(state.mapping))
u.mem_write(0x5f837c,bytes(state.actions))
run(0x41ca70)
lib.clear_actions()
assert bytes(state.mapping)==u.mem_read(0x5f7ee0,295*4)==bytes(295*4)
assert bytes(state.actions)==u.mem_read(0x5f837c,5120)==bytes(5120)
for iteration in range(1024):
    key=rng.randrange(295)
    action=rng.randrange(1,16)
    now=(now+rng.randrange(1,800))&0xffffffff
    pressed=rng.randrange(2)
    levels[key]=pressed
    latches[key]=rng.randrange(2)
    stamps[key]=now
    put(0x5fb16c+4*key,pressed)
    put(0x5fb608+4*key,latches[key])
    put(0x5fbaa4+4*key,now)
    assert run(0x41c9a0,key)==lib.take_key_press(devices,key)
    assert latches[key]==get(0x5fb608+4*key)
    if iteration%64==0:
        run(0x41cfbc,0x740000,16)
        lib.start_action_log(log,16)
    if iteration%64 in (9,63):
        count=I()
        run(0x41cffc,0x743000)
        lib.stop_action_log(C.byref(count))
        assert count.value==get(0x743000)
        assert bytes(log)[:12*count.value]==u.mem_read(0x740000,12*count.value)
        assert get(0x481118)==0x41cab0 and state.notify==C.cast(lib.update_action,P).value
    if iteration%64==12:
        run(0x41cfbc,0x740000,16)
        lib.start_action_log(log,16)
    run(0x41cb38,key,action)
    lib.assign_action(key,action)
    if iteration%11==0:
        run(0x41cc08,key)
        lib.remove_action(key)
    if iteration%17==0:
        pairs=(I*16)(*(v for _ in range(8) for v in (rng.randrange(295),rng.randrange(1,16))))
        u.mem_write(0x742000,bytes(pairs))
        run(0x41cc78,8,0x742000)
        lib.assign_actions(8,pairs)
        run(0x41cd6c,4,0x742000)
        lib.remove_actions(4,pairs)
    if iteration%123==0:
        run(0x41cdf0)
        lib.unbind_actions()
    if iteration%64<9 or 12<=iteration%64<63:
        run(0x41cec0,key)
        lib.record_action(key)
    else:
        run(0x41cab0,key)
        lib.update_action(key)
    run(0x41ce64,action,pressed,now)
    lib.apply_action(action,pressed,now)
    assert bytes(state.mapping)==u.mem_read(0x5f7ee0,295*4)
    assert bytes(state.actions)==u.mem_read(0x5f837c,5120),iteration
    assert lib.key_bound(key)==(get(0x5fbf74+4*key)==0x481118)
print('1024 key transitions, remaps, batches and recording checks passed')

Draw=C.CFUNCTYPE(None,U,I,I,I,I)
Sound=C.CFUNCTYPE(None,I)
draw=Draw(lambda *args:actual.append(args))
sound=Sound(lambda value:actual.append((value,)))


class Effects(C.Structure):
    _fields_=[('dx',P),('dy',P),('draw',Draw),('sound',Sound),('sparks',U),('trails',U),('car_y',I)]


dx=(I*16).from_buffer_copy(u.mem_read(0x4810c8,64))
dy=(I*16).from_buffer_copy(u.mem_read(0x481078,64))
fx=Effects(C.addressof(dx),C.addressof(dy),draw,sound,47,54,120)
race=global_pointer('race')
put(0x5f7570,fx.sparks)
put(0x5f7588,fx.trails)
put(0x5f734c,fx.car_y)
for iteration in range(264):
    actual,original=[],[]
    values=[iteration&1,rng.randrange(-33333,33333),(iteration//2)&1,
            rng.randrange(25000),rng.getrandbits(30)]
    if iteration >= 256:
        edges = (-2147483648, -257, -256, -255, -1, 0, 256, 2147483647)
        values[1] = edges[iteration - 256]
        values[3] = edges[263 - iteration]
    lib.effects_setup(*values)
    for address,value in zip((0x5f722c,0x5f7350,0x5f7478,0x5f7468,0x5f7294),values):
        put(address,value)
    for pc,func,address,ptr,stride in [(0x41c850,lib.draw_sparks,0x5f6fe8,lib.sparks(),4),
                                      (0x41c724,lib.draw_trails,0x5f70e8,lib.trails(),5)]:
        for i in range(16):
            row=(rng.randrange(640),rng.randrange(480),rng.randrange(9 if stride==4 else 33),
                 rng.randrange(2),rng.randrange(2))
            if iteration >= 256:
                row = (edges[i % 8], edges[7 - i % 8], *row[2:])
            for j in range(stride):
                ptr[i*stride+j]=row[j]
        u.mem_write(address,C.string_at(ptr,64*stride))
        run(pc)
        func(race,C.byref(fx))
        assert u.mem_read(address,64*stride)==C.string_at(ptr,64*stride)
        assert original==actual,(iteration,pc,original,actual)
    anim=(I*4)(-420,22333,rng.randrange(32),iteration%17)
    if iteration >= 256:
        anim[:] = (values[1], values[3], 2147483647, 1)
    u.mem_write(0x5f7234,bytes(anim))
    run(0x41c938)
    lib.advance_animation(anim,C.byref(fx))
    assert original==actual and u.mem_read(0x5f7234,16)==bytes(anim), iteration
print('264 effects passes matched, including ordered sprite and sound calls')

scene=global_pointer('scene')
bank=global_pointer('bank')
obj=(I*11)(3,4,0,0,5)
u.mem_write(0x480f48,bytes(obj)[:32])
for idx in (3,4,5):
    put(0x5fd660+idx*4,idx)
prepare=C.CFUNCTYPE(None)(lambda:actual.append(0x419a30))
actual,original=[],[]
for i in range(128):
    if rng.randrange(2):
        run(0x41c298)
        lib.toggle_lights(obj,scene)
    else:
        run(0x41c390)
        lib.toggle_wall(obj,scene,bank,prepare)
    assert bytes(obj)[:32]==u.mem_read(0x480f48,32)
    assert tuple(obj[8:])==(get(0x5f7274),get(0x5f7278),get(0x5d3c28))
    assert C.string_at(scene,1280)==u.mem_read(0x5fcc60,1280)
    assert original==actual
print('128 light and wall toggles matched all ten instance records')

directory=C.create_string_buffer(b'C:\\GAME')
u.mem_write(0x741000,directory.raw)


def service(pc):
    if pc==0x411550:
        return C.CFUNCTYPE(P)(lambda:actual.append(pc) or C.addressof(directory))
    if pc==0x433b3a:
        return C.CFUNCTYPE(None,P)(lambda path:actual.append(C.string_at(path,8)))
    if pc in (0x430684,0x431698):
        return C.CFUNCTYPE(None,I)(lambda value:actual.append((pc,value)))
    if pc==0x41b2fc:
        return C.CFUNCTYPE(I)(lambda:actual.append(pc) or success)
    return C.CFUNCTYPE(None)(lambda:actual.append(pc))


callbacks=[service(pc) for pc in startup]
services=(P*len(callbacks))(*(C.cast(fn,P) for fn in callbacks))


class Startup(C.Structure):
    _fields_=[('flags',I*5),('instance',C.c_size_t)]


for success in (0,1):
    actual,original=[],[]
    state=Startup((I*5)(0,0,7,8,9),0)
    flags=[0x5f725c,0x5f7260,0x5f7604,0x5f75d8,0x5f75ec]
    for address,value in zip(flags,state.flags):
        put(address,value)
    assert run(0x41c1e8,args=struct.pack('<4I',333,0,0,0))==1
    assert lib.game_startup(C.byref(state),333,services)==1
    assert original==actual and get(0x5f7bd8)==state.instance
    assert list(state.flags)==[get(address) for address in flags]
print('Startup success and failure paths matched with external services replaced')
