import ctypes as c
from pathlib import Path
import subprocess,sys,tempfile,struct
from unicorn import Uc,UC_ARCH_X86,UC_MODE_32
from unicorn.x86_const import UC_X86_REG_EAX,UC_X86_REG_ESP,UC_X86_REG_EIP,UC_X86_REG_FPCW
with tempfile.TemporaryDirectory() as d:
    lib=Path(d)/'test.so'
    subprocess.run(['cc','-std=c11','-Wall','-Wextra','-Werror','-pedantic','-O2','-fPIC','-shared','-x','c','test.inc','render.c','../../models/models.c','../../models/raster.c','../../assets/assets.c','-lm','-Wl,-z,defs','-o',lib],check=True)
    test=c.CDLL(str(lib))
    test.test_atlas()
    print('Four populated texture tiles, bounds, scene preservation and teardown passed',flush=True)
exe=Path(sys.argv[1]).read_bytes()
u=Uc(UC_ARCH_X86,UC_MODE_32)
u.mem_map(0x400000,0x400000)
u.mem_write(0x410000,exe[1024:1024+177152])
u.mem_write(0x440000,exe[0x2b800:0x75400])
# The guest allocator returns an isolated buffer. The texture service
# returns index zero to match the host bank's first slot.
u.mem_write(0x42d61b,bytes.fromhex('b8 00 00 72 00 c3'))
u.mem_write(0x430c20,bytes.fromhex('31 c0 c3'))
u.reg_write(UC_X86_REG_FPCW,0x37f)
for tex in (0,1):
    for layers in range(9):
        args=(10.,12.,5.,32.,8.,float(layers),2.)
        u.mem_write(0x5fd660,bytes(4))
        u.mem_write(0x5fcb60,bytes(128))
        u.mem_write(0x770000,struct.pack('<I7fII',0x780000,*args,tex,128))
        u.reg_write(UC_X86_REG_ESP,0x770000)
        u.emu_start(0x431ac8,0x780000,count=200000)
        assert u.reg_read(UC_X86_REG_EIP)==0x780000 and u.reg_read(UC_X86_REG_EAX)==0
        out=c.create_string_buffer(128*20)
        n=test.capture((c.c_float*7)(*args),tex,out)
        assert n==2+2*layers==int.from_bytes(u.mem_read(0x720000,4),'little')
        for i in range(n):
            face=out.raw[i*128:][:128]
            original=u.mem_read(0x720004+i*128,128)
            vertices=face[0]
            assert original[:2]==face[:2],(tex,i,original[:2],face[:2])
            for axis in range(3):
                for k in range(vertices):
                    j=4*axis+k
                    a,b=2+j*2,68+j*4
                    assert original[a:a+2]==face[a:a+2],(tex,i,a,original[a:a+2],face[a:a+2])
                    assert abs(struct.unpack_from('<f',original,b)[0]-struct.unpack_from('<f',face,b)[0])<0.0001
            if tex:
                for offset in (50,58):
                    assert original[offset:offset+2*vertices]==face[offset:offset+2*vertices],(i,offset,list(original[50:66]),list(face[50:66]))
                assert original[116:122]==face[116:122]
print('18 panel meshes against x86, active vertices, coordinates and textured UVs passed')
