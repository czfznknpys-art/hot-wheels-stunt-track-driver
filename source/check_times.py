"""Emulate original record routines with deterministic thread state and no disk writes."""
import ctypes as C, hashlib, random, struct, sys
from pathlib import Path
from unicorn import Uc, UC_ARCH_X86, UC_MODE_32
from unicorn.x86_const import UC_X86_REG_ESP as SP, UC_X86_REG_EAX as A, UC_X86_REG_EDX as D, UC_X86_REG_EIP as IP
lib=C.CDLL(sys.argv[2])
exe=Path(sys.argv[1]).read_bytes()
assert hashlib.sha256(exe).hexdigest()=='a938949d705e2e06af80c22bdd76b10b52df811342e5a5b28bc23ba716903850'
u=Uc(UC_ARCH_X86,UC_MODE_32)
u.mem_map(0x400000,0x400000)
u.mem_write(0x410000,exe[1024:1024+177152])
def put(a,v):u.mem_write(a,struct.pack('<I',v))
def run(addr,a=0,d=0):
    put(0x710000,0x780000)
    for reg,v in [(A,a),(D,d),(SP,0x710000)]:u.reg_write(reg,v)
    u.emu_start(addr,0x780000,count=20000)
    assert u.reg_read(IP)==0x780000
table,flags=0x5f9f30,0x5f9ca0
put(0x488180,0x770000)
u.mem_write(0x770000,b'\xb8'+struct.pack('<I',0x720000)+b'\xc3')
u.mem_write(0x42d1c0,b'\x31\xc0\xc3')
scores=(C.c_int32*120)()
podium=(C.c_uint32*3)()
rng=random.Random(98)
for trial in range(128):
    seed=C.c_uint32(rng.getrandbits(32))
    put(0x72000c,seed.value)
    lib.times_default(scores,C.byref(seed))
    run(0x41e100)
    assert bytes(scores)==u.mem_read(table,480)
    assert bytes(seed)==u.mem_read(0x72000c,4)
for trial in range(4096):
    group=rng.randrange(12)
    if trial%32==0:
        for i in range(60):
            scores[i*2]=50+50*(i%5)
            scores[i*2+1]=rng.randrange(12)
        u.mem_write(table,bytes(scores))
    if trial%5==0:
        pos=rng.randrange(5)
        run(0x41e3b0,group,pos)
        lib.times_shift(scores,group,pos)
    else:
        value=rng.choice([scores[group*10],rng.randrange(310),scores[group*10+4]])
        run(0x41e270,group,value)
        lib.times_insert(scores,group,value,podium)
    assert bytes(scores)==u.mem_read(table,480),trial
    assert bytes(podium)==u.mem_read(flags,12),trial
    disk=C.create_string_buffer(480)
    lib.times_pack(scores,disk)
    assert disk.raw==bytes(scores)
    copy=(C.c_int32*120)()
    lib.times_unpack(copy,disk)
    assert bytes(copy)==bytes(scores)
print('128 initializations and 4096 ranking and serialization checks passed')
