"""Use an original ISO (requires pycdlib), or STUNT.EXE and an extracted data root."""
import ctypes as C
import hashlib, io, random, struct, subprocess, sys, tempfile, wave
from pathlib import Path
from unicorn import Uc, UC_ARCH_X86, UC_MODE_32, UC_HOOK_CODE
from unicorn.x86_const import (UC_X86_REG_EAX as AX, UC_X86_REG_EBX as BX,
    UC_X86_REG_ECX as CX, UC_X86_REG_EDX as DX, UC_X86_REG_ESP as SP)

class Clip(C.Structure):
    _fields_ = [('data', C.c_void_p), ('size', C.c_size_t), ('rate', C.c_uint),
               ('bits', C.c_uint), ('packed', C.c_uint), ('name', C.c_char*13)]

with tempfile.TemporaryDirectory() as tmp:
    so = tmp+'/audio.so'
    subprocess.run(['cc','-std=c11','-Wall','-Wextra','-Werror','-O2','-shared',
                    '-fPIC',Path(__file__).with_name('audio.c'),Path(__file__).with_name('setup.c'),Path(__file__).parent/'../stream/stream.c','-lm','-o',so],check=True)
    lib = C.CDLL(so)

args = [arg for arg in sys.argv[1:] if arg != '--quick']
extensions = ('.TAD','.TID','.SAG','.SIG')
if len(args)==2:
    exe = Path(args[0]).read_bytes()
    def audio_files():
        for path in sorted((Path(args[1])/'DATA').iterdir()):
            if path.suffix in extensions:
                yield path.name,path.read_bytes()
elif len(args)==1:
    import pycdlib
    iso = pycdlib.PyCdlib()
    iso.open(args[0])
    def file(path):
        with iso.open_file_from_iso(iso_path=path) as f:
            return f.read()
    exe = file('/SETUP/HOT98/STUNT.EXE;1')
    def audio_files():
        for folder,_,names in iso.walk(iso_path='/SETUP/HOT98/DATA'):
            for name in names:
                if name[:-2].endswith(extensions):
                    yield name[:-2],file(folder+'/'+name)
else:
    sys.exit('usage: check.py [--quick] <disc.iso> | <STUNT.EXE> <extracted root>')
assert hashlib.sha256(exe).hexdigest()=='a938949d705e2e06af80c22bdd76b10b52df811342e5a5b28bc23ba716903850'
u = Uc(UC_ARCH_X86,UC_MODE_32)
u.mem_map(0x400000,0x400000)
u.mem_write(0x410000,exe[1024:1024+177152])
u.mem_write(0x440000,exe[0x2b800:0x75400])
def write(a,v): u.mem_write(a,struct.pack('<I',v&0xffffffff))
def read(a): return struct.unpack('<i',u.mem_read(a,4))[0]
def run(addr,a,b,c,d):
    write(0x710000,0x780000)
    for r,v in [(SP,0x710000),(AX,a),(BX,b),(CX,c),(DX,d)]:
        u.reg_write(r,v)
    u.emu_start(addr,0x780000)
    return C.c_int32(u.reg_read(AX)).value

def check_bank(data):
    clip = Clip()
    count, = struct.unpack_from('<I',data,124)
    assert count == lib.audio_bank_count(data,len(data))
    assert not lib.audio_bank_clip(data,len(data),count,C.byref(clip))
    for i,at in enumerate(struct.unpack_from('<%dI'%count,data,128)):
        assert lib.audio_bank_clip(data,len(data),i,C.byref(clip))
        assert clip.name == data[at+16:at+28].split(b'\0')[0]
        with wave.open(io.BytesIO(data[at+32:])) as w:
            assert not clip.packed and w.getnchannels()==1
            assert clip.rate==w.getframerate() and clip.bits==w.getsampwidth()*8
            assert C.string_at(clip.data,clip.size)==w.readframes(w.getnframes())
    return count

