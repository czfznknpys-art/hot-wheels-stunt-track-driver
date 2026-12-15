"""Compare the isolated C race functions to 32-bit code in a user-supplied PE."""
import ctypes as C
import hashlib
from pathlib import Path
import random
import re
import struct
import sys

from unicorn import Uc, UC_ARCH_X86, UC_MODE_32, UC_HOOK_CODE
from unicorn.x86_const import UC_X86_REG_ESP, UC_X86_REG_EAX, UC_X86_REG_EIP, UC_X86_REG_EDX, UC_X86_REG_EBX

if not __debug__:
    raise SystemExit("Assertions must be enabled")
root = Path(__file__).parent
pe = Path(sys.argv[1]).read_bytes()
assert hashlib.sha256(pe).hexdigest() == 'a938949d705e2e06af80c22bdd76b10b52df811342e5a5b28bc23ba716903850'
lib = C.CDLL(sys.argv[2])
u = Uc(UC_ARCH_X86, UC_MODE_32)
if len(sys.argv)>3:
    sys.path.insert(0,str(root.parent/"lift"))
    from race_adapter import RaceAdapter
    u=RaceAdapter(sys.argv[3])
u.mem_map(0x400000, 0x400000)
u.mem_write(0x410000, pe[1024:1024+177152])
u.mem_write(0x440000, pe[0x2b800:0x75400])
u.mem_write(0x415fcc, b'\xb8'+struct.pack('<I',12345)+b'\xc3')
calls = []
expected = []

def record(cpu, addr, size, kind):
    expected.append((kind, C.c_int32(cpu.reg_read(UC_X86_REG_EAX)).value if kind < 3 or kind in (8,9) else 0))
    if kind == 9:
        expected.append((10,cpu.reg_read(UC_X86_REG_EDX)))

for k, addr in enumerate([0x417528,0x42921c,0x4162e0,0x413ac0,0x41b7ac,0,0,0x417b68,0x417b38],1):
    if not addr: continue
    u.mem_write(addr,b'\xb8\x4d\0\0\0\xc3' if k == 4 else bytes.fromhex('b84d000000c20800') if k == 8 else b'\xc3')
    u.hook_add(UC_HOOK_CODE,record,k,addr,addr)

Event = C.CFUNCTYPE(None,C.c_int,C.c_int)
event = Event(lambda kind, id: calls.append((kind,id)))
fields = []
layout = []
for name, n, va in re.findall(r'int32_t (\w+)(?:\[(\d+)\])?; // ([0-9a-f]{8})', (root/'race.h').read_text()):
    fields.append((name,C.c_int32 * int(n) if n else C.c_int32))
    layout.append((name,int(va,16),4*int(n or 1)))

class Race(C.Structure):
    _fields_ = fields + [('track_name',C.c_char*24),('message',C.c_char*32),('track',C.c_int32*9),('next_code',C.c_int32),('sound',C.c_int32),('ahead',C.c_int32*3),('ticks',C.c_int32),('event',Event)]

layout.append(('track_name',0x5f7614,24))
layout.append(('message',0x5f79cc,32))
rng = random.Random(1998)
r = rng.randrange
choose = rng.choice
edges = [528,529,640,641,3454,3455,3456,3567,3568,3839,3840]

