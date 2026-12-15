"""Verify stream state against original routines and render offline stereo."""
import ctypes as C
import hashlib, struct, subprocess, sys, tempfile
from pathlib import Path
import pycdlib
from unicorn import Uc, UC_ARCH_X86, UC_MODE_32, UC_HOOK_CODE
from unicorn.x86_const import (UC_X86_REG_EAX as AX, UC_X86_REG_ESP as SP,
    UC_X86_REG_EBX as BX, UC_X86_REG_EDX as DX)

class Clip(C.Structure):
    _fields_ = [('data', C.c_void_p), ('size', C.c_size_t), ('rate', C.c_uint),
               ('bits', C.c_uint), ('packed', C.c_uint), ('name', C.c_char*13)]

class Stream(C.Structure):
    _fields_ = [(k,C.c_uint) for k in 'active phase long_track consumed total stop_at playing loop ready enabled cursor'.split()]+[
        ('predictor',C.c_int),('index',C.c_int),('source',Clip),('pcm',C.c_short*65536)]

root = Path(__file__).resolve().parent
with tempfile.TemporaryDirectory() as tmp:
    so = tmp+'/stream.so'
    sizes = Path(tmp)/'sizes.c'
    sizes.write_text('#include "stream.h"\nsize_t device_size(void){return sizeof(SoundDevice); }\n')
    subprocess.run(['cc','-std=c11','-Wall','-Wextra','-Werror','-pedantic','-O2',
                    '-shared','-fPIC','-I',root,sizes,root/'stream.c',root/'../audio/audio.c','-lm','-o',so],check=True)
    lib = C.CDLL(so)

iso = pycdlib.PyCdlib()
iso.open(sys.argv[1])
def file(name):
    with iso.open_file_from_iso(iso_path='/SETUP/HOT98/'+name+';1') as f:
        return f.read()

exe = file('STUNT.EXE')
assert hashlib.sha256(exe).hexdigest()=='a938949d705e2e06af80c22bdd76b10b52df811342e5a5b28bc23ba716903850'
u = Uc(UC_ARCH_X86,UC_MODE_32)
u.mem_map(0x400000,0x800000)
u.mem_write(0x410000,exe[1024:1024+177152])
u.mem_write(0x440000,exe[0x2b800:0x75400])
def write(a,v): u.mem_write(a,struct.pack('<I',v&0xffffffff))
def read(a): return struct.unpack('<i',u.mem_read(a,4))[0]
def run(addr):
    write(0x710000,0x780000)
    u.reg_write(SP,0x710000)
    u.reg_write(AX,0)
    u.emu_start(addr,0x780000)
    return u.reg_read(AX)

obj,vt,ring,source = 0x720000,0x721000,0x730000,0x800000
write(0x494034,obj)
write(obj,vt)
write(0x4940d0,0)
write(0x494091,1)
write(0x4940c4,source)
def capture(cpu,a,size,user):
    global playing,loop
    op = (a-0x751000)//16
    sp = cpu.reg_read(SP)
    def arg(i): return read(sp+4*i)
    assert arg(1)==obj
    if op==4:
        write(arg(2),cursor)
        write(arg(3),0)
    if op==9: write(arg(2),playing)
    if op==11:
        assert (arg(2),arg(3))==(0,131072)
        for i,v in enumerate((ring,split,ring+split,131072-split)):
            write(arg(4+i),v)
    if op==12: playing,loop = 1,arg(4)
    if op==18: playing = 0
    if op==19:
        assert (arg(2),arg(3),arg(4),arg(5))==(ring,split,ring+split,131072-split)
    cpu.reg_write(AX,0)

for op,n in [(2,1),(4,3),(9,2),(11,8),(12,4),(13,2),(18,1),(19,5)]:
    a = 0x751000+16*op
    write(vt+4*op,a)
    u.mem_write(a,struct.pack('<BH',0xc2,4*n))
    u.hook_add(UC_HOOK_CODE,capture,begin=a,end=a)

