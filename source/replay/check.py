"""Stateful comparison using matching track rows and video from the supplied CD."""
import csv,ctypes as C,hashlib,struct,sys,runpy
from pathlib import Path
import pycdlib,tempfile,traceback
from unicorn.x86_const import UC_X86_REG_EAX,UC_X86_REG_EIP,UC_X86_REG_ESP
root=Path(__file__).resolve().parents[1]
disc=pycdlib.PyCdlib()
disc.open(sys.argv.pop(3))
h=runpy.run_path(str(root/'race/check.py'))
u,lib,Race=h['u'],h['lib'],h['Race']
layout={name:(addr,getattr(Race,name).offset,n) for name,addr,n in h['layout']}
def read(path):
    with disc.open_file_from_iso(iso_path=path) as f:return f.read()
class Jam(C.Structure):
    _fields_=[('data',C.c_void_p),('length',C.c_size_t),('cursor',C.c_size_t),
              ('width',C.c_uint32),('height',C.c_uint32),('frames',C.c_uint32),
              ('offsets',C.c_uint32*4096),('slot',C.c_void_p*2),
              ('rgb',C.c_ubyte*768),('lookup',C.c_ubyte*4096),('mask',C.c_ubyte*256),
              ('reserved',C.c_uint),('floor',C.c_uint)]
lib.jam_open.argtypes=[C.POINTER(Jam),C.c_void_p,C.c_size_t,C.c_void_p,C.c_size_t]
lib.display_frame.argtypes=[C.c_void_p,C.c_uint,C.c_uint,C.c_uint,C.c_void_p,C.c_uint]
lib.display_rgb.argtypes=[C.c_void_p,C.c_uint,C.c_uint,C.c_uint,C.c_void_p,C.c_void_p]
lib.race_motion.restype=lib.race_results.restype=lib.race_impact_frame.restype=None
def write(s,keys):
    raw=bytes(s)
    for key in keys:
        addr,start,n=layout[key]
        u.mem_write(addr,raw[start:start+n])
def compare(s,addr,fn,tag):
    h['calls'].clear()
    h['expected'].clear()
    u.mem_write(0x710000,struct.pack('<I',0x780000))
    u.reg_write(UC_X86_REG_ESP,0x710000)
    u.reg_write(UC_X86_REG_EAX,0)
    u.emu_start(addr,0x780000,count=10000)
    assert u.reg_read(UC_X86_REG_EIP)==0x780000,tag
    fn(C.byref(s))
    raw=bytes(s)
    page=u.mem_read(0x5f6000,8192)
    for key,(va,start,n) in layout.items():
        actual=raw[start:start+n]
        expected=page[va-0x5f6000:va-0x5f6000+n] if 0x5f6000<=va<0x5f8000 else u.mem_read(va,n)
        assert actual==expected,(tag,key,actual,expected)
    assert h['calls']==h['expected'],(tag,h['calls'],h['expected'])
def play(name,ref,track):
    data=read('/SETUP/HOT98/DATA/'+name+'.JAM;1')
    slots=C.create_string_buffer(400*240*2)
    j=Jam()
    assert lib.jam_open(C.byref(j),data,len(data),slots,len(slots))
    assert lib.jam_set_reservation(C.byref(j),80)
    pixels=C.create_string_buffer(j.width*200)
    rgb=C.create_string_buffer(j.width*200*3)
    decoded=hashlib.sha256()
    rendered=hashlib.sha256()
    records=read('/SETUP/HOT98/DATA/'+name+'.DAT;1')
    rows=list(struct.iter_unpack('<12i',records))
    assert len(rows)==3000 and j.frames+6<=len(rows)
    u.mem_write(0x5d3d68,records)
    u.mem_write(0x5f6000,bytes(8192))
    s=Race()
    s.event=h['event']
    s.advance=s.engine_enabled=1
    s.lane=40
    s.lateral=320*256
    s.y=rows[0][5]*256
    s.top=24000
    s.width=2048
    s.thrust=400
    s.ramp_scale=100
    s.coast_low,s.coast_high=30,65
    s.sound=77
    s.ticks=12345
    s.target_ms=90000
    s.max_rate,s.accel=128,8
    write(s,layout)
    s.track_name=name.lower().encode()
    s.mode=1 if not track else 0
    write(s,('track_name','mode'))
    compare(s,0x429ee0,lib.race_start,(name,'start'))
    s.engine_enabled=1
    write(s,('engine_enabled',))
    pcm=C.create_string_buffer(1764*4)
    stereo=hashlib.sha256()
    finish=-1
    impacts=0
    for i in range(j.frames):
        assert lib.jam_read(C.byref(j),1,i)
        decoded.update(C.string_at(j.slot[0],j.width*j.height))
        assert lib.display_frame(j.slot[0],j.width,j.height,200,pixels,j.width)
        assert lib.display_rgb(pixels,j.width,200,j.width,j.rgb,rgb)
        rendered.update(rgb)
        if track:
            lib.replay_audio(pcm,1764)
            stereo.update(pcm)
        if finish>=0:continue
        s.track[:]=rows[i][:9]
        s.next_code=rows[i+1][6]
        s.ahead[:]=[rows[i+k][0] for k in (2,4,6)]
        s.frame=i
        s.clock_ms=i*40+1
        s.parity=i&1
        s.arrows[0]=1
        s.arrows[3]=int(i%97<3)
        s.arrows[5]=int(i%97>93)
        write(s,('frame','clock_ms','parity','arrows'))
        compare(s,0x42ce2c,lib.race_input,(name,i,'input'))
        compare(s,0x429fa4,lib.race_motion,(name,i,'motion'))
        if s.crashed:
            impacts+=1
            for tick in range(62):
                compare(s,0x42c824,lib.race_impact_frame,(name,i,tick))
                if not s.crashed:break
            assert not s.crashed
        if s.finished:finish=i
    assert decoded.hexdigest()==ref['pixels_sha256']
    assert finish==next((i for i,row in enumerate(rows[:j.frames]) if row[6]==14),-1)
    compare(s,0x4294b8,lib.race_results,(name,'results'))
    print(name,j.frames,finish,impacts,s.elapsed_ms,s.time_points,rendered.hexdigest(),stereo.hexdigest() if track else '-',flush=True)
    return s.seconds

tracks=['GARG','HOUS','TOYS','ATRI','ATIC','SAND','BASE','WIRE']
ref={row['file']:row for row in csv.DictReader((root/'disc-results.tsv').open(),delimiter='\t')}
callback=C.CFUNCTYPE(C.c_int,C.c_uint)
lib.replay_session.argtypes=[C.c_uint,C.c_char_p,callback,C.c_void_p,C.c_size_t]
lib.replay_audio.argtypes=[C.c_void_p,C.c_size_t]
lib.replay_audio.restype=None
@callback
def run(track):
    try:
        name=tracks[track]
        return play(name,ref[name],track)
    except BaseException:
        traceback.print_exc()
        return -1
with tempfile.TemporaryDirectory() as d:
    times=Path(d)/'times.dat'
    times.write_bytes(read('/SETUP/HOT98/SAVES/TIMES.DAT;1'))
    assert times.stat().st_size==480
    play('GARG',ref['GARG'],0)
    for track in range(1,8):
        music=read('/SETUP/HOT98/DATA/'+tracks[track]+'.SIG;1')
        assert lib.replay_session(track,d.encode(),run,music,len(music)),tracks[track]
    print('seven scripted menu/race/result/save cycles passed',hashlib.sha256(times.read_bytes()).hexdigest())
disc.close()
