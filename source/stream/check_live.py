"""Test race callbacks against real disc samples at the 44.1 kHz output rate."""
import array, ctypes as C, io, struct, subprocess, sys, tempfile, wave
from pathlib import Path
import pycdlib

root = Path(__file__).resolve().parent
with tempfile.TemporaryDirectory() as tmp:
    path = tmp+'/live.so'
    fixture = Path(tmp)/'live_test.c'
    fixture.write_text('#include "live.c"\n'
                       'int idx(int g,int i){return live.effects[g][i].sample;}\n'
                       'int count(int g){return live.variants[g];}\n'
                       'int chosen(void){return (int)(live.device.voices[0].clip-live.samples);}\n'
                       'uint32_t seed(void){return *live_seed;}\n')
    subprocess.run(['cc','-std=c11','-Wall','-Wextra','-Werror','-pedantic','-O2',
                    '-shared','-fPIC','-I',root,root/'stream.c',fixture,
                    root/'../audio/audio.c','-lm','-o',path],check=True)
    live = C.CDLL(path)
live.live_init.argtypes = [C.c_void_p,C.c_size_t]*2
live.live_bank.argtypes = [C.c_void_p,C.c_size_t]
live.live_render.argtypes = [C.c_void_p,C.c_size_t]
for f in (live.live_background,live.live_event,live.live_close,live.live_render): f.restype = None
disc = pycdlib.PyCdlib()
disc.open(sys.argv[1])
def load(name):
    with disc.open_file_from_iso(iso_path='/SETUP/HOT98/DATA/'+name+';1') as f:
        return f.read()

def render(n):
    pcm = (C.c_int16*(2*n))()
    live.live_render(pcm,n)
    assert pcm[::2]==pcm[1::2]
    return pcm[::2]