track = file('DATA/WIN.SIG')
packed = track[44:]
u.mem_write(source,packed)
def check_state():
    got = [s.active,s.phase,s.long_track,s.consumed,s.total,s.stop_at,s.index,s.predictor,
           s.playing,s.loop,s.ready]
    expected = [read(a) for a in range(0x4940a4,0x4940bc,4)]+[
        read(0x4940c8),read(0x4940cc),playing,loop,read(0x494080)]
    assert got==expected,(n,cursor,got,expected)
    assert bytes(s.pcm)==u.mem_read(ring,131072),(n,cursor,'pcm')
    assert read(0x4940c0)==source+min(s.total,s.consumed)

calls = 0
for n in (1,32,16383,16384,16385,20000,32768,40001,65536,len(packed)):
    playing = loop = cursor = 0
    write(0x494080,1)
    write(0x4940b4,n)
    u.mem_write(0x4940d4,bytes(131072))
    split = 65537 if n%2 else 131072
    run(0x413f90)
    s,clip = Stream(),Clip()
    assert lib.audio_open(track,len(track),C.byref(clip))
    clip.size = n
    assert lib.stream_open(C.byref(s),C.byref(clip))
    check_state()
    for _ in range(100):
        assert run(0x41261c)==lib.stream_service(C.byref(s),cursor)
        check_state()
        calls += 1
        if not s.active: break
        if s.phase==(cursor<65536) and s.consumed==s.total:
            cursor = max(cursor,s.stop_at)
        elif s.phase!=(cursor<65536): cursor = 65536 if cursor<65536 else 0
    assert not s.active
    for addr,fn in [(0x413f90,lib.stream_restart),(0x4125c0,lib.stream_once),
                    (0x4117a4,lib.stream_stop),(0x412188,lib.stream_loop),(0x411744,lib.stream_release)]:
        run(addr)
        fn(C.byref(s))
        check_state()
print('10 lengths, 20 restarts,',calls,'worker calls and 40 controls vs x86')

import array, wave
lib.device_size.restype = C.c_size_t
device = C.create_string_buffer(lib.device_size())

def render(frames):
    stereo = (C.c_int16*(2*frames))()
    lib.sound_render(device,stereo,frames)
    return bytes(stereo)

def check_music():
    # Reference samples come from the x86 decoder using the same packed input.
    run_count = 0
    expected = bytearray()
    write(0x494028,0)
    write(0x49402c,0)
    for off in range(0,len(packed),16384):
        count = 2*min(16384,len(packed)-off)
        write(0x710000,0x780000)
        for r,v in [(SP,0x710000),(AX,source+off),(BX,count),(DX,ring)]:
            u.reg_write(r,v)
        u.emu_start(0x4121e4,0x780000)
        expected.extend(u.mem_read(ring,count*2))
        run_count += 1
    assert lib.stream_open(C.byref(s),C.byref(clip))
    assert lib.sound_init(device,clip.rate,None,0,C.byref(s))
    # Deliberately render across nonaligned callback boundaries.
    frames = len(expected)//2
    stereo = b''.join(render(min(997,frames-i)) for i in range(0,frames,997))
    channels = array.array('h')
    channels.frombytes(stereo)
    assert channels[0::2].tobytes()==expected
    assert channels[1::2].tobytes()==expected
    assert not any(render(65536)) and not s.playing
    # Restart must reset the host resampler even after a fractional frame.
    lib.stream_restart(C.byref(s))
    assert lib.sound_init(device,2*clip.rate,None,0,C.byref(s))
    first = render(101)
    lib.stream_restart(C.byref(s))
    assert render(101)==first
    assert first[:8]==stereo[:4]*2
    print(frames,'WIN.SIG stereo frames vs',run_count,'x86 decoder blocks')
    if '--wav' in sys.argv:
        with wave.open(sys.argv[sys.argv.index('--wav')+1],'wb') as w:
            w.setparams((2,2,clip.rate,frames,'NONE','NONE'))
            w.writeframes(stereo)

