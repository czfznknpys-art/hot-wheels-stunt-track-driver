"""Run from this directory with python3 check.py /path/to/STUNT.EXE."""
import ctypes as c
import sys
from pathlib import Path
import subprocess
import tempfile
from struct import pack
from unicorn import Uc, UC_ARCH_X86, UC_MODE_32
from unicorn.x86_const import UC_X86_REG_EAX, UC_X86_REG_EDX, UC_X86_REG_EBX, UC_X86_REG_ESP

with tempfile.TemporaryDirectory(dir='.') as output:
    test = Path(output)/'test'
    so = Path(output)/'screen.so'
    subprocess.run(['cc','-std=c11','-Wall','-Wextra','-Werror','-x','c','test.inc','-o',test],check=True)
    subprocess.run([test],check=True)
    subprocess.run(['cc','-std=c11','-shared','-fPIC','screens.c','-o',so],check=True)
    lib = c.CDLL(str(so))
    cpu = Uc(UC_ARCH_X86,UC_MODE_32)
    cpu.mem_map(0x400000,0x600000)
    image = Path(sys.argv[1]).read_bytes()
    cpu.mem_write(0x410000,image[0x400:0x2b800])
    cpu.mem_write(0x440000,image[0x2b800:0x75400])
    frame = bytes((i*7 + i//640)%256 for i in range(640*480))
    cpu.mem_write(0x700000,frame)
    cpu.mem_write(0x486824,pack('<I',0x600000))
    cpu.mem_write(0x600030,pack('<I',192))
    cpu.mem_write(0x900000,pack('<I',0x400000))
    for reg,val in [(UC_X86_REG_EAX,0x800000),(UC_X86_REG_EDX,0x700000),
                    (UC_X86_REG_EBX,0),(UC_X86_REG_ESP,0x900000)]:
        cpu.reg_write(reg,val)
    cpu.emu_start(0x41fae0,0x400000)
    result = c.create_string_buffer(192*150)
    lib.thumbnail(result,frame,192)
    assert result.raw == cpu.mem_read(0x800000,192*150)
    print("Garage thumbnail matched x86 across 28,800 pixels")
    exec(Path('compare.py').read_text())
