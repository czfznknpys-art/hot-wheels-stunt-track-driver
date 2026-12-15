"""Compare the track compiler with 00425180, replacing allocation and audio."""
import ctypes as C
import hashlib, random, struct, sys
from pathlib import Path
from unicorn import Uc, UC_ARCH_X86, UC_MODE_32
from unicorn.x86_const import UC_X86_REG_ESP, UC_X86_REG_EIP, UC_X86_REG_FPCW
exe=Path(sys.argv[1]).read_bytes()
assert hashlib.sha256(exe).hexdigest()=='a938949d705e2e06af80c22bdd76b10b52df811342e5a5b28bc23ba716903850'
lib=C.CDLL(sys.argv[2])
class Piece(C.Structure):
    _fields_=[('id',C.c_int32),('orientation',C.c_int32),('seconds',C.c_float)]
u=Uc(UC_ARCH_X86,UC_MODE_32)
u.mem_map(0x400000,0x400000)
u.mem_write(0x410000,exe[1024:1024+177152])
u.mem_write(0x440000,exe[0x2b800:0x75400])
def put(addr,val):u.mem_write(addr,struct.pack('<I',val))
u.mem_write(0x42dce7,b'\xc3')
u.mem_write(0x42d61b,b'\xb8'+struct.pack('<I',0x750000)+b'\xc3')
u.mem_write(0x413ac0,b'\xff\x05'+struct.pack('<I',0x740000)+b'\xc3')
rng=random.Random(425180)
@C.CFUNCTYPE(None,C.c_void_p)
def audio(_):
    global calls
    calls+=1
for trial in range(256):
    slot=trial%4
    changed=trial//4%2
    n=[0,1,16,256,rng.randrange(257)][trial%5]
    pieces=(Piece*n)()
    for i in range(n):
        kind=11 if i<4 else rng.randrange(16)
        direction=i%4
        duration=rng.choice([0.1,0.75,1.2,2.0,4.5,7.25,8.99])
        pieces[i]=Piece(kind,direction,duration)
        desc=0x700000+i*48
        put(0x5fa140+i*16,desc)
        put(0x5fa14c+i*16,kind)
        u.mem_write(desc+36,struct.pack('<if',direction,duration))
    records=(C.c_int32*120)(*[rng.choice([-1,0,68,300,597,599,980]) for _ in range(120)])
    u.mem_write(0x5f9f30,bytes(records))
    put(0x5f9c54,changed)
    put(0x5f9cd8,slot)
    put(0x5f9ce0,n)
    put(0x740000,0)
    put(0x710000,0x780000)
    u.reg_write(UC_X86_REG_ESP,0x710000)
    u.reg_write(UC_X86_REG_FPCW,0x37f)
    u.emu_start(0x425180,0x780000,count=20000)
    assert u.reg_read(UC_X86_REG_EIP)==0x780000
    calls=0
    seq=(C.c_uint8*(n+2))()
    assert lib.compile_course(pieces,n,slot,changed,records,seq,n+2,audio,None)
    assert calls==n==int.from_bytes(u.mem_read(0x740000,4),'little')
    assert bytes(seq)==u.mem_read(0x750000,n+2)
    assert bytes(records)==u.mem_read(0x5f9f30,480),trial
print('00425180: 256 course sequences, record tables and audio call counts matched x86')

# Feed the retail piece descriptors through the recovered editor.
garage=C.create_string_buffer(65536)
assert lib.garage_init(garage,exe,len(exe))
for slot in range(4):
    for text in [b'1\r\n',b'11\r\n',b'2\r\n11\r\n',b'3\r\n11\r\n']:
        assert lib.garage_load(garage,text,len(text))
        seq=(C.c_uint8*258)()
        times=(C.c_int32*120)(*([-1]*120))
        assert lib.compile_garage(garage,slot,times,seq,258,None,None)
        n=len(text.splitlines())
        assert bytes(seq[n:n+2])==b'\x11\xff'
        assert seq[0]==(16 if text.startswith(b'11') else int(text.splitlines()[0]))
        row=times[(8+slot)*10:][:6:2]
        assert row[0]>0 and row==[row[0],row[0]+5,row[0]+10]
        result=C.create_string_buffer(64)
        assert lib.garage_save(garage,result,64)==len(text) and result.value==text
print('16 editor load/compile/save checks passed')