def check_effects():
    # Mono effects at their original rates should round-trip exactly.
    total = clips = 0
    for folder,_,files in iso.walk(iso_path='/SETUP/HOT98/DATA'):
        for name in files:
            if not name.endswith(('.TID;1','.TAD;1')): continue
            with iso.open_file_from_iso(iso_path=folder+'/'+name) as f:
                data = f.read()
            for i in range(lib.audio_bank_count(data,len(data))):
                c = Clip()
                assert lib.audio_bank_clip(data,len(data),i,C.byref(c))
                assert lib.sound_init(device,c.rate,C.byref(c),1,None)
                effect = (C.c_int*2)(0,-1)
                assert lib.audio_play(device,effect,0,0,0,0)==0
                raw = C.string_at(c.data,c.size)
                if c.bits==8: raw = array.array('h',((v-128)*256 for v in raw)).tobytes()
                samples = len(raw)//2
                stereo = array.array('h')
                stereo.frombytes(render(samples))
                assert stereo[::2].tobytes()==raw and stereo[1::2].tobytes()==raw
                assert not lib.audio_playing(device,0)
                total += samples
                clips += 1
    assert clips==544
    print(clips,'effects,',total,'stereo frames vs disc PCM')

def check_mix():
    values = (C.c_int16*3)(20000,-20000,1000)
    c = Clip(C.addressof(values),6,11025,16,0,b'')
    assert lib.sound_init(device,22050,C.byref(c),1,None)
    effect = (C.c_int*2)(0,-1)
    assert lib.audio_play(device,effect,1,0,-10000,0)==0
    assert lib.audio_play(device,effect,1,-2000,10000,22050)==1
    frames = struct.unpack('<12h',render(6))
    assert frames==(20000,2000,20000,-2000,-20000,100,-20000,2000,1000,-2000,1000,100)
    lib.audio_pan(device,1,-10000)
    lib.audio_volume(device,1,0)
    lib.audio_frequency(device,1,11025)
    assert struct.unpack('<8h',render(4))==(32767,0,32767,0,-32768,0,-32768,0)
    lib.audio_stop(device,0)
    lib.audio_release(device,1)
    assert not any(render(8))
    print('Loop, pitch, pan, volume, overlap, clipping and stop passed')

check_music()
check_mix()
check_effects()


def check_loader():
    # Original Watcom runtime calls are backed by a read-only in-memory file.
    def runtime(cpu,addr,size,arg):
        nonlocal pos
        if addr==0x42d1c0:
            pos = 0
            result = 1
        elif addr==0x42d2ac:
            nbytes = cpu.reg_read(DX)
            assert cpu.reg_read(BX)==1 and pos+nbytes<=len(data)
            u.mem_write(cpu.reg_read(AX),data[pos:pos+nbytes])
            pos += nbytes
            result = 1
        elif addr==0x42d61b:
            assert cpu.reg_read(AX)==len(data)-40
            result = source-4
        else:
            result = 0
        cpu.reg_write(AX,result)
    for a in [0x42d1c0,0x42d2ac,0x42d61b,0x42d4ab]:
        u.mem_write(a,b'\xc3')
        u.hook_add(UC_HOOK_CODE,runtime,begin=a,end=a)
    global s,n,playing,loop
    total = 0
    for folder,_,files in iso.walk(iso_path='/SETUP/HOT98/DATA'):
        for name in files:
            if not name.endswith(('.SIG;1','.SAG;1')): continue
            with iso.open_file_from_iso(iso_path=folder+'/'+name) as f:
                data = f.read()
            n = len(data)-44
            pos = 0
            c = Clip()
            assert run(0x411958)==lib.stream_probe(data,len(data),C.byref(c))==n
            assert pos==44 and read(0x4b40d8)==c.rate
            write(0x494080,1)
            write(0x4940a4,0)
            write(0x49407c,0)
            u.mem_write(0x4940d4,bytes(131072))
            playing = loop = 0
            u.reg_write(BX,2+total%2)
            u.reg_write(DX,0)
            assert run(0x412d8c)==0
            assert pos==len(data) and read(source-4)==n
            assert u.mem_read(source,n)==data[44:]
            s = Stream()
            assert lib.stream_load(C.byref(s),data,len(data))
            check_state()
            total += 1
    assert total==23
    print('23 SLAG headers, full packed payloads and initial ring states vs x86')

check_loader()
iso.close()
