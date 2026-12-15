import ctypes as C, hashlib, struct, sys, subprocess, tempfile
from pathlib import Path
from unicorn import Uc, UC_ARCH_X86, UC_MODE_32
from unicorn.x86_const import UC_X86_REG_EDX, UC_X86_REG_ESP, UC_X86_REG_EIP
if not __debug__: raise SystemExit('Enable assertions')
exe=Path(sys.argv[1]).read_bytes()
assert hashlib.sha256(exe).hexdigest()=='a938949d705e2e06af80c22bdd76b10b52df811342e5a5b28bc23ba716903850'
u=Uc(UC_ARCH_X86,UC_MODE_32)
u.mem_map(0x400000,0x400000)
u.mem_write(0x410000,exe[1024:1024+177152])
u.mem_write(0x440000,exe[0x2b800:0x75400])
def reference(i):
    u.reg_write(UC_X86_REG_EDX,i)
    u.reg_write(UC_X86_REG_ESP,0x710000)
    u.emu_start(0x41b8e7,0x41bdcb,count=1000)
    assert u.reg_read(UC_X86_REG_EIP)==0x41bdcb
    return struct.unpack('<12i',u.mem_read(0x5f73a0,48)),bytes(u.mem_read(0x5f78cc,40)).split(b'\0')[0]

root=Path(__file__).resolve().parent
fields='accel max_rate pitch_step roll_step thrust top car_type half_drag turn_assist ramp_scale coast_low coast_high'.split()
with tempfile.TemporaryDirectory() as tmp:
    wrapper=Path(tmp)/'wrapper.c'
    wrapper.write_text('#include "tuning.h"\nvoid read_tune(int car, int32_t *out) {\n'
                       '    Race s={0}; tune_car(&s,car);\n'+
                       ''.join(f'    out[{i}]=s.{name};\n' for i,name in enumerate(fields))+'}\n')
    so=Path(tmp)/'tuning.so'
    subprocess.run(['cc','-std=c11','-O2','-Wall','-Wextra','-Werror','-pedantic','-shared','-fPIC',
                    '-I',root,root/'tuning.c',wrapper,'-o',so],check=True)
    lib=C.CDLL(str(so))
    lib.car_model_path.restype=C.c_char_p
    for i in range(-1,14):
        expected,path=reference(i)
        result=(C.c_int32*12)()
        lib.read_tune(i,result)
        assert tuple(result)==expected,(i,tuple(result),expected)
        assert lib.car_model_path(i)==path,(i,path)
print('Matched 12 tuning fields and model path for car00 through car12 and two fallback IDs.')