def make_state(i):
    s = Race()
    for name, typ in fields:
        if typ == C.c_int32:
            setattr(s,name,r(2))
        else:
            getattr(s,name)[:] = [r(2) for _ in getattr(s,name)]
    s.pitch = choose(edges+[r(-8192,8192)]*6)
    s.roll = choose(edges+[r(-8192,8192)]*6)
    s.yaw = r(-2048,2049)
    s.effective_yaw = r(-1000,1000)
    s.prev_yaw,s.prev_pitch,s.prev_roll = [524288+r(-2048,2049) for _ in range(3)]
    s.speed = choose([1280,1281,15360,15361,r(32000),r(32000)])
    s.top = r(12000,28000)
    s.rate,s.accel,s.max_rate = r(-300,301), r(40),r(256)
    s.pitch_step,s.roll_step,s.pitch_drift = r(128),r(128),r(-256,257)
    s.combo,s.points = r(12),r(16)
    s.frame,s.air_frames,s.seed = r(128),r(20),r(65536)
    s.keys,s.axis,s.lane,s.width = i%64,r(640),r(81),r(1024,4097)
    s.clearance,ground,s.y = choose([0,0,0,-25,-26,r(120)]),r(500),r(130000)
    s.finished,s.crashed,s.jump_fault = r(6)==0,r(6)==0,r(6)==0
    s.clock_ms,s.steer_ms,s.skid_ms = 500,r(501),r(501)
    s.elapsed_ms,s.target_ms = r(120001),60000
    s.track[:] = [r(-20,20),r(320),r(320,640),0,r(-2,7),ground,r(23) if i%2 else r(100,160),r(-20,20),r(-20,20)]
    s.next_code,s.sound = choose([0,15]),77
    s.crash_frame,s.ramp_scale = r(55,65),r(1,200)
    s.drift,s.jump_state = r(-2**31,2**31),r(-500,500)
    s.gear,s.thrust,s.car_type = choose([-1,0,1]),r(1,900),choose([0,8,11])
    s.overtime,s.brake_ms,s.coast_low,s.coast_high = r(750),r(-1200,500),30,65
    s.engine_pitch = choose([0,1,2,89,90,91,r(100)])
    s.engine_slot = r(32)
    s.display_speed = choose([0,24,25,49,50,74,75,76,102,103,104,r(150)])
    s.ahead[:] = [r(-20,21) for _ in range(3)]
    s.turn_factor,s.wheel_timer,s.trail_y = r(70),r(10),r(480)
    s.left,s.right = r(-100,200),r(300,641)
    s.lateral = r(640*256)
    s.outer_left,s.outer_right = s.lateral - 17920,s.lateral + 17920
    s.reset_flag = choose([0,11444,11445,11446,12345])
    # Exercise full pools and the final free slot, including double trail calls.
    if i % 4 < 2:
        for j in range(15 + i % 4):
            s.sparks[j*4+2] = 7
            s.trails[j*5+2] = 31
    s.track_name = choose([b'',b'1',b'Attic',b'BEDROOM',b'LONGNAME0123456789'])
    s.delta_x,s.delta_y = r(-6,7),r(-6,7)
    if i%3:
        s.keypad[:] = [0]*11
        s.arrows[:] = [0]*9
    if i%3==1:
        s.pad[:] = [0]*8
    s.ticks,s.event = 12345,event
    return s