def reference(tid,code,hz,n):
    def u(i): return struct.unpack_from('<I',tid,i)[0]
    for i in range(u(124)):
        p = u(128+4*i)
        if tid[p+20:p+24]==code:
            with wave.open(io.BytesIO(tid[p+32:])) as w:
                raw = w.readframes(w.getnframes())
                src = array.array('h',raw) if w.getsampwidth()==2 else [(b-128)*256 for b in raw]
                return [src[(k*(hz or w.getframerate())//44100)%len(src)] for k in range(n)]
    raise ValueError(code)

sig,tid,car,menu = map(load,['HOUS.SIG','HOUS.TID','CAR01.TID','MENU.TID'])
assert live.live_init(sig,len(sig),tid,len(tid))
assert any(render(44100))
assert live.live_init(None,0,tid,len(tid))
for data in [car,menu]: assert live.live_bank(data,len(data))
for group,bank in [(50,tid),(37,car),(8,menu)]:
    live.live_event(1,group)
    assert render(512)==reference(bank,('%03d0'%group).encode(),0,512)
    live.live_event(3,0)
    assert not any(render(128))
live.live_event(8,31)
live.live_event(9,12)
live.live_event(10,55000)
assert render(88200)==reference(car,b'0310',55000,88200)
live.live_event(3,0)
assert not any(render(512))
assert not live.live_bank(tid,len(tid)//2)
assert not live.live_init(sig,40,None,0)
assert not any(render(512))
live.live_close()
live.live_close()

print('Live adapter passed music, track, car, menu, stop, engine loop and pitch, failed loads, close')

# The port opts in only for the menu and course mixer. Compare across a
# non-aligned callback boundary, including a short clip and an exact ring half.
def check_repeat(track):
    rate, = struct.unpack_from('<I',track,24)
    period = (len(track)-44)*2*44100//rate
    n = 8192
    assert period > n
    assert live.live_init(track,len(track),None,0)
    reference = render(n)
    assert any(reference)
    assert live.live_init(track,len(track),None,0)
    live.live_background()
    start = render(n)
    assert start==[int(v/2) for v in reference]
    remaining = period - n - 97
    scratch = (C.c_int16*(2*65536))()
    while remaining:
        frames = min(remaining,65536)
        live.live_render(scratch,frames)
        remaining -= frames
    assert render(n+97)[97:]==start

for name in ['MENU.SAG','MENU.SIG','HOUS.SIG','TOYS.SIG','ATRI.SIG','ATIC.SIG',
             'SAND.SIG','BASE.SIG','WIRE.SIG','GARG.SIG']:
    check_repeat(load(name))
for size in [4096,16384,16385,32768]:
    track = bytearray(sig[:44+size])
    struct.pack_into('<I',track,40,4*size)
    check_repeat(bytes(track))

# A looping engine must survive repeated music rewinds, including a sub-block track.
track = bytearray(sig[:44]+bytes(127))
struct.pack_into('<I',track,40,4*127)
track = bytes(track)
assert live.live_init(track,len(track),car,len(car))
live.live_background()
live.live_event(8,31)
live.live_event(10,55000)
assert render(16384)==[int(v/2) for v in reference(car,b'0310',55000,16384)]

def overlap(background):
    assert live.live_init(None,0,car,len(car))
    if background: live.live_background()
    for _ in range(32): live.live_event(1,37)
    return render(8192)

def rails(values):
    return sum(v in (-32768,32767) for v in values)
direct, mixed = overlap(False), overlap(True)
assert rails(direct)>0 and rails(mixed)==0 and max(map(abs,mixed))>24576
print('14 precise background loops, continuous engine and 32 voices passed.',
      rails(direct),'direct full-scale samples,',rails(mixed),'with headroom')
live.live_close()

# Run the original bank registration and selection routines, substituting only
# string formatting, decimal conversion, TLS lookup and the final Play boundary.
from unicorn import Uc, UC_ARCH_X86, UC_MODE_32, UC_HOOK_CODE
from unicorn.x86_const import UC_X86_REG_ESP as SP, UC_X86_REG_EAX as AX, UC_X86_REG_EDX as DX
with disc.open_file_from_iso(iso_path='/SETUP/HOT98/STUNT.EXE;1') as f:
    exe = f.read()
u = Uc(UC_ARCH_X86,UC_MODE_32)
u.mem_map(0x400000,0x400000)
u.mem_write(0x410000,exe[1024:1024+177152])
u.mem_write(0x440000,exe[0x2b800:0x75400])
def write(a,v): u.mem_write(a,struct.pack('<I',v))
def read(a): return struct.unpack('<I',u.mem_read(a,4))[0]
def run(addr,a,d=0):
    write(0x710000,0x780000)
    u.reg_write(SP,0x710000)
    u.reg_write(AX,a)
    u.reg_write(DX,d)
    u.emu_start(addr,0x780000)

def runtime(cpu,addr,size,arg):
    global selected
    sp = cpu.reg_read(SP)
    if addr==0x433a41:
        n = 3 if read(sp+8)==0x48855c else 1
        u.mem_write(read(sp+4),bytes(read(sp+12+4*i) for i in range(n))+b'\0')
    elif addr==0x433a71:
        u.reg_write(AX,int(u.mem_read(u.reg_read(AX),4).split(b'\0')[0]))
    elif addr==0x417b68:
        selected = read(0x5b55e4+0x3cc*u.reg_read(AX)+20*u.reg_read(DX))
for addr in (0x433a41,0x433a71,0x417b68):
    u.mem_write(addr,b'\xc2\x08\x00' if addr==0x417b68 else b'\xc3')
    u.hook_add(UC_HOOK_CODE,runtime,begin=addr,end=addr)
write(0x488180,0x750000)
u.mem_write(0x750000,b'\xb8'+struct.pack('<I',0x760000)+b'\xc3')
write(0x480340,1)
live.seed.restype = C.c_uint32
# Match the single TLS slot across bank changes. Interleave draws by a
# different subsystem, as when leaving a race for its firework display.
shared = C.c_uint32(12345)
live.live_random_state(C.byref(shared))
write(0x76000c,shared.value)
banks = clips = calls = 0
for folder,_,names in disc.walk(iso_path='/SETUP/HOT98/DATA'):
    for name in names:
        if not name.endswith(('.TID;1','.TAD;1')): continue
        bank = load(name[:-2])
        assert live.live_init(None,0,bank,len(bank))
        banks += 1
        assert live.seed()==shared.value==read(0x76000c)
        run(0x433ae8,0)
        shared.value=shared.value*1103515245+12345
        assert live.seed()==read(0x76000c)
        groups = set()
        def word(i): return struct.unpack_from('<I',bank,i)[0]
        for i in range(word(124)):
            off = word(128+4*i)+16
            u.mem_write(0x720000,bank[off:off+12])
            run(0x416398,0x720000,i)
            group = read(0x5b45c8)
            groups.add(group)
            variant = read(0x5b59a4+0x3cc*group)-1
            assert live.idx(group,variant)==i, (name,group,variant,i,live.idx(group,variant))
            clips += 1
        for g in sorted(groups):
            assert live.count(g)==read(0x5b59a4+0x3cc*g)
            for _ in range(4):
                selected = -1
                run(0x417528,g)
                live.live_event(1,g)
                assert selected==live.chosen() and live.seed()==read(0x76000c)
                live.live_event(3,0)
                calls += 1
live.live_close()
disc.close()
print(banks,'banks,',clips,'sample registrations and',calls,'variant selections vs x86')
