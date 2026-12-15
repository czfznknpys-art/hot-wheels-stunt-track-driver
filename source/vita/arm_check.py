"""Run linked ARM game functions, independent of Vita services and startup."""
import ctypes as C, os, struct, subprocess, sys
from pathlib import Path
from unicorn import Uc, UC_ARCH_ARM, UC_MODE_ARM
from unicorn.arm_const import (UC_ARM_REG_FPEXC,UC_ARM_REG_C1_C0_2,UC_ARM_REG_PC,
    UC_ARM_REG_LR,UC_ARM_REG_SP,UC_ARM_REG_R0)
elf,lib,data=map(Path,sys.argv[1:])
image=elf.read_bytes()
tool=Path(os.environ['VITASDK'])/'bin/arm-vita-eabi-readelf'
symbols={}
for row in subprocess.check_output([tool,'-sW',elf],text=True).splitlines():
    fields=row.split()
    if len(fields)==8 and fields[3]=='FUNC':symbols[fields[-1]]=int(fields[1],16)
u=Uc(UC_ARCH_ARM,UC_MODE_ARM)
u.mem_map(0x81000000,0x1000000)
u.mem_map(0x84000000,0x6000000)
u.reg_write(UC_ARM_REG_C1_C0_2,0xf00000)
u.reg_write(UC_ARM_REG_FPEXC,0x40000000)
ph=struct.unpack_from('<I',image,28)[0]
stride,count=struct.unpack_from('<HH',image,42)
for i in range(count):
    kind,offset,addr,_,size=struct.unpack_from('<5I',image,ph+i*stride)
    if kind==1:u.mem_write(addr,image[offset:offset+size])
# The unused path formatting needs the Vita OS TLS service. Substitute a
# zero-length result in the emulated copy only. No game code reads these strings.
assert symbols["snprintf"]&1
u.mem_write(symbols["snprintf"]-1,bytes.fromhex("00207047"))
# Supply the kernel copy service against guest memory.
# Compile a small freestanding copy function in ARM mode. Redirect the
# unresolved import in the test process, leaving the linked file untouched.
import tempfile
with tempfile.TemporaryDirectory() as folder:
    obj=Path(folder)/'copy.o'
    code=Path(folder)/'copy.bin'
    src=Path(__file__).parent/'native/copy.c'
    subprocess.run([tool.with_name('arm-vita-eabi-gcc'),'-marm','-Os','-ffreestanding','-c',src,'-o',obj],check=True)
    subprocess.run([tool.with_name('arm-vita-eabi-objcopy'),'-O','binary','-j','.text',obj,code],check=True)
    u.mem_write(0x81800000,code.read_bytes())
    # ARM ldr pc,[pc,#-4], followed by the test function address.
    u.mem_write(symbols['sceClibMemcpy'],struct.pack('<II',0xe51ff004,0x81800000))
def call(name,*args):
    stack=0x81f00000
    end=0x81ff0000
    for i,a in enumerate(args[:4]):u.reg_write(UC_ARM_REG_R0+i,a)
    if len(args)>4:u.mem_write(stack,struct.pack('<%dI'%(len(args)-4),*args[4:]))
    u.reg_write(UC_ARM_REG_SP,stack)
    u.reg_write(UC_ARM_REG_LR,end|1)
    try:u.emu_start(symbols[name],end,timeout=3000000)
    except Exception:
        print(name,hex(u.reg_read(UC_ARM_REG_PC)))
        raise
    assert u.reg_read(UC_ARM_REG_PC)==end,name
    return C.c_int32(u.reg_read(UC_ARM_REG_R0)).value
native=C.CDLL(str(lib.resolve()))
native.game_open.argtypes=[C.c_int,C.c_int,C.c_char_p,C.c_size_t,C.c_char_p,C.c_size_t]
native.game_view.restype=None
pixels=C.create_string_buffer(320*240*3)
info=(C.c_int32*15)()
for course,name in enumerate('HOUS TOYS ATRI ATIC SAND BASE WIRE'.split(),1):
    jam=(data/'DATA'/(name+'.JAM')).read_bytes()
    dat=(data/'DATA'/(name+'.DAT')).read_bytes()
    u.mem_write(0x84000000,jam)
    u.mem_write(0x89a00000,dat)
    assert call('game_open',course,course,0x84000000,len(jam),0x89a00000,len(dat))==1
    assert native.game_open(course,course,jam,len(jam),dat,len(dat))==1
    t=60
    captures=0
    for i in range(6000):
        keys=2|(8 if 20<=i<25 else 16 if 60<=i<65 else 0)
        a=call('game_step',keys,t)
        b=native.game_step(keys,t)
        assert a==b and a>=0,(course,i,a,b)
        if i%250==0 or not a:
            call('game_view',0x89b00000,0x89c00000)
            native.game_view(pixels,info)
            assert bytes(info)==u.mem_read(0x89c00000,60),(course,i)
            assert pixels.raw==u.mem_read(0x89b00000,len(pixels)),(course,i)
            captures+=1
        if not a:break
        t+=a
    assert not a
    print(name,i+1,'steps',captures,'RGB and state captures matched',flush=True)