def check_stream(data):
    clip = Clip()
    assert lib.audio_open(data,len(data),C.byref(clip)) and clip.packed
    assert clip.size==len(data)-44
    assert not lib.audio_open(data,len(data)-1,C.byref(clip))
    state = (C.c_int*2)()
    pcm = C.create_string_buffer(4*65536)
    for a in [0x494028,0x5b55dc]: u.mem_write(a,bytes(8))
    for off in range(44,len(data),65536):
        part = data[off:off+65536]
        u.mem_write(0x720000,part)
        n = lib.audio_read(C.byref(clip),state,pcm,131072)
        assert n==len(part)*2
        for addr,a in [(0x4121e4,0x494028),(0x4169f8,0x5b55dc)]:
            run(addr,0x720000,n,0,0x730000)
            assert pcm[:n*2]==u.mem_read(0x730000,n*2), (hex(addr),off)
            assert bytes(state)==u.mem_read(a,8)
    assert clip.size==0
    return (len(data)-44)*2

def disc():
    banks = clips = streams = samples = 0
    for name,data in audio_files():
        if name.endswith(('.TAD','.TID')):
            clips += check_bank(data)
            banks += 1
        else:
            samples += check_stream(data)
            streams += 1
    print(banks,'banks,',clips,'effects,',streams,'streams,',samples,'samples vs both x86 decoders')

rng = random.Random(1998)
def check_cursor():
    clip = Clip()
    state = (C.c_int*2)()
    pcm = C.create_string_buffer(65536)
    data = rng.randbytes(65536)
    clip.data = C.cast(C.c_char_p(data),C.c_void_p).value
    clip.size, clip.packed = len(data), 1
    write(0x4940bc,0)
    write(0x4940c0,0x720000)
    write(0x4940c8,0)
    write(0x4940cc,0)
    u.mem_write(0x720000,data)
    for n in [0,1,2,3,31,32,33,64,127,128,4096,16384]:
        run(0x4122ec,0,n,0,0x730000)
        assert lib.audio_read(C.byref(clip),state,pcm,2*n+1)==n*2
        assert pcm[:4*n]==u.mem_read(0x730000,4*n)
        assert list(state)==[read(0x4940cc),read(0x4940c8)]
        assert read(0x4940c0)==0x720000+len(data)-clip.size
    print('12 chained memory stream reads verified')

I, P = C.c_int, C.c_void_p
Playing, Release = C.CFUNCTYPE(I,P,I), C.CFUNCTYPE(None,P,I)
Start, Set = C.CFUNCTYPE(I,P,I,I), C.CFUNCTYPE(None,P,I,I)
class Mixer(C.Structure):
    _fields_ = [(k,I) for k in ['enabled','master','reserved','maximum','count']]+[
        ('slots',P),('ctx',P),('playing',Playing),('release',Release),
        ('duplicate',Start),('play',Start),('frequency',Set),('pan',Set),('volume',Set),('stop',Release),('last',I)]