def run(addr,name,i):
    s = make_state(i)
    # Focus part of the same seeded suite on exact branch boundaries.
    if i < 128:
        lo,hi = -2**31,2**31-1
        edge = (lo,hi,-1,1)[i//4%4]
        if name in ('race_roll','race_pitch'):
            s.roll = s.pitch = edge
            s.rate = (lo,hi,-1,1)[i//16%4]
            s.keys = (0,34,20,54)[i%4]
        if name in ('race_axis','race_center'):
            s.yaw,s.effective_yaw = edge,edge
            s.axis = (lo,hi,39,40,320,599,600,601)[i//16%8]
            s.lateral,s.lane,s.combo = lo,hi,hi
            s.clearance = i%2 if name == 'race_axis' else 0
            s.finished,s.backwards,s.frame = 0,i%2,i//2
        if name == 'race_input':
            s.axis,s.axis_y,s.turn_factor = edge,edge,hi
            s.delta_x,s.delta_y = (lo,hi,-1,1)[i%4],(0,1,-1,hi)[i//16%4]
            s.lateral = (lo,hi)[i//64]
    if i < 256 and name == 'race_orient':
        s.clearance,s.two_wheel,s.frame,s.keys = 0,1,0,0
        s.roll = (496,497,896,897,3199,3200,3599,3600)[i%8]
    if i < 256 and name in ('race_skid_sound','race_steer_sound'):
        s.clearance = 0
        if i < 128: s.clock_ms = -2**31 + i
        s.skid_ms = s.steer_ms = s.clock_ms - (249,250,251)[i%3]
    if i < 512 and name == 'race_contact':
        s.clearance,s.backwards,s.crashed,s.finished = 0,0,0,0
        s.track[0] = (-6,-4,-2,0,0,2,4,6)[i%8]
        s.ahead[:] = [s.track[0]]*3
        s.outer_left = s.left*256 - (i%3 == 0)
        s.outer_right = s.right*256 + (i%3 == 1)
        s.track[6] = (0,8,9,10)[i//8%4]
        s.yaw = (-128,-96,-32,-31,31,32,96,128)[i//32%8]
        s.effective_yaw = choose([-769,-768,-449,-448,-1,0,31,32,448,449,768,769])
    if i < 512 and name in ('race_buttons','race_input'):
        s.pad[:] = [(i >> j) & 1 for j in range(8)]
        s.keypad[:] = [0]*11
        s.arrows[:] = [0]*9
        s.action_a = s.action_b = s.action_c = s.action_d = s.action_e = 0
        if i >= 256:
            s.keypad[i%11] = 1
    arg = {'race_add':r(5),'race_adjust_speed':r(-2000,2001),'race_center':r(100),
           'race_crash':choose([0,16,17,2]),'race_sound':r(64)}.get(name)
    if name == 'race_swap_axes':
        arg = ((i%4) << 30) | (i%256)
    args = [] if arg is None else [arg]
    if name in ('race_spark','race_trail'):
        args = [r(-25600,180000), r(-10000,150000) if name=='race_spark' else r(-100,500), i%2]
        u.reg_write(UC_X86_REG_EDX,args[1])
        u.reg_write(UC_X86_REG_EBX,args[2])
    verify(addr,name,i,s,args)

def verify(addr,name,i,s,args=()):
    """Compare one call and retain its validated state for sequence tests."""
    calls.clear()
    expected.clear()
    raw = bytes(s)
    page = bytearray(8192)
    for key,va,n in layout:
        offset = getattr(Race,key).offset
        if not 0x5f6000 <= va < 0x5f8000:
            u.mem_write(va,raw[offset:offset+n])
        else:
            page[va-0x5f6000:va-0x5f6000+n] = raw[offset:offset+n]
    u.mem_write(0x5f6000,bytes(page))
    u.mem_write(0x5d3d68+48*s.frame,bytes(s.track))
    u.mem_write(0x5d3db0+48*s.frame,struct.pack('<i',s.next_code))
    for delta, curve in zip((2,4,6),s.ahead):
        u.mem_write(0x5d3d68+48*(s.frame+delta),struct.pack('<i',curve))
    u.mem_write(0x710000,struct.pack('<I',0x780000))
    u.reg_write(UC_X86_REG_ESP,0x710000)
    u.reg_write(UC_X86_REG_EAX,args[0] if args else 0)
    u.emu_start(addr,0x780000,count=5000)
    assert u.reg_read(UC_X86_REG_EIP)==0x780000
    fn = getattr(lib,name)
    returns_value = name in ('race_sound', 'race_buttons', 'race_swap_axes')
    fn.restype = C.c_uint32 if returns_value else None
    result = fn(C.c_uint32(args[0])) if name == 'race_swap_axes' else fn(C.byref(s), *args)
    if returns_value:
        assert result == u.reg_read(UC_X86_REG_EAX), (name,i,result,u.reg_read(UC_X86_REG_EAX))
    original = page
    page = u.mem_read(0x5f6000,8192)
    raw = bytes(s)
    for key,va,n in layout:
        offset = getattr(Race,key).offset
        want = u.mem_read(va,n) if not 0x5f6000 <= va < 0x5f8000 else page[va-0x5f6000:va-0x5f6000+n]
        if 0x5f6000 <= va < 0x5f8000:
            original[va-0x5f6000:va-0x5f6000+n] = raw[offset:offset+n]
        assert raw[offset:offset+n] == want,(name,i,key,raw[offset:offset+n],want)
    assert original == page, (name,i,[hex(0x5f6000+j) for j in range(8192) if original[j]!=page[j]])
    assert calls == expected,(name,i,calls,expected)

if __name__ == '__main__':
    for row in (root/'map.tsv').read_text().splitlines()[1:]:
        va,_,name,_ = row.split('\t')
        for i in range(1024):
            run(int(va,16),name,i)
        print(name,'1024 matched')
