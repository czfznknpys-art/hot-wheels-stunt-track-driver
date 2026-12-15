"""Run with python3 check.py /path/to/STUNT.EXE from this directory."""
import ctypes as c
from pathlib import Path
import subprocess
import sys
from struct import pack
import tempfile
from unicorn import Uc, UC_ARCH_X86, UC_MODE_32
from unicorn.x86_const import UC_X86_REG_EAX, UC_X86_REG_EBX, UC_X86_REG_ECX, UC_X86_REG_EDX, UC_X86_REG_ESP

with tempfile.TemporaryDirectory(dir='.') as tmp:
    test=Path(tmp)/'test'
    so=Path(tmp)/'mid.so'
    subprocess.run(['cc','-std=c11','-x','c','test.inc','../../race/race.c','-lm','-o',test],check=True)
    subprocess.run([test],check=True)
    fixture=Path(tmp)/'fixture.c'
    fixture.write_text('#include "mid.c"\nvoid fixture_track(Race *r, const char *path) { strcpy(r->track_name,path); }\n')
    subprocess.run(['cc','-shared','-fPIC','-I.',fixture,'../../race/race.c','-lm','-o',so],check=True)
    lib=c.CDLL(str(so))
    cpu=Uc(UC_ARCH_X86,UC_MODE_32)
    cpu.mem_map(0x400000,0x600000)
    image=Path(sys.argv[1]).read_bytes()
    cpu.mem_write(0x410000,image[0x400:0x2b800])
    src=bytes(range(256))*4
    cpu.mem_write(0x700000,src)
    for addr,fn in [(0x427a80,lib.copy_indexed_rows),(0x427aec,lib.mirror_rows)]:
        for width in range(32):
            for height in [0,1,3,7]:
                dest=c.create_string_buffer(1024)
                cpu.mem_write(0x800000,dest.raw)
                cpu.mem_write(0x900000,pack('<5I',0x400000,height,0x800000,64,0))
                for reg,val in [(UC_X86_REG_EAX,5),(UC_X86_REG_EDX,3),(UC_X86_REG_EBX,0x700000),
                                (UC_X86_REG_ECX,width),(UC_X86_REG_ESP,0x900000)]:
                    cpu.reg_write(reg,val)
                cpu.emu_start(addr,0x400000)
                fn(5,3,src,width,height,dest,64)
                assert dest.raw==cpu.mem_read(0x800000,1024)
    print('256 direct and mirrored row cases matched x86')
    for flags in (0,512):
        cpu.mem_write(0x488171,pack('<I',flags))
        for lead in 'rwaRWA':
            for suffix in ('','t','b','+','+b','b+','+t','t+','B'):
                mode=(lead+suffix).encode()
                cpu.mem_write(0x700000,mode+b'\0\0')
                cpu.mem_write(0x900000,pack('<I',0x400000))
                cpu.reg_write(UC_X86_REG_EAX,0x700000)
                cpu.reg_write(UC_X86_REG_ESP,0x900000)
                cpu.emu_start(0x42cff2,0x400000)
                assert cpu.reg_read(UC_X86_REG_EAX)==lib.parse_stream_mode(mode,flags,None)
    print('108 file mode cases matched x86')
    exec(Path('compare.py').read_text())
