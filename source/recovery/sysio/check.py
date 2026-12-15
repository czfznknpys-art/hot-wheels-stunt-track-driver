import subprocess,sys,tempfile,struct
from pathlib import Path
from unicorn import Uc,UC_ARCH_X86,UC_MODE_32
from unicorn.x86_const import UC_X86_REG_EAX,UC_X86_REG_ESP,UC_X86_REG_EIP
import pefile
with tempfile.TemporaryDirectory() as d:
    test=Path(d)/'test'
    subprocess.run(['cc','-std=c11','-Wall','-Wextra','-Werror','-pedantic','-x','c','test.inc','-o',test],check=True)
    subprocess.run([test],check=True)
image=pefile.PE(sys.argv[1])
cpu=Uc(UC_ARCH_X86,UC_MODE_32)
cpu.mem_map(0x430000,0x10000)
cpu.mem_write(0x437faa,image.get_data(0x37faa,17))
for start in (0x437faa,0x437fb2):
    cpu.reg_write(UC_X86_REG_ESP,0x430400)
    cpu.reg_write(UC_X86_REG_EAX,0)
    cpu.mem_write(0x430400,struct.pack('<III',11,22,0x430500))
    cpu.emu_start(start,0x430500,count=8)
    assert cpu.reg_read(UC_X86_REG_EIP)==0x430500
    assert cpu.reg_read(UC_X86_REG_EAX)==1 and cpu.reg_read(UC_X86_REG_ESP)==0x43040c
print('Console fixtures and both post-INT3 return paths passed')