def check_play():
    # Model only the DirectSound interface at the boundary of the executable.
    slots, samples, objects, vtable = 0x730000,0x731000,0x732000,0x733000
    write(0x6a0108,0x750000)
    u.mem_write(0x750000,b'\xc3')
    write(0x5b4534,slots)
    write(0x5b4538,samples)
    write(0x494030,objects+128)
    for i in range(33): write(objects+4*i,vtable)
    for i in range(16): write(samples+4*i,objects+64+4*i)
    def capture(cpu,addr,size,user):
        op = (addr-0x751000)//16
        sp = cpu.reg_read(SP)
        obj = (read(sp+4)-objects)//4
        result = 0
        if op==9:
            reference.append((9,obj))
            write(read(sp+8),busy[obj])
        elif op in (2,18):
            reference.append((op,obj))
        elif op==5:
            dst = read(sp+12)
            slot = (dst-slots)//4
            reference.append((5,slot,(read(sp+8)-objects-64)//4))
            if fail!=5: write(dst,objects+slot*4)
            else: result = 1
        elif op==12:
            reference.append((12,obj,read(sp+16)))
            result = int(fail==12)
        else:
            reference.append((op,obj,read(sp+8)))
        cpu.reg_write(AX,result)

    for op,n in [(2,1),(5,3),(9,2),(12,4),(15,2),(16,2),(17,2),(18,1)]:
        addr = 0x751000+16*op
        write(vtable+4*op,addr)
        u.mem_write(addr,struct.pack('<BH',0xc2,4*n))
        u.hook_add(UC_HOOK_CODE,capture,begin=addr,end=addr)

    def record(op,*args):
        actual.append((op,*args))
        return busy[args[0]] if op==9 else op!=fail

    r = rng.randrange
    for trial in range(1024):
        fail = rng.choice([0,0,0,0,5,12])
        enabled, master = int(trial%9!=0), rng.choice([0,1,25,66,100])
        reserved, count = r(-1,8), r(9)
        bank, item, sample = r(3), r(12), r(-1,17)
        loop,vol,pan,freq = r(4),-r(5000),r(-5000,5001),r(8000,44101)
        if trial%7 == 0: vol = -2147483648
        effect = 0x5b55e4+bank*0x3cc+item*20
        for a,v in [(0x480340,enabled),(0x480344,master),(0x480348,reserved),
                    (0x5b45c0,15),(0x5b45c4,count),(effect,sample),(effect+4,99),
                    (0x710004,pan),(0x710008,freq)]:
            write(a,v)
        voices = (I*16)()
        busy = [r(2) for _ in range(8)]
        for i in range(8):
            voices[2*i] = r(2)
            write(slots+i*4,objects+4*i if voices[2*i] else 0)
            write(0x5b4540+i*4,0)
        reference,actual = [],[]
        write(0x5b55d8,99)
        expected = run(0x417b68,bank,loop,vol,item)
        mixer = Mixer(enabled,master,reserved,15,count,C.addressof(voices),None,
                      Playing(lambda _,i:record(9,i)),Release(lambda _,i:record(2,i)),
                      Start(lambda _,i,v:record(5,i,v)),Start(lambda _,i,v:record(12,i,v)),
                      Set(lambda _,i,v:record(17,i,v)),Set(lambda _,i,v:record(16,i,v)),
                      Set(lambda _,i,v:record(15,i,v)),Release(lambda _,i:record(18,i)),99)
        fx = (I*2)(sample,99)
        got = lib.audio_play(C.byref(mixer),fx,loop,vol,pan,freq)
        assert (got,actual,fx[1])==(expected,reference,read(effect+4)), (trial,got,actual,expected,reference)
        for i in range(8):
            assert voices[2*i]==bool(read(slots+4*i))
            assert voices[2*i+1]==read(0x5b4540+4*i)
        assert read(0x5b55d8)==mixer.last
        idx = r(-1,count) if count else -1
        controls = [
            (0x41757c,idx,0,0,lib.audio_playing,(idx,),True),
            (0x417ad8,idx,0,vol,lib.audio_volume,(idx,vol),False),
            (0x417b08,idx,0,pan,lib.audio_pan,(idx,pan),False),
            (0x417b38,idx,0,freq,lib.audio_frequency,(idx,freq),False),
            (0x417e24,idx,0,0,lib.audio_stop,(idx,),False),
            (0x4175cc,idx,0,0,lib.audio_release,(idx,),True),
            (0x417618,0,0,0,lib.audio_available,(),True),
            (0x4176f4,objects+64,0,idx,lib.audio_duplicate,(0,idx),True),
            (0x417740,sample,0,0,lib.audio_prepare,(sample,),True),
            (0x4178a0,idx,loop,trial%2,lib.audio_start,(idx,trial%2,loop),True),
            (0x41790c,sample,0,loop,lib.audio_play_sample,(sample,loop),True)]
        for addr,a,b,d,fn,args,returns in controls:
            reference.clear()
            actual.clear()
            expected = run(addr,a,b,0,d)
            got = fn(C.byref(mixer),*args)
            assert actual==reference,(hex(addr),trial,actual,reference)
            if returns: assert got==expected,(hex(addr),trial,got,expected)
            assert read(0x5b55d8)==mixer.last,(hex(addr),trial)
            assert all(voices[2*i]==bool(read(slots+4*i)) for i in range(8))
    print('1024 channel allocation and DirectSound dispatch cases verified')

check_cursor()
check_play()
from test_setup import compare
compare(audio_files(),lib,u,write,read,run)
if "--quick" not in sys.argv: disc()
if len(args)==1: iso.close()
